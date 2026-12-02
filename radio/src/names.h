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
#include <stddef.h>

// Names of model objects, kept out of the objects themselves.
//
// Only the user interface (and Lua) reads names: the mixer never does. They
// live in one section of an arena (NAMES_ARENA, model_arena.h), as entries
//
//   kind, index, characters, '\0'
//
// sorted by (kind, index). An object without a name costs nothing, and a
// named one costs its length + 3 bytes. Objects carry no name field and no
// index into this store: when objects that can be inserted or deleted move
// (mix lines, input lines), their owner calls namesInsert() / namesRemove()
// so that the names follow.
//
// The length limit of the store (NAME_MAX_LEN) does not depend on the radio.
// What a screen shows or lets the user type is up to that screen.

enum NameKind : uint8_t {
  NAME_INPUT = 0,  // input (expos with the same chn), not a line
  NAME_EXPO,       // input line (ARENA_EXPOS index)
  NAME_MIX,        // mix line (ARENA_MIXES index)
  NAME_OUTPUT,     // output channel (limitData index)
  NAME_FLIGHT_MODE,
  NAME_CURVE,
  NAME_GVAR,
  NAME_TIMER,
  NAME_SCRIPT,       // Lua mix script (scriptsData index)
  NAME_FUNC_SWITCH,  // customisable switch (customSwitches index)
  NAME_CHANNEL,      // mixer channel (MXn, a source), not an output (CHn)
  NAME_KIND_COUNT
};

#define NAME_MAX_LEN 32

// The name of an object, "" if it has none.
// The pointer is valid until the next change of any name (or of the model
// arena layout): copy it to keep it.
const char* nameGet(NameKind kind, uint8_t index);

bool nameIsSet(NameKind kind, uint8_t index);

// Set (or replace) a name. Trailing spaces are dropped, at most maxLen
// characters are kept (and never more than NAME_MAX_LEN), and an empty name
// removes the entry. 'name' may point into the store (e.g. another nameGet()).
// Returns false if the model arena is full (the old name is then kept).
bool nameSet(NameKind kind, uint8_t index, const char* name,
             size_t maxLen = NAME_MAX_LEN);

// Same, from a string that is not null-terminated (YAML values)
bool nameSetN(NameKind kind, uint8_t index, const char* name, size_t len);

void nameClear(NameKind kind, uint8_t index);

// An object was inserted at 'index': names at 'index' and above move up.
void namesInsert(NameKind kind, uint8_t index);

// The object at 'index' was deleted with its name: names above move down.
void namesRemove(NameKind kind, uint8_t index);

// Two objects swapped places (e.g. moving a line up or down)
void namesSwap(NameKind kind, uint8_t a, uint8_t b);

// Remove all names of one kind
void namesClearKind(NameKind kind);

// Remove all names (empty model)
void namesReset();

// Entries in the store, valid and sorted (after a watchdog reset)
bool namesConsistent();
