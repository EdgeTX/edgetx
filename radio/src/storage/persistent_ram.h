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

#include "model_arena.h"

// Emergency mode: after a watchdog reset (a crash in the UI, Lua, ...) the
// radio flies on with the model and radio settings it had, without reading
// the SD card.
//
// On radios with a static arena (SDRAM radios) the live data itself
// (g_model, g_eeGeneral, the arenas) is placed in RAM that the startup code
// does not initialise (__PERSIST, the PERSIST linker region, which no
// bootloader writes). Internal SRAM keeps its contents across a reset as long
// as the power stays on, and a watchdog reset is the only case where the data
// is used: nothing is copied.
//
// The data is only taken when it is known to be complete:
//  - valid from the end of a model load to the start of the next load,
//  - not while a change that moves arena data is in progress (MixerPause),
//  - written by this same firmware (layout fingerprint),
//  - arena layouts, object numbers and names consistent.
// Otherwise the radio loads from the SD card, as on a normal start.
//
// On other radios the data is always loaded from the SD card.

#if !ARENA_HEAP_GROWABLE && !defined(SIMU)
  #define PERSISTENT_RAM
#endif

// First thing at start-up, before anything reads g_model or g_eeGeneral:
// keeps the data after a watchdog reset if it can be used, otherwise clears
// it (as .bss would be) and sets up empty arenas.
void persistentRamInit();

// True when persistentRamInit() kept the data: no loading needed
bool persistentRamRestored();

// Around loading or replacing the model or radio settings
void persistentRamInvalidate();
void persistentRamValidate();

// Around changes that move arena data (MixerPause): data found in RAM while
// one is in progress is not used.
void persistentRamBeginChange();
void persistentRamEndChange();

// Periodically: write cached data back to RAM (data cache)
void persistentRamSync();

// Data complete, written by this firmware, and no change in progress
// (kept up to date on all radios; used at start-up with PERSISTENT_RAM)
bool persistentRamHeaderValid();

// Live model and radio data safe for the mixer: counts within limits,
// object numbers sorted and in range (arena layouts checked before)
bool persistentRamDataConsistent();
