/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "rtif/ui/rtif_ui.h"

#include <random>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "hal/switch_driver.h"
#include "inactivity_timer.h"
#if defined(MULTI_PROTOLIST)
#include "io/multi_protolist.h"
#endif
#include "os/sleep.h"
#include "os/task.h"
#include "os/time.h"
#include "pulses/multi.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "rtif/ui/rtif_ui_port.h"
#include "rtif_build_id.h"
#include "switches.h"
#include "tasks.h"
#include "tasks/mixer_task.h"
#include "telemetry/crossfire.h"
#include "telemetry/multi.h"
#include "telemetry/telemetry.h"
#include "telemetry/telemetry_sensors.h"
#include "trainer.h"

using namespace rtif;

UiLink rtif::uiLink;

static task_handle_t linkTaskId;
TASK_DEFINE_STACK(linkStack, LINK_STACK_SIZE);
static std::atomic<bool> stopping;
static std::atomic<bool> stopped;

// ---- Link thread. It alone uses the port.

static void startLink()
{
  UiLinkConfig cfg = {};
  memcpy(cfg.buildId, RTIF_BUILD_ID, sizeof(cfg.buildId));
#if defined(DEBUG)
  cfg.debugBuild = 1;
#endif
  cfg.playEvent = [](uint8_t event) { audioEvent(event); };
  // The low byte of the boot ID counts the sessions
  uiLink.start(cfg, std::random_device{}() << 8, time_get_ms());
}

static void linkStep()
{
  const uint32_t nowMs = time_get_ms();
  uint8_t data[256];
  while (size_t len = rtPortRead(data, sizeof(data)))
    for (size_t i = 0; i < len; i++) uiLink.rxByte(data[i], nowMs);
  uiLink.update(nowMs);
  if (!rtPortTxIdle()) return;
  uint8_t wire[MAX_WIRE];
  if (size_t len = uiLink.tx(wire, nowMs)) rtPortWrite(wire, len);
}

static void linkTask()
{
  rtPortOpen();
  startLink();
  while (!stopping) {
    linkStep();
    sleep_ms(1);
  }
  rtPortClose();
  stopped = true;
}

// ---- Mirror: the values of the RT in the variables that GUI and Lua read.
// Only the main loop writes them, except for keys and trims.

extern uint8_t trainerStatus;

static bool loading;
static bool knowsPots;
static bool telemetryLive;  // mirrored telemetry has to be reset when it ends
static bool firstInputs;    // the next ST_INPUTS does not count as a movement
static uint64_t switchPositions;
static bool linkLost;
#if defined(THRTRACE)
static StTimers traceStart;  // of the interval of the throttle graph
#endif

template <class T>
static T read(const uint8_t*& p)
{
  T value;
  memcpy(&value, p, sizeof(value));
  p += sizeof(value);
  return value;
}

template <class T, size_t N>
static void readAll(const uint8_t*& p, T (&values)[N])
{
  memcpy(values, p, sizeof(values));
  p += sizeof(values);
}

// As on a radio without a split that receives no telemetry
static void endTelemetry()
{
  if (!telemetryLive) return;
  telemetryLive = false;
  telemetryStreaming = 0;
  telemetryData.rssi.reset();
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++)
    if (telemetryItems[i].isAvailable() &&
        !g_model.telemetrySensors[i].isOfflineFresh())
      telemetryItems[i].setOld();
}

static void applyFast(const uint8_t* p)
{
  const auto s = read<StFast>(p);
  rtifUiSyncFast(s.flags & FAST_NO_MODEL);
  rtifUiMirrorRf(s.flags & FAST_PULSES);
  if (!rtifUiMirrorOpen()) return;

  // Only the mixer sets it otherwise. Without it, the switch "ONE" stays on.
  s_mixer_first_run_done = true;
  static_assert(sizeof(channelOutputs) == sizeof(s.channels), "channels");
  memcpy(channelOutputs, s.channels, sizeof(channelOutputs));

  mixerCurrentFlightMode = s.flightMode;
  static_assert(MAX_LOGICAL_SWITCHES == PROTO_LOGICAL_SWITCHES, "lsStates");
  for (uint8_t i = 0; i < MAX_LOGICAL_SWITCHES; i++)
    setLogicalSwitchState(i, s.lsStates >> i & 1);
  // The UI keeps the bits of the functions that it evaluates itself apart
  modelFunctionsContext.activeFunctions = s.functions[0];
  modelFunctionsContext.activeSwitches = s.functionSwitches[0];
  globalFunctionsContext.activeFunctions = s.functions[1];
  globalFunctionsContext.activeSwitches = s.functionSwitches[1];
#if defined(FUNCTION_SWITCHES)
  for (uint8_t i = 0, bit = 0; i < switchGetMaxSwitches(); i++)
    if (switchIsCustomSwitch(i))
      g_model.cfsSetState(i, s.cfsState >> bit++ & 1);
#endif

  telemetryLive = true;
  telemetryStreaming =
      s.flags & FAST_TELEM_STREAMING ? TELEMETRY_TIMEOUT10ms : 0;
  // Without reset(), set() would calculate an average
  telemetryData.rssi.reset();
  telemetryData.rssi.set(s.rssi);
}

