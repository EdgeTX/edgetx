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

// Requests of the menus and scripts to the RT, and what happens when they end

#include <string.h>

#include "edgetx.h"
#include "os/sleep.h"
#include "os/time.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "telemetry/crossfire.h"

using namespace rtif;

// ---- Notices

constexpr uint32_t NOTICE_MS = 3000;
constexpr uint32_t FRESH_SESSION_MS = 200;  // two ST_TIMERS
constexpr uint32_t TAKE_SESSION_MS = 2000;

static const char* notice;
static uint32_t noticeMs;

void rtifUiShowNotice(const char* text)
{
  notice = text;
  noticeMs = time_get_ms();
}

const char* rtifUiNotice()
{
  if (notice && time_get_ms() - noticeMs >= NOTICE_MS) notice = nullptr;
  return notice;
}

// ---- Transmission

// Requests that the UI could not send since the last poll. The poll ends them
// like the others, so none fails without a word.
static bool calibRefused;
static bool otherRefused;

// Only scripts send the first two, and very often. The UI repeats the third
// one, and a banner shows that RF is off.
static bool isSilent(uint8_t cmdId)
{
  return cmdId == CMD_TELEM_VALUE || cmdId == CMD_STICKY_LS ||
         cmdId == CMD_START_RF;
}

bool rtifUiIsForModel(const uint8_t* cmd)
{
  switch (cmd[offsetof(Cmd, cmdId)]) {
    case CMD_CALIB:
    case CMD_RESET_GLOBAL_TIMER:
      return false;
    case CMD_SET_MODULE_MODE:  // the end of a state is never wrong
      return cmd[offsetof(CmdSetModuleMode, mode)] != MODULE_MODE_NORMAL;
    default:
      return true;
  }
}

static bool refuse(uint8_t cmdId)
{
  if (!isSilent(cmdId)) otherRefused = true;
  return false;
}

// The settings are on their way to the RT. A few commands wait until it has
// them, because they are still right then: a restart of a module and a bind
// always, as the user has just chosen the settings for them, values of timers
// and sticky switches as long as the RT does not run this model. The last one
// for a target counts.
static struct {
  uint8_t restart, bind;  // a bit for each module
  uint8_t timers;
  uint64_t sticky, stickyOn;
  CmdTimer timer[MAX_TIMERS];
} waiting;
static_assert(MAX_LOGICAL_SWITCHES <= 64, "sticky");

bool rtifUiWaitsForSettings() { return waiting.restart || waiting.bind; }

static bool isWaiting()
{
  return rtifUiWaitsForSettings() || waiting.timers || waiting.sticky;
}

static bool waitsForSettings(const uint8_t* cmd)
{
  const uint8_t cmdId = cmd[offsetof(Cmd, cmdId)];
  return cmdId == CMD_RESTART_MODULE ||
         (cmdId == CMD_SET_MODULE_MODE &&
          cmd[offsetof(CmdSetModuleMode, mode)] == MODULE_MODE_BIND);
}

static bool waitsForModel(uint8_t cmdId)
{
  return cmdId == CMD_TIMER || cmdId == CMD_STICKY_LS;
}

// An earlier one for the same target ends
static void forget(const uint8_t* cmd)
{
  switch (cmd[offsetof(Cmd, cmdId)]) {
    case CMD_SET_MODULE_MODE:
      waiting.bind &= ~(1 << cmd[offsetof(CmdSetModuleMode, module)]);
      break;
    case CMD_TIMER:
      waiting.timers &= ~(1 << cmd[offsetof(CmdTimer, idx)]);
      break;
    case CMD_STICKY_LS:
      waiting.sticky &= ~(1ull << cmd[offsetof(CmdStickyLs, idx)]);
      break;
  }
}

static void wait(const uint8_t* cmd)
{
  const uint8_t arg = cmd[sizeof(Cmd)];
  switch (cmd[offsetof(Cmd, cmdId)]) {
    case CMD_RESTART_MODULE:
      waiting.restart |= 1 << arg;
      rtifUiSyncSettle();
      break;
    case CMD_SET_MODULE_MODE:
      waiting.bind |= 1 << arg;
      rtifUiSyncSettle();
      break;
    case CMD_TIMER: {
      const uint8_t idx = cmd[offsetof(CmdTimer, idx)];
      memcpy(&waiting.timer[idx], cmd, sizeof(CmdTimer));
      waiting.timers |= 1 << idx;
      break;
    }
    case CMD_STICKY_LS: {
      const uint64_t bit = 1ull << arg;
      waiting.sticky |= bit;
      waiting.stickyOn &= ~bit;
      if (cmd[offsetof(CmdStickyLs, on)]) waiting.stickyOn |= bit;
      break;
    }
  }
}

