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
// after pwrChargingMode() on radios that the USB cable powers on, so that a
// single press starts the radio. Whether the press was long enough for the power on delay is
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

// The radio is powered on by holding a button, and the press is checked
// against the power on delay. False for a power switch, power managed by
// the hardware, or the simulator.
bool pwrOnByButton();

// Time in ms since the board latched the power (last pwrOn()). While the
// button is still pressed, that is how long the press that started the
// radio has lasted.
uint32_t pwrOnDuration();

// Charging mode, on radios that the USB cable powers on (POWER_ON_BY_USB in
// board.h): while the radio is off with the cable plugged in, it waits in
// its boot, showing the charge on the board's own display, until the power
// button is pressed or the cable is unplugged. A press goes on with the
// boot, and pwrOnCheck() applies the power on delay to it like to any other
// press. Unplugging powers the radio off.
#if defined(POWER_ON_BY_USB) && !defined(SIMU)
// Called in boardInit() right before the power is latched: enters the
// charging mode when the radio was powered on by the cable, or switched off
// with the cable plugged in (pwrOffToChargingMode())
void pwrChargingMode();

// Called first in boardOff(): with the cable plugged in, restarts in the
// charging mode instead of powering off (does not return then)
void pwrOffToChargingMode();

// Board hooks for the charging mode (default: nothing). Start is called
// once on entering it, update every 10 ms while it lasts.
void boardChargingStart();
void boardChargingUpdate();
#else
inline void pwrChargingMode() {}
inline void pwrOffToChargingMode() {}
#endif