// The dead zone has moved the value of a multi-position pot. This restores the
// exact step, so that each function finds the same one as the RT.
static int filteredValue(uint8_t input, int16_t calibrated)
{
  const int pot = input - adcGetInputOffset(ADC_INPUT_FLEX);
  if (pot >= 0 && IS_POT_MULTIPOS(pot)) {
    auto* calib = (StepsCalibData*)&g_eeGeneral.calib[input];
    if (IS_MULTIPOS_CALIBRATED(calib)) {
      const int step = ((calibrated + RESX) * calib->count + RESX) / (2 * RESX);
      return limit<int>(0, step * (2 * RESX + 1) / calib->count, 2 * RESX) -
             RESX;
    }
  }
  return limit<int>(-RESX, calibrated, RESX);
}

static void applyInputs(const uint8_t* p)
{
  const uint8_t n = *p++;
  for (uint8_t i = 0; i < n; i++) {
    const auto v = read<InputValue>(p);
    setAnalogValue(i, v.raw);
    calibratedAnalogs[i] = v.calibrated;
    anaSetFiltered(i, filteredValue(i, v.calibrated));
  }
  switchPositions = read<StInputsTail>(p).switches;
  getSwitchesPosition(firstInputs);
  // Nobody has moved them: they must not end the splash screen
  if (firstInputs) inactivityCheckInputs();
  firstInputs = false;
  knowsPots = true;
  rtifUiHasInputs();
}

#if defined(THRTRACE)
// One value of the throttle graph for each interval of at least 10 s: the mean
// throttle from 0 to 32. Only the mixer has the samples, but the RT adds 0 to
// 16 to timeCum16ThrP in each second.
static void traceThrottle(const StTimers& s)
{
  const uint32_t seconds = s.sessionTimer - traceStart.sessionTimer;
  if (s.sessionTimer >= traceStart.sessionTimer &&
      s.timeCum16ThrP >= traceStart.timeCum16ThrP) {
    if (seconds < 10) return;
    s_traceBuf[s_traceWr % MAXTRACE] =
        (s.timeCum16ThrP - traceStart.timeCum16ThrP) * 2 / seconds;
    s_traceWr++;
  }  // else a reset, or a new model: a new interval
  traceStart = s;
}
#endif

static void applyTimers(const uint8_t* p)
{
  const auto s = read<StTimers>(p);
  for (uint8_t i = 0; i < MAX_TIMERS; i++) {
    timersStates[i].val = s.timers[i].value;
    timersStates[i].state = s.timers[i].state;
  }
  sessionTimer = s.sessionTimer;
  s_timeCumThr = s.timeCumThr;
  s_timeCum16ThrP = s.timeCum16ThrP;
#if defined(THRTRACE)
  traceThrottle(s);
#endif
}

static void applyTelem(const uint8_t* p, const uint8_t* end)
{
  while (p < end) {
    const auto item = read<TelemItem>(p);
    TelemetryItem& t = telemetryItems[item.idx];
    t.value = item.value;
    t.valueMin = item.min;
    t.valueMax = item.max;
    t.timeout = item.timeout;
    switch (item.kind) {
      case TELEM_CELLS:
        t.cells.count = *p++;
        memcpy(t.cells.values, p, t.cells.count * sizeof(CellValue));
        p += t.cells.count * sizeof(CellValue);
        break;
      case TELEM_GPS:
        t.gps.latitude = read<int32_t>(p);
        t.gps.longitude = read<int32_t>(p);
        break;
      case TELEM_DATETIME:
        memcpy(&t.datetime, p, TELEM_DATETIME_SIZE);
        p += TELEM_DATETIME_SIZE;
        break;
      case TELEM_TEXT: {
        const uint8_t len = *p++;
        memset(t.text, 0, sizeof(t.text));
        memcpy(t.text, p, len);
        p += len;
        break;
      }
    }
  }
}

static void applySlow(const uint8_t* p)
{
  const auto s = read<StSlow>(p);
  g_vbat100mV = s.vbat;
  trainerStatus = s.trainerState;
  if (!rtifUiMirrorOpen()) return;  // the others belong to the model
  uiLink.setTunnelCredit(s.telemCredit);
  rtifUiMirrorDiscovery(s.allowNewSensors);
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    const ModuleStatus& m = s.modules[i];
    moduleState[i].protocol = m.protocol;
    rtifUiMirrorModuleMode(i, m.mode);
    CrossfireModuleStatus& crsf = crossfireModuleStatus[i];
    crsf.isELRS = m.isELRS;
    crsf.major = m.major;
    crsf.minor = m.minor;
    crsf.revision = m.revision;
    memcpy(crsf.name, m.name, sizeof(m.name));
  }
}

