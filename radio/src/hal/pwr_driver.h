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

#pragma once

#include <stdint.h>

// Power latch and power button(s)
//
// At boot, each board latches the power (pwrOn()) as soon as it can, right
// after its USB charging gate if it has one, so that a single press starts
// the radio. Whether the press was long enough for the power on delay is
// decided later, once the radio settings have been read (pwrOnCheck()).

void pwrInit();
void pwrOn();
void pwrOff();
// Called from assembly startup code on some targets
extern "C" void pwrResetHandler();
void boardOff();

bool pwrPressed();
bool pwrOffPressed();
#if defined(PWR_EXTRA_SWITCH_GPIO)
// Both power buttons pressed
bool pwrForcePressed();
#else
inline bool pwrForcePressed() { return false; }
#endif

// Run time power button handling (edgetx.cpp)
uint32_t pwrCheck();
uint32_t pwrPressedDuration();

// Power button press tracking from the first milliseconds of the boot, so
// that the press is known even when the button was released before the
// radio settings could be read. Radios without a power button to hold
// (power switch, power managed by the hardware, simulator) report a press
// long enough for any delay.

// Called from the 1 ms timer interrupt
void pwrHoldSample();

// A press has been seen since the boot
bool pwrHoldSeen();

// The button is still pressed
bool pwrHoldActive();

// Duration in ms of the current press, or of the last one once released.
// A press already going on at the first sample counts from the boot.
uint32_t pwrHoldDuration();
