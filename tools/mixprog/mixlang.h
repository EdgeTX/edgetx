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

#include "mixasm.h"

// Compiler for the language of mixer programs, see
// docs/development/mixer-programs.md. It looks like Lua, and what it accepts
// means the same as in Lua. It is not part of the firmware.

struct MixLangParam {
  bool hasValue, hasRange;
  float value, min, max;
};

// The image and the names are those of the assembler
struct MixLangResult : MixAsmResult {
  std::string assembly;              // the program as text for the assembler
  std::vector<bool> isSwitch;        // for each input
  std::vector<MixLangParam> ranges;  // for each parameter
};

MixLangResult mixLang(const std::string& text);

// Compiler or assembler, depending on the text
MixLangResult mixTranslate(const std::string& text);
