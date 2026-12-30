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

// Copies of the original firmware on the virtual SD card: original-<crc32>.bin,
// or unverified-<crc32>.bin if it was not recognised while it ran.

#include <stdint.h>

#include <string>
#include <vector>

struct RtOriginal {
  std::string path;
  std::vector<uint8_t> data;
};

// All complete copies that can be installed, those of an original firmware
// first
std::vector<RtOriginal> rtOriginals();
// The path of the first one. Empty: none.
std::string rtOriginalFind();
// area: RtIap::AREA bytes, all of the program area. Returns the path of the
// copy: of an older one if the program begins with it, else of a new one. For a
// recognised program an unverified copy does not count, the new one replaces
// it. Empty: it could not be stored.
std::string rtOriginalStore(const uint8_t* area, bool isRecognised);
bool rtOriginalIsUnverified(const std::string& path);