template <class T>
static bool send(const T& cmd)
{
  const uint8_t* bytes = (const uint8_t*)&cmd;
  const uint8_t cmdId = bytes[offsetof(Cmd, cmdId)];
  forget(bytes);
  if (rtifUiIsForModel(bytes)) {
    if (rtifUiIsLoading() || uiLink.peer() != UiLink::PEER_UP)
      return refuse(cmdId);
    if (waitsForSettings(bytes) ||
        (waitsForModel(cmdId) && !rtifUiMirrorOpen())) {
      wait(bytes);
      return true;
    }
    if (!rtifUiMirrorOpen()) return refuse(cmdId);
  }
  return uiLink.request(cmd) || refuse(cmdId);
}

bool rtifUiRequest(uint8_t cmdId, uint8_t arg)
{
  return send(CmdOneArg{cmdId, 0, arg});
}

bool rtifUiFlightReset() { return send(Cmd{CMD_FLIGHT_RESET, 0}); }

bool rtifUiTimer(uint8_t op, uint8_t idx, int32_t value)
{
  return send(CmdTimer{CMD_TIMER, 0, op, idx, value});
}

bool rtifUiTelem(uint8_t op, uint8_t idx)
{
  return send(CmdTelem{CMD_TELEM, 0, op, idx});
}

static void sendTrimOp(uint8_t op, uint8_t ch)
{
  send(CmdTrimOp{CMD_TRIM_OP, 0, op, ch});
}

void copySticksToOffset(uint8_t ch) { sendTrimOp(TRIM_OP_STICKS_TO_OFFSET, ch); }

void copyTrimsToOffset(uint8_t ch) { sendTrimOp(TRIM_OP_TRIMS_TO_OFFSET, ch); }

void copyMinMaxToOutputs(uint8_t ch)
{
  sendTrimOp(TRIM_OP_MIN_MAX_TO_OUTPUTS, ch);
}

void moveTrimsToOffsets() { sendTrimOp(TRIM_OP_MOVE_TRIMS, 0); }

bool rtifUiStickySwitch(uint8_t idx, bool on)
{
  return send(CmdStickyLs{CMD_STICKY_LS, 0, idx, on});
}

void rtifUiTelemValue(const CmdTelemValue& cmd)
{
  if (!rtifUiMirrorOpen()) return;
  // These come in parts, each of them counts
  if (cmd.unit == UNIT_CELLS || cmd.unit == UNIT_DATETIME)
    uiLink.request(cmd);
  else
    uiLink.requestLatest(cmd);
}

void rtifUiResetGlobalTimer(uint8_t type)
{
  if (!rtifUiRequest(CMD_RESET_GLOBAL_TIMER, type)) return;
  if (type != GLOBAL_TIMER_TOTAL && type != GLOBAL_TIMER_ALL) return;
  g_eeGeneral.globalTimer = 0;
  storageDirty(EE_GENERAL);
}

static bool sessionWaits;  // the RT has not answered
static bool sessionTaken;

static void pollFor(uint32_t ms, bool untilAnswer)
{
  const uint32_t startMs = time_get_ms();
  while (time_get_ms() - startMs < ms && (!untilAnswer || sessionWaits)) {
    sleep_ms(1);
    rtifUiPoll();
  }
}

uint16_t rtifUiTakeSession()
{
  // The queue can be full of values from before the saving
  rtifUiPoll();
  sessionTimer = 0;
  pollFor(FRESH_SESSION_MS, false);
  const uint16_t session = sessionTimer;
  if (!session || uiLink.lost() || uiLink.peer() != UiLink::PEER_UP ||
      !rtifUiMirrorOpen())
    return 0;
  sessionTaken = false;
  sessionWaits = rtifUiRequest(CMD_RESET_GLOBAL_TIMER, GLOBAL_TIMER_SESSION);
  pollFor(TAKE_SESSION_MS, true);
  sessionWaits = false;
  if (!sessionTaken) return 0;
  sessionTimer = 0;
  return session;
}

