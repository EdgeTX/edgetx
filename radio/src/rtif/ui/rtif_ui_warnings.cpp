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

// The start of RF. The RT waits for the UI, which first does the checks of an
// unsplit radio for throttle, switches and pots.

#include "edgetx.h"
#include "os/time.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_parts.h"

using namespace rtif;

constexpr uint32_t UNKNOWN_REASON_MS = 1000;
constexpr uint32_t START_REPEAT_MS = 500;

// For the model of the UI, never both
static bool checksDue;
static bool rfWanted;

// As the last ST_FAST of this session tells
static enum : uint8_t { UNKNOWN, OFF, ON } pulses;
static uint32_t pulsesOffMs;

// The RT calculates the inputs with its images, so the checks need messages
// that have arrived after the last push
static bool wasReady;
static bool hasFast, hasInputs;

static bool intact;       // since the begin of the checks: link, session, model
static bool startSent;    // without an answer yet
static uint32_t startMs;  // of the last one
static bool rtReboots;    // by command, until the end of the session

static bool isCalibrated() { return g_eeGeneral.chkSum == evalChkSum(); }

void rtifUiDemandChecks()
{
  checksDue = true;
  rfWanted = intact = false;
  pulses = UNKNOWN;
}

void rtifUiEndRfSession()
{
  if (pulses == OFF || rtReboots) rtifUiDemandChecks();
  pulses = UNKNOWN;
  intact = rtReboots = false;
}

void rtifUiRtReboots() { rtReboots = true; }

void rtifUiCalibrationStored()
{
  if (pulses == OFF) rtifUiDemandChecks();
}

void rtifUiMirrorRf(bool on)
{
  hasFast = true;
  if (!on && pulses != OFF) pulsesOffMs = time_get_ms();
  pulses = on ? ON : OFF;
  if (!on || !rtifUiMirrorOpen()) return;
  rfWanted = true;
  checksDue = false;
}

void rtifUiHasInputs() { hasInputs = true; }

bool rtifUiRfIsOn() { return pulses == ON && !rtifUiLinkLost(); }

const char* rtifUiRfBanner()
{
  // Without a model, there is a banner for that
  if (pulses != OFF || rtifUiNoModel() || rtifUiIsLoading()) return nullptr;
  if (rtifUiMirrorOpen()) {
    if (!isCalibrated()) return STR_RF_OFF_NOT_CALIBRATED;
    if (rtifUiWaitsForLua()) return STR_RF_OFF_SCRIPT;
  }
  return time_get_ms() - pulsesOffMs >= UNKNOWN_REASON_MS ? STR_RF_OFF
                                                          : nullptr;
}

static void sendStart()
{
  if (!rfWanted || pulses != OFF || startSent ||
      time_get_ms() - startMs < START_REPEAT_MS)
    return;
  startSent = uiLink.request(
      CmdStartRf{CMD_START_RF, 0, rtifUiModelId(), rtifUiUsesLua()});
  startMs = time_get_ms();
}

void rtifUiStartAnswered() { startSent = false; }

static bool programEnds() { return pwrCheck() == e_power_off; }

static void doChecks()
{
  static bool open;  // the dialogs poll again
  // A script can take long, so the checks come after its first run
  if (open || !checksDue || pulses != OFF || !hasFast || !hasInputs ||
      !isCalibrated() || rtifUiWaitsForLua() || programEnds())
    return;
  open = intact = true;
  checkThrottleStick();
  if (intact && !programEnds()) checkSwitches();
  open = false;
  // The end of the program closes a dialog, too
  if (!intact || programEnds()) return;
  checksDue = false;
  rfWanted = true;
}

// Not during a calibration: its page needs the sticks, and the inputs are wrong
static bool isReady()
{
  return !rtifUiLinkLost() && rtifUiSynced() && !rtifUiCalibrates();
}

void rtifUiEvalStart()
{
  // After a block of the main loop, the queue has only the states of its begin.
  // So it counts as a loss of the link.
  static uint32_t evalMs;
  const bool late = time_get_ms() - evalMs >= RT_ALIVE_MS;
  evalMs = time_get_ms();
  if (rtifUiLinkLost() || late) intact = false;
  const bool ready = isReady();
  if (!ready || !wasReady || late) hasFast = hasInputs = false;
  wasReady = ready;
  if (ready) doChecks();
  if (isReady()) sendStart();  // the dialogs have polled the link
}
