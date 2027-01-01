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

// ---- Start of the pulses, only for housekeeping. The UI has done the startup
// checks when it sends the command.

#define SUPPLY_OFF_TIME 200 /*ms*/

static_assert(__builtin_popcount(RTIF_CONFIRM_KEYS) >= 2,
              "a combination needs two keys");

static bool isCalibrated() { return g_eeGeneral.chkSum == evalChkSum(); }

bool rtSupplyDischarged()
{
  return time_get_ms() - rtSupplyOffMs >= SUPPLY_OFF_TIME;
}

static bool startWaits;  // for the conditions of rtEvalStart()
static bool startNeedsLua;
static uint8_t startSession;

static bool isStartPossible()
{
  return !rtState && isCalibrated() && !menuCalibrationState;
}

Status rtStartRf(const CmdStartRf& cmd, uint8_t session)
{
  if (!isStartPossible() || cmd.modelId != rtifActiveModelId)
    return STATUS_PRECONDITION;
  startWaits = !mixerTaskRunning();
  startNeedsLua = cmd.lua;
  startSession = session;
  return STATUS_OK;
}

void rtDropStart() { startWaits = false; }

void rtEvalStart()
{
  if (!startWaits) return;
  if (!isStartPossible() || startSession != rtifSession || rtifRebooting) {
    rtDropStart();
    return;
  }
  if (!rtSupplyDischarged() || (startNeedsLua && !rtifLuaHasRun())) return;
  startWaits = false;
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
