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

// Brings the RT firmware of the app (rt_bundle.h) into the RC MCU: offers it,
// asks, shows the progress and the result. Only in a build with RT_IMAGE. All
// in the main loop.

// In each iteration of it
void rtUpdatePoll();
// The user wants to install it, whatever runs there
void rtUpdateStart();
// The same for a copy of the original firmware, if there is one
bool rtUpdateHasOriginal();
void rtUpdateRestore();

// From the program around EdgeTX. False: no charger. percent: of the battery,
// -1: not known.
bool rtUpdateHasCharger(int& percent);
// The app with this package name can run: it is installed and neither stopped
// ("Force stop") nor disabled
bool rtUpdateIsAppActive(const char* package);
void rtUpdateOpenAppSettings(const char* package);  // of Android
// Whether this app starts with the radio
void rtUpdateStartWithRadio(bool on);
