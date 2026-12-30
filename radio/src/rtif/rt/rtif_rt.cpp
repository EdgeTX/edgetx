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

#include "rtif/rt/rtif_rt.h"

#include "board.h"
#include "edgetx.h"
#include "hal/key_driver.h"
#include "hal/watchdog_driver.h"
#include "inactivity_timer.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"
#include "rtif/rtif_config.h"
#include "switches.h"
#include "tasks/mixer_task.h"

using namespace rtif;

#define RT_TASK_TIMEOUT 200 /*ms*/

volatile uint8_t rtState = SUMMARY_NO_RADIO | SUMMARY_NO_MODEL;
uint8_t menuCalibrationState;
volatile bool rtFlightResetPending;
volatile bool uiLink;
bool rtModelSwitching;
volatile uint8_t rtRestartPending;
volatile uint32_t lastTelemRxMs;
volatile uint32_t rtMixerCount;
volatile uint32_t rtTimerTaskMs;
static volatile uint32_t rtHousekeepingMs;

// ---- Startup hold and start of the pulses. Housekeeping writes the variables,
// the link task reads startupHold.

#define HOLD_REPORT_TIME 1000 /*ms*/
#define SUPPLY_OFF_TIME 200   /*ms*/

static_assert(__builtin_popcount(RTIF_SKIP_KEYS) >= 2 &&
                  __builtin_popcount(RTIF_CONFIRM_KEYS) >= 2,
              "a combination needs two keys");
static_assert((RTIF_SKIP_KEYS & ~RTIF_CONFIRM_KEYS) &&
                  (RTIF_CONFIRM_KEYS & ~RTIF_SKIP_KEYS),
              "one combination contains the other");

volatile uint8_t startupHold;
static uint8_t releasedHolds;  // until the pulses start
static uint32_t holdReportMs;
// The pulses were on before the model switch: only a hold prevents their start
static bool resuming;

static bool isCalibrated() { return g_eeGeneral.chkSum == evalChkSum(); }

bool rtThrottleOk()
{
  return rtState || !isCalibrated() || !isThrottleWarningAlertNeeded();
}

static uint8_t startupWarnings()
{
  if (rtState) return 0;
  uint8_t holds = rtThrottleOk() ? 0 : HOLD_THROTTLE;
  uint16_t badPots = 0;
  isSwitchWarningRequired(badPots);  // does not tell switches from pots
  if (isAnySwitchWrong()) holds |= HOLD_SWITCHES;
  if (badPots) holds |= HOLD_POTS;
  return holds;
}

void rtStartupEvaluate()
{
  if (!mixerTaskRunning()) return;  // rtEvalStartup() does it all the time
  startupHold = startupWarnings();
  holdReportMs = time_get_ms();
}

void rtStartupAck(uint8_t holds)
{
  if (!mixerTaskRunning()) releasedHolds |= holds & startupHold;
}

static bool keysWereUp;  // during this hold, since the last skip
static uint8_t skipPeriods;

// Exactly these keys in two periods in a row, pressed during the hold. Once per
// press.
static bool isSkipPressed()
{
  const uint32_t keys = readKeys();
  if (!startupHold)
    keysWereUp = false;
  else if (!(keys & RTIF_SKIP_KEYS))
    keysWereUp = true;
  skipPeriods = keys == RTIF_SKIP_KEYS && keysWereUp ? skipPeriods + 1 : 0;
  if (skipPeriods < 2) return false;
  keysWereUp = false;
  return true;
}

// The first reason that keeps the pulses off, 0: none
static uint8_t offPattern()
{
  if (startupHold & HOLD_THROTTLE) return PATTERN_HOLD_THROTTLE;
  if (startupHold & HOLD_SWITCHES) return PATTERN_HOLD_SWITCHES;
  if (startupHold & HOLD_POTS) return PATTERN_HOLD_POTS;
  if (startupHold & HOLD_LUA) return PATTERN_HOLD_THROTTLE;
  if (resuming) return 0;
  if (rtState & SUMMARY_NO_RADIO) return PATTERN_NO_RADIO;
  if (rtState & SUMMARY_NO_MODEL) return PATTERN_NO_MODEL;
  if (!isCalibrated() || menuCalibrationState) return PATTERN_NOT_CALIBRATED;
  return 0;
}

static uint8_t signalled;

// Once when the reason changes, as the dialogs of an unsplit radio
static void signalReason(uint8_t pattern)
{
  if (pattern == signalled) return;
  signalled = pattern;
  if (pattern && g_eeGeneral.beepMode >= e_mode_alarms) boardPattern(pattern);
}

bool rtSupplyDischarged()
{
  return time_get_ms() - rtSupplyOffMs >= SUPPLY_OFF_TIME;
}

void rtStartupBegin(bool pulsesWereOn)
{
  releasedHolds = 0;
  signalled = 0;
  resuming = pulsesWereOn;
  // Keys that are already pressed must not skip a hold of the new model
  keysWereUp = false;
  skipPeriods = 0;
}

void rtEvalStartup()
{
  const uint32_t now = time_get_ms();
  if (mixerTaskRunning()) {
    if (now - holdReportMs >= HOLD_REPORT_TIME) startupHold = 0;
    return;
  }

  const uint8_t luaHold = rtifLuaHold() && !rtState ? HOLD_LUA : 0;
  startupHold = (startupWarnings() | luaHold) & ~releasedHolds;
  if (startupHold) resuming = false;
  if (isSkipPressed()) {
    releasedHolds |= startupHold;
    startupHold = 0;
  }
  const uint8_t reason = offPattern();
  signalReason(reason);
  if (reason || !rtSupplyDischarged() || rtStoreMarksSlots()) return;
  releasedHolds = 0;
  resuming = false;
  rtifLuaEndHold();
  // The start initialises all modules, except one with an open port. This one
  // has no pending restart.
  rtRestartPending = 0;
  START_SILENCE_PERIOD();
  pulsesStart();
}

void rtWatchdogFeed()
{
  // Read the current time last: a task that runs in between would otherwise
  // be ahead of it, and the difference would wrap
  uint32_t timerMs = rtTimerTaskMs;
  uint32_t housekeepingMs = rtHousekeepingMs;
  uint32_t now = time_get_ms();
  if (now - timerMs < RT_TASK_TIMEOUT && now - housekeepingMs < RT_TASK_TIMEOUT)
    WDG_RESET();
}

void rtHousekeepingAlive()
{
  rtHousekeepingMs = time_get_ms();
  if (!mixerTaskRunning()) rtWatchdogFeed();
}

// Of the menus task: here it has no menus
void perMain()
{
  rtHousekeepingAlive();

  // The mixer samples the inputs while it runs
  if (!mixerTaskRunning()) {
    getADC();
    evalInputs(e_perout_mode_notrainer);
  }
  rtHousekeeping();

  periodicTick();
  if (!rtModelSwitching) checkTrainerSettings();
#if defined(MULTIMODULE)
  checkFailsafeMulti();
#endif

  if (inactivityCheckInputs()) {
    inactivityTimerReset(ActivitySource::MainControls);
  }
}

#if !defined(HAPTIC)
void per5ms() {}  // for the timer interrupt, else in haptic.cpp
#endif

// The RT has no screen to show the message on
void runFatalErrorScreen(const char *) { NVIC_SystemReset(); }
