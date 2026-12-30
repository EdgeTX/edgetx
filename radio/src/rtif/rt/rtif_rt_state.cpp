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

// The state messages of the RT. Only the link task uses this file.

#include <string.h>

#include "crc.h"
#include "edgetx.h"
#include "hal/adc_driver.h"
#include "hal/key_driver.h"
#include "hal/switch_driver.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"
#include "switches.h"
#include "tasks/mixer_task.h"
#include "telemetry/crossfire.h"
#include "telemetry/telemetry.h"
#include "telemetry/telemetry_sensors.h"
#include "trainer.h"

using namespace rtif;

static uint8_t subscription;
// The part of the subscription that ST_SUB carries
#define SUB_STATE (SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER)

// ---- Contents. The functions run while the scheduler is suspended and return
// the length of the payload.

extern uint8_t trainerStatus;

static uint8_t fillStateMin(uint8_t* p)
{
  StateMin& s = *(StateMin*)p;
  s.rfActive = mixerTaskRunning() && !rtTakenModules;
  s.telemQuiet = !telemetryStreaming && time_get_ms() - lastTelemRxMs >= 2000;
  s.vbatOk = g_vbat100mV >= g_eeGeneral.vBatWarn + 2;
  s.reserved = 0;
  s.usbPower = 0;
  return sizeof(StateMin);
}

static uint8_t fillFast(uint8_t* p)
{
  static_assert(MAX_LOGICAL_SWITCHES == PROTO_LOGICAL_SWITCHES, "lsStates");
  static_assert(sizeof(channelOutputs) == sizeof(StFast::channels), "channels");

  StFast& s = *(StFast*)p;
  memset(&s, 0, sizeof(s));
  if (mixerTaskRunning()) s.flags |= FAST_PULSES;
  if (telemetryStreaming) s.flags |= FAST_TELEM_STREAMING;
  if (rtState & SUMMARY_NO_MODEL) s.flags |= FAST_NO_MODEL;
  if (rtifConfirmPending()) s.flags |= FAST_CONFIRM_PENDING;
  s.startupHold = startupHold;
  s.flightMode = mixerCurrentFlightMode;
  s.rssi = telemetryData.rssi.value();
#if defined(FUNCTION_SWITCHES)
  for (uint8_t i = 0, bit = 0; i < switchGetMaxSwitches(); i++)
    if (switchIsCustomSwitch(i)) s.cfsState |= g_model.cfsState(i) << bit++;
#endif
  for (uint8_t i = 0; i < MAX_LOGICAL_SWITCHES; i++)
    if (getSwitch(SWSRC_FIRST_LOGICAL_SWITCH + i)) s.lsStates |= 1ull << i;
  s.functions[0] = modelFunctionsContext.activeFunctions;
  s.functions[1] = globalFunctionsContext.activeFunctions;
  s.functionSwitches[0] = modelFunctionsContext.activeSwitches;
  s.functionSwitches[1] = globalFunctionsContext.activeSwitches;
  memcpy(s.channels, channelOutputs, sizeof(s.channels));
  return sizeof(s);
}

static uint8_t fillInputs(uint8_t* p)
{
  uint8_t* start = p;
  const uint8_t n = adcGetMaxCalibratedInputs();
  *p++ = n;
  for (uint8_t i = 0; i < n; i++) {
    const InputValue v = {getAnalogValue(i), calibratedAnalogs[i]};
    memcpy(p, &v, sizeof(v));
    p += sizeof(v);
  }
  StInputsTail tail = {0, readKeys() & ~rtifMaskedKeys, readTrims()};
  for (uint8_t i = 0; i < switchGetMaxAllSwitches(); i++)
    tail.switches |= (uint64_t)switchGetPosition(i) << (2 * i);
  memcpy(p, &tail, sizeof(tail));
  return p + sizeof(tail) - start;
}

