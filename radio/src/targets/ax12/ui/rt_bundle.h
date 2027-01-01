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

// The RT firmware in the app, only in a build with RT_IMAGE. The build has
// checked it (CMakeLists.txt).

#include <stdint.h>

extern "C" const uint8_t rtBundleImage[];
extern "C" const uint8_t rtBundleImageEnd[];
// Page 0 while an update is not complete, see radio/util/rt_image_header.py
extern "C" const uint8_t rtBundleParkingPage[2048];

// Whether this page 0 has the header of an RT firmware
bool rtBundleIsOurs(const uint8_t* page0);
