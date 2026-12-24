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
// it advances this state machine and returns. While the button is held the
// views draw the shutdown animation; once the shutdown delay is reached it
// either powers off (nothing connected) or, if something is still connected
// (USB / model / trainer), asks for confirmation with a critical prompt (see
// prompts.h) and keeps returning e_power_press while the pilot answers.
// Releasing the button or cancelling the prompt keeps the radio on.
//
// pwrCheck() posts prompts, so it is called from the UI task only (the mixer
// task calls the SIMU stub).
//
// On SIMU and on boards with a hard power switch (no PWR_BUTTON_PRESS), shutdown
// is immediate, so the query functions are stubbed to "never pending".

// True while the button is held and the shutdown animation counts down.
bool powerOffAnimating();

// Optional label drawn over the shutdown animation (e.g. "model still powered"),
// or nullptr.
const char* powerShutdownMessage();

// Draw the shutdown animation for the current GUI while powerOffAnimating().
// Returns true when it did, and the rest of perMain() must be skipped this
// tick; false otherwise. Implemented per GUI (gui/colorlcd +
// gui/common/stdlcd); a no-op returning false when there is no GUI.
bool drawPowerOffView();

// Shutdown-animation timing, used by the views. Real values on PWR_BUTTON_PRESS
// boards; 0 elsewhere (SIMU / hard power switch), so drawShutdownAnimation() —
// which no-ops on a zero total — is never actually drawn there. Declared
// unconditionally so the shared views link on every build.
uint32_t powerOffPressDuration();
uint32_t pwrShutdownDelay();