bool rtifUiLuaMayRequest(uint8_t cmdId)
{
  // The banner tells it already. A script can ask in each run, so its notice
  // would hide the banner for ever.
  if (uiLink.peer() != UiLink::PEER_UP) return false;
  if (!rtifUiMirrorOpen() && cmdId != CMD_RESET_GLOBAL_TIMER)
    return waitsForModel(cmdId) && !rtifUiIsLoading() &&
           !rtifUiSyncModelBlocked();
  return uiLink.luaMayRequest() || refuse(cmdId);
}

// ---- Mode of a module, discovery of sensors

static uint8_t openModes[NUM_MODULES];  // unanswered commands
static uint8_t openDiscoveries;
static bool normalWanted[NUM_MODULES];  // the last mode that the UI has set

static bool requestMode(uint8_t module, uint8_t mode)
{
  if (!uiLink.request(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, module, mode}))
    return false;
  openModes[module]++;
  return true;
}

// The RT will not execute the mode that the UI shows
static void endMode(uint8_t module)
{
  moduleState[module].mode = MODULE_MODE_NORMAL;
  normalWanted[module] = true;
  // An earlier one can still be active there
  requestMode(module, MODULE_MODE_NORMAL);
}

static bool waitsWithBind(uint8_t module) { return waiting.bind >> module & 1; }

void rtifUiSetModuleMode(uint8_t module, uint8_t mode)
{
  const bool isNew = moduleState[module].mode != mode;
  moduleState[module].mode = mode;
  normalWanted[module] = mode == MODULE_MODE_NORMAL;
  if (!isNew) return;
  if (!send(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, module, mode}))
    endMode(module);
  else if (!waitsWithBind(module))
    openModes[module]++;
}

void rtifUiMirrorModuleMode(uint8_t module, uint8_t mode)
{
  if (openModes[module] || waitsWithBind(module)) return;
  // A lost command must not leave the module in this mode
  if (normalWanted[module] &&
      (mode == MODULE_MODE_BIND || mode == MODULE_MODE_RANGECHECK))
    requestMode(module, MODULE_MODE_NORMAL);
  else
    moduleState[module].mode = mode;
}

void rtifUiDiscoverSensors(bool on)
{
  if (!rtifUiRequest(CMD_DISCOVER_SENSORS, on)) return;
  allowNewSensors = on;
  openDiscoveries++;
}

void rtifUiMirrorDiscovery(bool on)
{
  if (!openDiscoveries) allowNewSensors = on;
}

// ---- End of the waiting commands

void rtifUiForgetRequests()
{
  for (uint8_t i = 0; i < NUM_MODULES; i++)
    if (waitsWithBind(i)) moduleState[i].mode = MODULE_MODE_NORMAL;
  waiting = {};
  memset(normalWanted, 0, sizeof(normalWanted));
}

void rtifUiDropWaiting(bool all)
{
  if (all ? !isWaiting() : !rtifUiWaitsForSettings()) return;
  const uint8_t bind = waiting.bind;
  waiting.restart = waiting.bind = 0;
  if (all) waiting.timers = waiting.sticky = 0;
  for (uint8_t i = 0; i < NUM_MODULES; i++)
    if (bind >> i & 1) endMode(i);
  otherRefused = true;
}

// What finds no place now stays
static void sendWaiting()
{
  if (rtifUiMirrorOpen()) {
    for (uint8_t i = 0; i < MAX_TIMERS; i++)
      if (waiting.timers >> i & 1 && uiLink.request(waiting.timer[i]))
        waiting.timers &= ~(1 << i);
    for (uint8_t i = 0; i < MAX_LOGICAL_SWITCHES; i++)
      if (waiting.sticky >> i & 1 &&
          uiLink.request(CmdStickyLs{CMD_STICKY_LS, 0, i,
                                     (uint8_t)(waiting.stickyOn >> i & 1)}))
        waiting.sticky &= ~(1ull << i);
  }
  if (!rtifUiWaitsForSettings() || !rtifUiSyncSettled()) return;
  for (uint8_t i = 0; i < NUM_MODULES; i++)
    if (waiting.restart >> i & 1 &&
        uiLink.request(CmdOneArg{CMD_RESTART_MODULE, 0, i}))
      waiting.restart &= ~(1 << i);
  for (uint8_t i = 0; i < NUM_MODULES; i++)
    if (!waiting.restart && waitsWithBind(i) &&
        requestMode(i, MODULE_MODE_BIND))
      waiting.bind &= ~(1 << i);
}

