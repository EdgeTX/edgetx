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

// Images and values of the RT that survive a reset (no-init block), and the
// start from them. Housekeeping is the only writer of the block.

#include "rtif/rt/rtif_rt_store.h"

#include <string.h>

#include "edgetx.h"
#include "hal/module_port.h"
#include "mixes.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif_build_id.h"
#include "switches.h"
#include "tasks/mixer_task.h"
#include "telemetry/telemetry_sensors.h"

using namespace rtif;

#define STATE_PERIOD 100   /*ms*/
#define SAFE_RUN_TIME 5000 /*ms*/

#if defined(SIMU)
RtNoInit rtNoInit;
#else
__attribute__((section(".rtif_noinit"))) RtNoInit rtNoInit;
#endif

volatile uint32_t rtStartCounter;

static bool isNewer(uint32_t a, uint32_t b) { return (int32_t)(a - b) > 0; }

static volatile bool storePending;  // an image has changed
void rtConfigChanged() { storePending = true; }

// ---- No-init block

static void savePersistentValues()
{
  saveTimers();
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    TelemetrySensor& sensor = g_model.telemetrySensors[i];
    if (sensor.type == TELEM_TYPE_CALCULATED && sensor.persistent)
      sensor.persistentValue = telemetryItems[i].value;
  }
}

static uint32_t headerCrc()
{
  return ~crc32Add(~0u, &rtNoInit.magic,
                   offsetof(RtNoInit, hdrCrc) - offsetof(RtNoInit, magic));
}

static uint32_t imageCrc()
{
  const RtNoInitImage& i = rtNoInit.image;
  return ~crc32Add(~0u, &i.modelId,
                   sizeof(i) - offsetof(RtNoInitImage, modelId));
}

static uint32_t stateCrc(const RtNoInitState& s)
{
  const uint32_t crc = crc32Add(~0u, &s, offsetof(RtNoInitState, crc));
  return ~crc32Add(crc, &s.pulsesOn,
                   sizeof(s) - offsetof(RtNoInitState, pulsesOn));
}

static void storeStartCounter()
{
  rtNoInit.bootId = rtStartCounter;
  rtNoInit.hdrCrc = headerCrc();
}

// A reset at any time in here leaves no state that belongs to the images
static void storeImages()
{
  RtNoInitImage& i = rtNoInit.image;
  scheduler_suspend();
  storePending = false;
  savePersistentValues();
  i.seq++;
  i.modelId = rtifActiveModelId;
  memcpy(i.model, &g_model, sizeof(i.model));
  memcpy(i.radio, &g_eeGeneral, sizeof(i.radio));
  rtifStoredCalib(*(RadioCoreData*)i.radio);
  scheduler_resume();
  rtTestPoint();
  i.crc = imageCrc();
  rtNoInit.magic = RT_NOINIT_MAGIC;
  memcpy(rtNoInit.buildId, RTIF_BUILD_ID, sizeof(rtNoInit.buildId));
  storeStartCounter();
}

static uint32_t stateSeq;
static uint32_t stateMs;
static bool storedPulsesOn;

static bool arePulsesOn() { return mixerTaskRunning() && !rtTakenModules; }

void rtStoreState()
{
  RtNoInitState& s = rtNoInit.states[++stateSeq & 1];
  storedPulsesOn = arePulsesOn();
  stateMs = time_get_ms();
  s.seq = stateSeq;
  s.imageSeq = rtNoInit.image.seq;
  s.pulsesOn = storedPulsesOn;
  scheduler_suspend();
  rtifOwnedSave(s.owned, s.rtNewer);
  for (int i = 0; i < MAX_TIMERS; i++) {
    s.timerVal[i] = timersStates[i].val;
    s.timerState[i] = timersStates[i].state;
  }
  s.functionSwitches = 0;
  for (int i = 0; i < DATA_FUNCTION_SWITCHES; i++)
    s.functionSwitches |= g_model.customSwitches[i].state << i;
  s.sessionTimer = sessionTimer;
  s.timeCumThr = s_timeCumThr;
  s.timeCum16ThrP = s_timeCum16ThrP;
  rtifLuaSave(s.luaOut, s.luaState);
  scheduler_resume();
  s.crc = stateCrc(s);
}

void rtStoreClear()
{
  rtNoInit.magic = 0;
  rtNoInit.boot.rfPins.set(0);
}

void rtSetRfPins(uint32_t pins) { rtNoInit.boot.rfPins.set(pins); }