static void applySub(const uint8_t* p)
{
  const uint8_t mask = *p++;
  if (mask & SUB_ANAS) readAll(p, anas);
  if (mask & SUB_EX_CHANS) readAll(p, ex_chans);
  if (mask & SUB_TRAINER) readAll(p, trainerInput);
}

static void applyTunnel(const uint8_t* p, uint8_t len)
{
  const uint8_t module = read<TunTelem>(p).module;
  if (module >= NUM_MODULES) return;
  len -= sizeof(TunTelem);
  const bool isMulti = isModuleMultimodule(module);
  // A change of the type is on its way, the packet can be from either module
  if (isMulti !=
      (moduleState[module].protocol == PROTOCOL_CHANNELS_MULTIMODULE))
    return;
  if (!isMulti)
    pushTelemetryDataToQueues((uint8_t*)p, len);
#if defined(MULTIMODULE)
  else
    multiPacketFromRt(module, p, len);
#endif
}

static void apply(const UiLink::Entry& e)
{
  const uint8_t* p = e.payload;
  // The model does not matter
  switch (e.type) {
    case UiLink::LINK_RESET:
      firstInputs = true;
      rtifUiSyncReset();
      rtifUiEndRfSession();
      return;
    case MSG_SYNC_ACK:
      rtifUiSyncAck(read<SyncAck>(p));
      return;
#if defined(MULTI_PROTOLIST)
    case MSG_EV_MULTI_LIST:
      MultiRfProtocols::instance(read<EvMultiList>(p).module)
          ->addListPart(p, e.len - sizeof(EvMultiList));
      return;
#endif
  }
  if (loading) return;
  switch (e.type) {
    case MSG_STATE_SUMMARY:
      rtifUiSyncSummary(read<StateSummary>(p));
      return;
    case MSG_EV_CONFIG_PATCH:
      rtifUiSyncPatch(p);
      return;
    case MSG_EV_OWNED:
      rtifUiOwnedEvent(p);
      return;
    case MSG_OWNED_DUMP:
      rtifUiOwnedDump(p);
      return;
    case MSG_ST_FAST:
      applyFast(p);
      return;
    case MSG_ST_INPUTS:
      applyInputs(p);
      return;
    case MSG_ST_SLOW:
      applySlow(p);
      return;
  }
  if (e.reliable) {
    // The RT still runs the previous model
    if (e.type != MSG_EV_POPUP && rtifUiOtherModel()) return;
    rtifUiEvent(e.type, p, e.len);
    return;
  }
  if (!rtifUiMirrorOpen()) return;
  switch (e.type) {
    case MSG_ST_TIMERS:
      applyTimers(p);
      break;
    case MSG_ST_TELEM:
      applyTelem(p, p + e.len);
      break;
    case MSG_ST_SUB:
      applySub(p);
      break;
    case MSG_TUN_TELEM_RX:
      applyTunnel(p, e.len);
      break;
  }
}

void rtifUiModelUnload()
{
  loading = true;
  rtifUiDemandChecks();
  rtifUiLuaUnload();
  rtifUiSyncUnload();
  rtifUiForgetRequests();
#if defined(THRTRACE)
  traceStart.sessionTimer = UINT32_MAX;  // the first ST_TIMERS starts it
#endif
  knowsPots = false;
  uiLink.resetTunnel();
  firstInputs = true;
  endTelemetry();
}

void rtifUiModelLoaded()
{
  loading = false;
  rtifUiSyncLoaded();
}

bool rtifUiIsLoading() { return loading; }

bool rtifUiKnowsPots() { return knowsPots; }

bool rtifUiLinkLost() { return linkLost; }

bool rtifUiCheckInputs()
{
  if (firstInputs) rtifUiShowNotice(STR_RT_NO_ANSWER);
  return !firstInputs;
}

uint8_t rtifUiSwitchPosition(uint8_t idx)
{
  return switchPositions >> (2 * idx) & 3;
}

// ---- Main loop

static UiHeartbeat uiHeartbeat;
static uint8_t subscription;

static void updateHeartbeat()
{
  // The start does not happen again, whatever a menu does with the mixer
  if (mixerTaskStarted()) uiHeartbeat.uiState = UI_RUNNING;
  uiHeartbeat.luaState = 0;
#if defined(LUA)
  if (luaState == INTERPRETER_RUNNING) uiHeartbeat.luaState |= 1 << 0;
  if (luaState >= INTERPRETER_RELOAD_PERMANENT_SCRIPTS &&
      luaState < INTERPRETER_RUNNING)
    uiHeartbeat.luaState |= 1 << 1;
#endif
  uiHeartbeat.uiLoopCounter++;
  uiLink.setHeartbeat(uiHeartbeat);
}

