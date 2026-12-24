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

#include <stdint.h>

struct LogicalSwitchData;

// Logical switches are stored sorted by number, only the ones set up: their
// numbers can have gaps. Run-time state stays indexed by number.

// By number: a logical switch not set up reads as empty (a zeroed
// placeholder, not stored: use lswAllocAt() to change one)
LogicalSwitchData* lswAddress(uint8_t number);

// By number, created empty if needed; nullptr when model memory is full
LogicalSwitchData* lswAllocAt(uint8_t number);

// Remove a logical switch
void lswClear(uint8_t number);

// Store a copy of 'src' as logical switch 'number' (removed if empty);
// false when model memory is full
bool lswStore(uint8_t number, const LogicalSwitchData& src);

// Highest number set up + 1 (0 if none)
uint16_t getLswCount();

// Remove the logical switches left empty (func == LS_FUNC_NONE)
void lswRemoveEmpty();

// Stored logical switches in number order (entry->number is the number)
uint16_t lswEntryCount();
LogicalSwitchData* lswEntries();
