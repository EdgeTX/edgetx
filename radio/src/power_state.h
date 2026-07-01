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

#pragma once

#include <cstdint>

// GUI-agnostic power-button / shutdown state machine (PWR_BUTTON_PRESS boards).
//
// pwrCheck() keeps its synchronous contract (e_power_on / e_power_press /
// e_power_off) for the task loops that poll it, but it never blocks or renders:
// it advances this state machine and returns. Once the button has been held past
// the shutdown delay, it either powers off (nothing connected) or, if something
// is still connected (USB / model / trainer), parks in a "confirm pending" state
// and keeps returning e_power_press so the UI keeps running.
//
// This module owns the truth (when to animate, when to confirm, when to power
// off). The GUI is only a *view*: perMain() polls powerOffPending() and, while it
// holds, calls drawPowerOffView() to render the shutdown animation or the
// confirmation dialog and feeds the user's answer back via acknowledgePowerOff()/
// cancelPowerOff(). Same core-owns-truth / GUI-is-view split as warning_checks.
//
// On SIMU and on boards with a hard power switch (no PWR_BUTTON_PRESS), shutdown
// is immediate, so the query functions are stubbed to "never pending".

// The confirmation prompt the view should display while a power-off is pending.
enum PowerOffPrompt : uint8_t {
  PWR_PROMPT_NONE = 0,   // no confirmation; show only the shutdown animation
  PWR_PROMPT_USB,        // USB still connected
  PWR_PROMPT_MODEL,      // model still powered (telemetry streaming)
  PWR_PROMPT_TRAINER,    // trainer still connected
  PWR_PROMPT_SHUTDOWN,   // SHUTDOWN_CONFIRMATION builds: always confirm
};

// True while a shutdown is in progress (button held past first detection): the
// animation is counting down or a confirmation dialog is up. perMain renders the
// power view and skips the rest of the tick while this holds.
bool powerOffPending();

// The confirmation prompt the view should display while a power-off is pending,
// or PWR_PROMPT_NONE when only the shutdown animation should be shown.
PowerOffPrompt activePowerPrompt();

// Optional label drawn over the shutdown animation (e.g. "model still powered"),
// or nullptr.
const char* powerShutdownMessage();

// View feedback for the active confirmation prompt: the user confirmed (OK) the
// shutdown, or cancelled it (the dialog was dismissed any other way).
void acknowledgePowerOff();
void cancelPowerOff();

// Render the in-progress shutdown UI (animation or confirmation dialog) for the
// current GUI. Returns true when a power-off is pending and the rest of perMain()
// must be skipped this tick; false otherwise (the common case). Implemented per
// GUI (gui/colorlcd + gui/common/stdlcd); a no-op returning false when there is
// no GUI.
bool drawPowerOffView();

// Shutdown-animation timing, used by the views. Real values on PWR_BUTTON_PRESS
// boards; 0 elsewhere (SIMU / hard power switch), so drawShutdownAnimation() —
// which no-ops on a zero total — is never actually drawn there. Declared
// unconditionally so the shared views link on every build.
uint32_t powerOffPressDuration();
uint32_t pwrShutdownDelay();