#if defined(MULTIMODULE) && defined(LUA)
// The bytes of the scripts for a Multi module. On other radios its driver takes
// them for the next frame.
static void sendMultiBytes()
{
  if (loading) return;
  // Not before the RT has the protocol that they are for
  static int protocols[NUM_MODULES];
  bool changed = false;
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    const int protocol =
        isModuleMultimodule(i) ? g_model.moduleData[i].multi.rfProtocol + 1 : 0;
    changed |= protocol != protocols[i];
    protocols[i] = protocol;
  }
  if (changed) {
    uiLink.resetTunnel();
    rtifUiSyncSettle();
  }
  if (!rtifUiSyncSettled() || !rtifUiTunnelReady()) return;
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    const MultiModuleStatus& status = getMultiModuleStatus(i);
    if (!isModuleMultimodule(i) || !status.isValid() || status.minor < 3 ||
        status.isBufferFull())
      continue;
    uint8_t bytes[PROTO_MULTI_TX];
    uint8_t* end = bytes;
    sendLuaData(end, i);
    if (rtifUiSendTunnel(i, bytes, end - bytes)) return;
  }
}
#endif

static const char* bannerText()
{
  if (const char* notice = rtifUiNotice()) return notice;
  // The RT of another build sends no ST_FAST, so this goes first
  if (uiLink.peer() == UiLink::PEER_OTHER_BUILD) return STR_RT_FW_DIFFERS;
  if (linkLost) return STR_RT_LINK_LOST;
  // These can be true at the same time
  static char lines[512];
  lines[0] = 0;
  for (const char* text :
       {rtifUiSyncBanner(), rtifUiModelBanner(), rtifUiRfBanner()}) {
    if (!text) continue;
    const size_t len = strlen(lines);
    snprintf(lines + len, sizeof(lines) - len, len ? "\n%s" : "%s", text);
  }
  return lines[0] ? lines : nullptr;
}

void rtifUiPoll()
{
  // Once, so that all below and the dialogs see the same
  linkLost = uiLink.lost();
  // One at a time: a message can open a dialog, which polls again. A result
  // comes in the order of the messages, so the state before it is still that
  // without the request.
  UiLink::Entry entry;
  UiLink::Result result;
  while (true) {
    if (uiLink.takeResult(result))
      rtifUiEndRequest(result);
    else if (uiLink.take(entry, loading))
      apply(entry);
    else
      break;
  }
  rtifUiLuaOutputs();
#if defined(MULTIMODULE) && defined(LUA)
  sendMultiBytes();
#endif
  rtifUiSyncPoll();
  rtifUiEvalRequests();
  if (linkLost) firstInputs = true;
  if (linkLost || !rtifUiMirrorOpen()) endTelemetry();
#if defined(VARIO)
  if (TELEMETRY_STREAMING() && !IS_FAI_ENABLED()) varioWakeup();
#endif
  rtifUiShowBanner(bannerText());
  updateHeartbeat();
  rtifUiEvalStart();
}

bool rtifUiTunnelReady()
{
  return rtifUiMirrorOpen() && !uiLink.lost() && uiLink.tunnelReady();
}

bool rtifUiSendTunnel(uint8_t module, const uint8_t* frame, uint8_t len)
{
  return rtifUiMirrorOpen() && uiLink.sendTunnel(module, frame, len);
}

void rtifUiReportActivity() { uiLink.reportActivity(); }

void rtifUiSubscribeTunnel()
{
  subscription |= SUB_TUN_TELEM_RX;
  uiLink.subscribe(subscription);
}

void rtifUiStart()
{
  // The simulator can start again
  loading = true;
  menuCalibrationState = CALIB_STEP_START;
  knowsPots = telemetryLive = false;
  linkLost = true;
  rtifUiDemandChecks();
  uiLink.resetTunnel();
  rtifUiSyncStart();
  switchPositions = 0;
  uiHeartbeat = {};
  uiLink.setHeartbeat(uiHeartbeat);
  // Every page, widget and script can read these values with getValue()
  subscription = SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER;
  uiLink.subscribe(subscription);

  stopping = stopped = false;
  task_create(&linkTaskId, linkTask, "rtif", linkStack, LINK_STACK_SIZE,
              LINK_TASK_PRIO);
}

void rtifUiStop()
{
  stopping = true;
  // The thread does not exist if the program ends during its start
  for (int ms = 0; !stopped && ms < 1000; ms++) sleep_ms(1);
  mixerTaskStop();
}