static uint8_t fillTimers(uint8_t* p)
{
  static_assert(MAX_TIMERS == PROTO_TIMERS, "timers");

  StTimers& s = *(StTimers*)p;
  for (uint8_t i = 0; i < MAX_TIMERS; i++)
    s.timers[i] = {timersStates[i].val, timersStates[i].state};
  s.sessionTimer = sessionTimer;
  s.timeCumThr = s_timeCumThr;
  s.timeCum16ThrP = s_timeCum16ThrP;
  s.flashLoaded = rtFlashLoaded >> TARGET_MODEL & 1;
  return sizeof(s);
}

static uint8_t fillSlow(uint8_t* p)
{
  static_assert(NUM_MODULES <= PROTO_MODULES, "modules");
  static_assert(sizeof(ModuleStatus::name) == CRSF_NAME_MAXSIZE, "name");

  StSlow& s = *(StSlow*)p;
  memset(&s, 0, sizeof(s));
  s.vbat = g_vbat100mV;
  s.flashErr = rtFlashErr;
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    const CrossfireModuleStatus& crsf = crossfireModuleStatus[i];
    ModuleStatus& m = s.modules[i];
    m.protocol = moduleState[i].protocol;
    m.mode = moduleState[i].mode;
    m.isELRS = crsf.isELRS;
    m.major = crsf.major;
    m.minor = crsf.minor;
    m.revision = crsf.revision;
    strncpy(m.name, crsf.name, sizeof(m.name) - 1);
  }
  s.allowNewSensors = allowNewSensors;
  s.trainerState = trainerStatus;
  s.telemCredit = outputTelemetryBuffer.isAvailable();
  return sizeof(s);
}

template <class T, size_t N>
static uint8_t* put(uint8_t* p, const T (&values)[N])
{
  memcpy(p, values, sizeof(values));
  return p + sizeof(values);
}

static uint8_t fillSub(uint8_t* p)
{
  static_assert(DIM(anas) == PROTO_SUB_ANAS, "anas");
  static_assert(DIM(ex_chans) == PROTO_SUB_EX_CHANS, "ex_chans");
  static_assert(DIM(trainerInput) == PROTO_SUB_TRAINER, "trainerInput");

  uint8_t* start = p;
  *p++ = subscription & SUB_STATE;
  if (subscription & SUB_ANAS) p = put(p, anas);
  if (subscription & SUB_EX_CHANS) p = put(p, ex_chans);
  if (subscription & SUB_TRAINER) p = put(p, trainerInput);
  return p - start;
}

// ---- Telemetry

#define TELEM_PERIOD 100
// Every item is sent at least once in so many passes, also without a change
#define TELEM_TURNS 18

static size_t writeSlot(uint8_t* p, size_t room, uint8_t idx, uint8_t unit,
                        const TelemetryItem& t)
{
  TelemItem item = {idx,     TELEM_NONE, t.timeout,
                    t.value, t.valueMin, t.valueMax};
  switch (unit) {
    case UNIT_CELLS:
      static_assert(sizeof(CellValue) == 2, "cells");
      item.kind = TELEM_CELLS;
      return writeTelemItem(p, room, item, t.cells.values, t.cells.count);
    case UNIT_GPS:
      item.kind = TELEM_GPS;
      return writeTelemItem(p, room, item, &t.gps, 0);
    case UNIT_DATETIME:
      item.kind = TELEM_DATETIME;
      return writeTelemItem(p, room, item, &t.datetime, 0);
    case UNIT_TEXT:
      item.kind = TELEM_TEXT;
      return writeTelemItem(p, room, item, t.text,
                            strnlen(t.text, sizeof(t.text)));
    default:
      return writeTelemItem(p, room, item, nullptr, 0);
  }
}

