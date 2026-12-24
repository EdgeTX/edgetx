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

struct CustomFunctionData;

// Special functions (model and radio) are stored sorted by number, only the
// ones set up: their numbers can have gaps. Run-time state stays indexed by
// number.

// By number: a function not set up reads as empty (a zeroed placeholder,
// not stored: use customFnAllocAt() to change one)
CustomFunctionData* customFnAddress(uint8_t number);

// By number, created empty if needed; nullptr when model memory is full
CustomFunctionData* customFnAllocAt(uint8_t number);

// Highest number set up + 1 (0 if none)
uint8_t getCustomFnCount();

// Remove the functions left empty (no switch)
void customFnRemoveEmpty();

// Free 'number' by moving it and the ones above up by one; false when the
// last number is in use
bool insertCustomFn(uint8_t number);

// Remove 'number' and move the ones above down by one
void deleteCustomFn(uint8_t number);

// Remove one function
void clearCustomFn(uint8_t number);

// Store a copy of 'src' as function 'number' (removed if empty); false when
// model memory is full
bool customFnStore(uint8_t number, const CustomFunctionData& src);

// Stored functions in number order (entry->number is the number)
uint8_t customFnEntryCount();
CustomFunctionData* customFnEntries();

// ---- Radio (global) functions: same, backed by g_radioArena ----

CustomFunctionData* globalFnAddress(uint8_t number);
CustomFunctionData* globalFnAllocAt(uint8_t number);
uint8_t getGlobalFnCount();
void globalFnRemoveEmpty();
bool insertGlobalFn(uint8_t number);
void deleteGlobalFn(uint8_t number);
void clearGlobalFn(uint8_t number);
bool globalFnStore(uint8_t number, const CustomFunctionData& src);
uint8_t globalFnEntryCount();
CustomFunctionData* globalFnEntries();