void rtStoreEval()
{
  static bool safe;
  if (!safe && time_get_ms() >= SAFE_RUN_TIME) {
    safe = true;
    rtNoInit.boot.ignoreNvm.set(0);
    rtNoInit.boot.bootAttempts.set(0);
  }
  if (rtNoInit.bootId != rtStartCounter) storeStartCounter();

  const bool pulsesOn = arePulsesOn();
  if (storedPulsesOn && !pulsesOn) rtStoreState();
  if (storePending && !rtState) {
    storeImages();
    rtStoreState();
  } else if (!storePending && (pulsesOn != storedPulsesOn ||
                               time_get_ms() - stateMs >= STATE_PERIOD)) {
    rtStoreState();
  }
}

// ---- Start

// A board without a bootloader that sets it has a function of its own
__attribute__((weak)) uint8_t rtResetCause()
{
  const RtNoInitValue& cause = rtNoInit.boot.resetCause;
  return cause.valid() ? cause.value : RESET_POWER_ON;
}

static bool isBlockValid()
{
  return rtNoInit.magic == RT_NOINIT_MAGIC &&
         !memcmp(rtNoInit.buildId, RTIF_BUILD_ID, sizeof(rtNoInit.buildId)) &&
         rtNoInit.hdrCrc == headerCrc() && rtNoInit.image.crc == imageCrc();
}

// The newest valid one of the images. Null: none
static const RtNoInitState* newestState()
{
  const RtNoInitState* newest = nullptr;
  for (const RtNoInitState& s : rtNoInit.states)
    if (s.crc == stateCrc(s) && s.imageSeq == rtNoInit.image.seq &&
        (!newest || isNewer(s.seq, newest->seq)))
      newest = &s;
  return newest;
}

static bool isStateOk(const RtNoInitState& s)
{
  for (int i = 0; i < OWNED_COUNT; i++) {
    const OwnedValue v = toOwnedValue(i, s.owned[i]);
    if (!ownedValueOk(v.field, v.idx, v.value)) return false;
  }
  for (uint8_t state : s.timerState)
    if (state > TMR_STOPPED) return false;
  return true;
}

// With RF on, without any check of the inputs
static bool continueRun()
{
  const RtNoInitState* s = newestState();
  const RtNoInitImage& image = rtNoInit.image;
  if (!s || !s->pulsesOn || !isStateOk(*s) ||
      rtImageValidate(*(const ModelCoreData*)image.model) >= 0 ||
      rtImageValidate(*(const RadioCoreData*)image.radio) >= 0)
    return false;
  memcpy(&g_model, image.model, sizeof(g_model));
  memcpy(&g_eeGeneral, image.radio, sizeof(g_eeGeneral));
  rtifActiveModelId = image.modelId;
  rtState = 0;
  for (int i = 0; i < OWNED_COUNT; i++) writeOwned(g_model, i, s->owned[i]);
  rtifOwnedReset(s->rtNewer);
  for (int i = 0; i < MAX_TIMERS; i++) {
    timersStates[i].val = s->timerVal[i];
    timersStates[i].state = s->timerState[i];
  }
  for (int i = 0; i < DATA_FUNCTION_SWITCHES; i++)
    g_model.customSwitches[i].state = s->functionSwitches >> i & 1;
#if defined(FUNCTION_SWITCHES)
  // A switch that is on counts as pressed: a momentary one that was released
  // meanwhile goes off, and one that is still pressed does not change
  for (uint8_t i = 0; i < switchGetMaxSwitches(); i++)
    if (switchIsCustomSwitch(i) && g_model.cfsState(i))
      fsPreviousState |= 1u << i;
#endif
  g_model.sfPushState = 0;
  sessionTimer = s->sessionTimer;
  s_timeCumThr = s->timeCumThr;
  s_timeCum16ThrP = s->timeCum16ThrP;
  rtifLuaRestore(s->luaOut, s->luaState);
  stateSeq = s->seq;
  storedPulsesOn = true;
  logicalSwitchesInit(true);
  rtRestorePersistentSensors();
  return true;
}

static bool continues;
bool rtContinues() { return continues; }

static void startEmpty()
{
  for (uint8_t i = 0; i < NUM_MODULES; i++) modulePortSetPower(i, false);
  rtSupplyOffMs = time_get_ms();
  // The start counter stays
  rtStoreClear();
  memset(&rtNoInit.image, 0, sizeof(rtNoInit) - offsetof(RtNoInit, image));
  rtModelActivate();
  rtifOwnedReset(nullptr);
}

void rtStorageLoad()
{
  const bool powerOn = rtResetCause() & RESET_POWER_ON;
  const bool blockValid =
      !powerOn && !rtNoInit.boot.ignoreNvm.get() && isBlockValid();
  if (!powerOn) {
    rtStartCounter = rtNoInit.bootId + 1;
    storeStartCounter();
  }
  continues = blockValid && continueRun();
  if (!continues) startEmpty();
  rtClearPushes(g_model.customFn);
  rtClearPushes(g_eeGeneral.customFn);
  loadCurves();
  updateMixCount();
}
