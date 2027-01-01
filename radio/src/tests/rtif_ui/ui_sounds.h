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

// The sounds in the audio queue. The audio task does not run, so nothing else
// takes them from there.

#include <stdint.h>

#include <string>
#include <vector>

// The sounds since the last call: paths of files, "tone", "tone now" for a tone
// with priority, "vario"
std::vector<std::string> uiSounds();
bool uiPlaysInBackground(uint8_t id);

// After each step of the program
void uiSoundsStep();

// Two lists with every detail, filled after each step while logging is on. The
// order of the two against each other is not known.
struct SoundLog {
  bool on;
  std::vector<std::string> events;  // of audioEvent()
  std::vector<std::string> others;
};
extern SoundLog soundLog;
