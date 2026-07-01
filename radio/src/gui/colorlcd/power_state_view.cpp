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
#include "libui/fullscreen_dialog.h"
#include "libui/mainwindow.h"
#include "startup_shutdown.h"

// COLORLCD view for the power/shutdown state machine. Polled once per perMain()
// iteration (see drawPowerOffView()). While the machine reports a pending
// power-off it renders either the shutdown animation (PWR_PROMPT_NONE) or a
// confirmation dialog, and reports the user's answer back to the machine.
//
// The confirmation dialog is built directly (rather than via uiConfirm) because,
// like the model-load warning view, it is stateful: the prompt can change while
// the dialog is up (USB -> model -> trainer) and we must distinguish a confirm
// (OK) from a cancel (any other dismissal). Mirrors warning_checks_view.cpp.

// The dialog currently displayed and the prompt it was built for.
static Window* s_shown = nullptr;
static PowerOffPrompt s_shownPrompt = PWR_PROMPT_NONE;
// Set by the dialog's confirm handler so onClosed can tell confirm from cancel.
static bool s_confirmed = false;
// Set while we tear a dialog down ourselves (prompt changed / shutdown ended),
// so the close handler doesn't mistake it for a user cancel.
static bool s_tearingDown = false;

static const char* promptMessage(PowerOffPrompt prompt)
{
  switch (prompt) {
    case PWR_PROMPT_USB:     return STR_USB_STILL_CONNECTED;
    case PWR_PROMPT_MODEL:   return STR_MODEL_STILL_POWERED;
    case PWR_PROMPT_TRAINER: return STR_TRAINER_STILL_CONNECTED;
    default:                 return nullptr;  // generic "Model shutdown?"
  }
}

// Invoked from Window::closeWindow() when the dialog closes. We react here rather
// than polling afterwards because perMain's MainWindow::run() empties the trash
// (freeing the window) before the next tick.
static void onShownClosed()
{
  s_shown = nullptr;
  if (s_tearingDown) return;
  if (s_confirmed)
    acknowledgePowerOff();
  else
    cancelPowerOff();
}

static void tearDownDialog()
{
  if (!s_shown) return;
  s_tearingDown = true;
  s_shown->closeWindow();  // fires onShownClosed -> s_shown = nullptr
  s_tearingDown = false;
}

bool drawPowerOffView()
{
  if (!powerOffPending()) {
    tearDownDialog();
    cancelShutdownAnimation();
    s_shownPrompt = PWR_PROMPT_NONE;
    return false;
  }

  PowerOffPrompt want = activePowerPrompt();

  // (Re)build the confirmation dialog when the active prompt changes.
  if (want != s_shownPrompt) {
    tearDownDialog();
    s_shownPrompt = want;
    s_confirmed = false;
    if (want != PWR_PROMPT_NONE) {
      cancelShutdownAnimation();
      auto dlg = new FullScreenDialog(WARNING_TYPE_CONFIRM, STR_MODEL_SHUTDOWN,
                                      promptMessage(want), "",
                                      []() { s_confirmed = true; });
      dlg->onClosing(onShownClosed);
      s_shown = dlg;
    }
  }

  if (want == PWR_PROMPT_NONE) {
    // PWR_ST_PRESSING: drawShutdownAnimation() pumps MainWindow::run() itself.
    drawShutdownAnimation(powerOffPressDuration(), pwrShutdownDelay(),
                          powerShutdownMessage());
  } else {
    MainWindow::instance()->run();
  }

  return true;
}