// ---- Calibration. The page goes through its steps at once. If the RT has not
// followed one of them, the page starts again, and the RT has to get a START:
// it must not stay in a calibration.

constexpr uint8_t NO_STEP = 0xFF;

static uint8_t calibStep = NO_STEP;  // the last one sent in this session
static uint32_t calibSession;
static bool calibrates;  // until the RT has answered the last step or a START
static enum : uint8_t { NO_ABORT, ABORT_DUE, ABORT_SENT } calibAbort;

static bool sendCalibStep(uint8_t step)
{
  if (!uiLink.request(CmdOneArg{CMD_CALIB, 0, step})) return false;
  calibStep = step;
  if (step != CALIB_STEP_START) calibrates = true;
  if (step == CALIB_STEP_START && calibAbort) calibAbort = ABORT_SENT;
  return true;
}

void rtifUiCalibrate(uint8_t step)
{
  if (step == calibStep || sendCalibStep(step)) return;
  if (step != CALIB_STEP_START)
    calibRefused = true;
  else if (uiLink.peer() == UiLink::PEER_UP)
    calibAbort = ABORT_DUE;  // directly after a load: the next poll sends it
  else
    otherRefused = true;
}

bool rtifUiCalibrates() { return calibrates; }

void adcCalibSetMidPoint() { rtifUiCalibrate(CALIB_STEP_MIDPOINT); }

void adcCalibSetMinMax() { rtifUiCalibrate(CALIB_STEP_MOVE_STICKS); }

void adcCalibStore() { rtifUiCalibrate(CALIB_STEP_STORE); }

static void failCalibration()
{
  menuCalibrationState = CALIB_STEP_START;
  calibAbort = ABORT_DUE;
  rtifUiShowNotice(STR_CALIB_NOT_STORED);
}

// ---- End of the requests

void rtifUiEndRequest(const UiLink::Result& r)
{
  const bool ok = r.status == STATUS_OK;
  switch (r.cmdId) {
    case CMD_SET_MODULE_MODE:
      openModes[r.arg]--;
      break;
    case CMD_DISCOVER_SENSORS:
      openDiscoveries--;
      break;
    case CMD_START_RF:
      rtifUiStartAnswered();
      break;
    case CMD_REBOOT:
      if (ok) rtifUiRtReboots();
      break;
    case CMD_RESET_GLOBAL_TIMER:
      if (r.arg != GLOBAL_TIMER_SESSION || !sessionWaits) break;
      sessionTaken = ok;
      sessionWaits = false;
      break;
    case CMD_CALIB:
      if (r.arg != CALIB_STEP_START) {
        if (!ok) {
          failCalibration();
        } else if (r.arg == CALIB_STEP_STORE) {
          calibrates = false;
          rtifUiCalibrationStored();
        }
        return;
      }
      if (calibStep == CALIB_STEP_START) calibrates = false;
      if (calibAbort == ABORT_SENT) {
        calibAbort =
            r.status == UiLink::Result::NO_ANSWER ? ABORT_DUE : NO_ABORT;
        return;  // the user knows already or need not know
      }
      break;
  }
  if (ok || isSilent(r.cmdId)) return;
  rtifUiShowNotice(r.status == UiLink::Result::NO_ANSWER
                       ? STR_RT_NO_ANSWER
                       : STR_RT_REFUSED_REQUEST);
}

void rtifUiEvalRequests()
{
  sendWaiting();
  const bool up = uiLink.peer() == UiLink::PEER_UP;
  if (otherRefused)
    rtifUiShowNotice(up ? STR_RT_REFUSED_REQUEST : STR_RT_NO_ANSWER);
  if (calibRefused) failCalibration();
  otherRefused = calibRefused = false;
  const uint32_t session = uiLink.session();
  if (calibSession != session) {
    calibStep = NO_STEP;
    calibrates = false;
  }
  calibSession = session;
  if (calibAbort == ABORT_DUE) sendCalibStep(CALIB_STEP_START);
}