// One pass over all sensors sends the items that have changed or whose turn it
// is. If the message is full, the next one continues the pass. A CRC stands
// for the last value that was sent; if two values have the same one, the turn
// corrects it. Runs without a suspended scheduler. Sets the time of the last
// pass, or of the next message.
static uint8_t fillTelem(uint8_t* p, uint32_t nowMs, uint32_t& lastMs)
{
  static_assert(MAX_TELEMETRY_SENSORS == PROTO_SENSORS, "sensors");
  static uint16_t crcs[MAX_TELEMETRY_SENSORS];
  static uint8_t slot;
  static uint8_t turn;
  static uint32_t passMs;

  if (slot == 0) passMs = nowMs;
  size_t len = 0;
  for (; slot < MAX_TELEMETRY_SENSORS; slot++) {
    scheduler_suspend();
    const TelemetrySensor& sensor = g_model.telemetrySensors[slot];
    const bool used = sensor.isAvailable();
    const uint8_t unit = sensor.unit;
    const TelemetryItem item = telemetryItems[slot];
    scheduler_resume();
    if (!used) continue;
    const size_t n = writeSlot(p + len, MAX_PAYLOAD - len, slot, unit, item);
    if (!n) {
      lastMs = nowMs - TELEM_PERIOD;
      return len;
    }
    const uint16_t crc = crc16(CRC_1021, p + len, n);
    if (crc == crcs[slot] && slot % TELEM_TURNS != turn) continue;
    crcs[slot] = crc;
    len += n;
  }
  slot = 0;
  turn = (turn + 1) % TELEM_TURNS;
  lastMs = passMs;
  return len;
}

// ---- Selection of the next state message

struct StateMsg {
  uint8_t type;
  uint16_t period;
  uint8_t (*fill)(uint8_t* p);
};

// The first one is the only one that another build understands
static const StateMsg stateMsgs[] = {
    {MSG_STATE_MIN, 500, fillStateMin},    {MSG_ST_FAST, 20, fillFast},
    {MSG_ST_INPUTS, 20, fillInputs},       {MSG_ST_TIMERS, 100, fillTimers},
    {MSG_ST_SLOW, 100, fillSlow},          {MSG_ST_SUB, 40, fillSub},
    {MSG_ST_TELEM, TELEM_PERIOD, nullptr},
};
static uint32_t stateMs[DIM(stateMsgs)];  // last transmission

// The state message that has been due for the longest time, or -1
static int dueState(const Link& link, uint32_t nowMs)
{
  const int n = link.up() && link.buildMatch() ? DIM(stateMsgs) : 1;
  int best = -1;
  uint32_t longest = 0;
  for (int i = 0; i < n; i++) {
    const uint32_t elapsed = nowMs - stateMs[i];
    const uint32_t period = stateMsgs[i].period;
    if (elapsed < period) continue;
    if (stateMsgs[i].type == MSG_ST_SUB && !(subscription & SUB_STATE))
      continue;
    if (best < 0 || elapsed - period > longest) {
      best = i;
      longest = elapsed - period;
    }
  }
  return best;
}

// ST_SLOW is sent only if it has changed, or every 500 ms
static bool skipSlow(const uint8_t* payload, uint32_t nowMs)
{
  static uint8_t last[sizeof(StSlow)];
  static uint32_t lastMs;
  if (nowMs - lastMs < 500 && !memcmp(last, payload, sizeof(last))) return true;
  memcpy(last, payload, sizeof(last));
  lastMs = nowMs;
  return false;
}

size_t rtifStateMessage(Link& link, uint8_t subscribed, uint8_t* msg,
                        uint32_t nowMs)
{
  static uint8_t payload[MAX_PAYLOAD];
  subscription = subscribed;
  for (int i; (i = dueState(link, nowMs)) >= 0;) {
    const StateMsg& s = stateMsgs[i];
    stateMs[i] = nowMs;
    uint8_t len;
    if (s.type == MSG_ST_TELEM) {
      len = fillTelem(payload, nowMs, stateMs[i]);
      if (!len) continue;
    } else {
      scheduler_suspend();
      len = s.fill(payload);
      scheduler_resume();
      if (s.type == MSG_ST_SLOW && skipSlow(payload, nowMs)) continue;
    }
    return link.unreliable(s.type, payload, len, msg);
  }
  return 0;
}
