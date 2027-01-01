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

#include <stddef.h>
#include <stdint.h>

#include "dataconstants.h"

// Names of model objects. When objects that can be inserted or deleted move
// (mix lines, input lines), their owner calls namesInsert() / namesRemove()
// so that the names follow.

enum NameKind : uint8_t {
  NAME_INPUT = 0,  // input (expos with the same chn), not a line
  NAME_EXPO,       // input line (expoData index)
  NAME_MIX,        // mix line (mixData index)
  NAME_OUTPUT,     // output channel (limitData index)
  NAME_FLIGHT_MODE,
  NAME_CURVE,
  NAME_GVAR,
  NAME_TIMER,
  NAME_SCRIPT,       // Lua mix script (scriptsData index)
  NAME_FUNC_SWITCH,  // customisable switch (customSwitches index)
  NAME_KIND_COUNT
};

// The longest name of all kinds
#define NAME_MAX_LEN LEN_FLIGHT_MODE_NAME

// The name of an object, "" if it has none.
// Only for the menus task. The pointer is valid until the next call: copy the
// name to keep it.
const char* nameGet(NameKind kind, uint8_t index);

// Copies the name with a terminating 0, returns the end of the copy. For all
// tasks, 'dest' has space for the longest name of this kind.
char* nameCopy(char* dest, NameKind kind, uint8_t index);

bool nameIsSet(NameKind kind, uint8_t index);

// Set (or replace) a name. Trailing spaces are dropped, at most maxLen
// characters are kept (and never more than the kind has).
// Returns false if there is no place for the name.
bool nameSet(NameKind kind, uint8_t index, const char* name,
             size_t maxLen = NAME_MAX_LEN);

void nameClear(NameKind kind, uint8_t index);

// An object was inserted at 'index': names at 'index' and above move up.
void namesInsert(NameKind kind, uint8_t index);

// The object at 'index' was deleted with its name: names above move down.
void namesRemove(NameKind kind, uint8_t index);

// Two objects swapped places (e.g. moving a line up or down)
void namesSwap(NameKind kind, uint8_t a, uint8_t b);

// Remove all names of one kind
void namesClearKind(NameKind kind);
