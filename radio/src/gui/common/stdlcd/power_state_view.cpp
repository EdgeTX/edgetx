/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include "power_state.h"

#include "edgetx.h"
#include "menus_common.h"

#include <cstring>

// B&W view for the power/shutdown state machine. Polled once per perMain()
// iteration (see drawPowerOffView()): while a power-off is pending it draws the
// shutdown animation (PWR_PROMPT_NONE) or drives the confirmation popup, and
// reports the user's answer back to the machine. guiMain is skipped for this tick
// because perMain returns as soon as drawPowerOffView() returns true, so this is
// the sole renderer while the popup is up (mirrors the antenna prompt in
// warning_checks_view.cpp).

static PowerOffPrompt s_shownPrompt = PWR_PROMPT_NONE;

static const char* promptMessage(PowerOffPrompt prompt)
{
  switch (prompt) {
    case PWR_PROMPT_USB:     return STR_USB_STILL_CONNECTED;
    case PWR_PROMPT_MODEL:   return STR_MODEL_STILL_POWERED;
    case PWR_PROMPT_TRAINER: return STR_TRAINER_STILL_CONNECTED;
    default:                 return STR_MODEL_STILL_POWERED;  // generic
  }
}

bool drawPowerOffView()
{
  if (!powerOffPending()) {
    s_shownPrompt = PWR_PROMPT_NONE;
    return false;
  }

  PowerOffPrompt want = activePowerPrompt();

  if (want == PWR_PROMPT_NONE) {
    // PWR_ST_PRESSING: the animation does its own lcdClear/lcdRefresh.
    drawShutdownAnimation(powerOffPressDuration(), pwrShutdownDelay(),
                          powerShutdownMessage());
    s_shownPrompt = PWR_PROMPT_NONE;
    return true;
  }

  // PWR_ST_CONFIRM: arm the confirmation popup on the entering edge (and whenever
  // the active prompt changes), then render/dispatch it each tick.
  bool entering = (want != s_shownPrompt);
  s_shownPrompt = want;
  if (entering) {
    POPUP_CONFIRMATION(STR_MODEL_SHUTDOWN, nullptr);
    const char* msg = promptMessage(want);
    SET_WARNING_INFO(msg, strlen(msg), 0);
    LED_ERROR_BEGIN();
  }

  event_t evt = getEvent();
  lcdRefreshWait();
  lcdClear();
  DISPLAY_WARNING(evt);
  WDG_RESET();
  lcdRefresh();

  if (warningResult) {
    // Confirmed: advance to the next prompt (or power off on the next tick).
    acknowledgePowerOff();
  } else if (!warningText) {
    // Popup dismissed (RTN): abort the shutdown.
    cancelPowerOff();
    LED_ERROR_END();
  }

  return true;
}
