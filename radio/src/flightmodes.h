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

struct FlightModeData;
struct GVarData;

// Flight modes and GVars live in the model arena and are allocated on
// demand: FM0 always, other flight modes and GVars when they are set up.
// GVar values form a matrix of allocated flight modes × allocated GVars.
//
// Reading a flight mode, GVar or GVar value that is not allocated returns
// its defaults: everything zero, GVar values 0 in FM0 and "use FM0" in the
// other flight modes. Writing needs the *AllocAt() call first, from the
// GUI, Lua or model load, never from the mixer.

// How many flight modes and GVars a model can use, allocated or not
uint16_t getFlightModeCount();
uint16_t getGVarCount();

// How many are allocated
uint8_t flightModesAllocated();
uint8_t gvarsAllocated();

const FlightModeData* flightModeAddress(uint8_t idx);
// nullptr when idx is out of range or the model memory is full
FlightModeData* flightModeAllocAt(uint8_t idx);
// Writable pointer if allocated, nullptr otherwise (mixer side)
FlightModeData* flightModeIfAllocated(uint8_t idx);
// Default data and no GVar value of its own
bool isFlightModeEmpty(uint8_t idx);
// Back to defaults (FM1 and above), freeing what is no longer needed
void flightModeClear(uint8_t idx);

const GVarData* gvarDataAddress(uint8_t idx);
GVarData* gvarAllocAt(uint8_t idx);
// Default data and values
bool isGVarEmpty(uint8_t idx);
void gvarClear(uint8_t idx);

// GVar values: GVAR_VALUE(gv, fm) in gvars.h reads them
int16_t* gvarValueAllocAt(uint8_t gv, uint8_t fm);
// Write an allocated value (mixer side): false if not allocated
bool gvarValueStore(uint8_t gv, uint8_t fm, int16_t value);

// Allocate the GVars adjusted by special functions (model and radio):
// the mixer writes them and cannot allocate.
void gvarsAllocReferenced();

// Free trailing flight modes (FM0 kept) and GVars left at their defaults,
// except GVars adjusted by special functions.
void flightModesGVarsTrimTrailing();
