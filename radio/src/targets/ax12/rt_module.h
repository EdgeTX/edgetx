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

// Ports of the internal module and of the module bay, for the RT on the RC MCU
// and for its tests on a PC. Both have the same UART, so only one module runs. A
// Multi module in the bay has a second UART, on which the RT only sends.

#include <stdint.h>

// Of the module that runs, since the start of the RT if nothing else is said
struct RtModuleDiag {
  uint32_t frames;         // valid ones from the module
  uint32_t crcErrors;      // Multi has no CRC
  uint32_t modelIds;       // frames with the model ID to the module
  uint32_t gapUs;          // longest time between two channel frames, since the
                           // supply came on or since the last model ID
  uint32_t supplyMs;       // from the start until the supply came on, 0: never
  uint32_t firstFrameMs;   // until the first valid frame, 0: none
  uint32_t uplinkMax;      // highest uplink quality in the link statistics
  uint32_t dropped;        // frames that did not pass
};
extern volatile RtModuleDiag rtModuleDiag;

// A port opens only for a Crossfire module, in the bay also for a Multi module,
// whatever the radio settings say, and in the bay only while the internal module
// has no supply. The internal one stops the bay first. Without a port a module
// gets neither supply nor data.
bool rtModuleMayOpen(uint8_t module);

// The only frames that go to a Crossfire module are channels, ping, the ID of
// the model, and reads and writes of parameters, which only a Lua script in the
// UI sends.
// With a write a script can also bind a receiver. Everything else is counted.
// The sendBuffer() of the port has to ask before it sends.
bool rtModulePasses(const uint8_t* frame, uint32_t size);

// The same for a Multi module: only frames of pulses/multi.cpp, by their header
// and length
bool rtMultiPasses(const uint8_t* frame, uint32_t size);

// For the diagnosis only: the supply goes on or off, bytes from the module
void rtModuleSupply(bool on);
void rtModuleReceived(const uint8_t* data, uint32_t size);
