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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#pragma once

#include <string>
#include <vector>

#include "mixer_program/mixer_program.h"

// Assembler for mixer programs, see docs/development/mixer-programs.md. It is
// not part of the firmware.

struct MixAsmResult {
  std::string error;  // empty: success
  int line = 0;       // from 1, or 0 if the error belongs to no line
  std::string name;
  std::vector<std::string> inputs, params, outputs, curves;
  std::vector<uint8_t> image;
};

MixAsmResult mixAsm(const std::string& text);

const char* mixProgErrorText(MixProgError error);
