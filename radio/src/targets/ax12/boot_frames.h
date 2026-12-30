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

// Finds the requests of an app that installs a firmware, in the bytes from the
// Android link (USART1), which also has the frames of the UI. Only frames with a
// valid CRC count:
//   A6 LEN CMD 04 DST payload CRC         (short form, LEN <= 255)
//   A7 LENlo LENhi CMD 04 DST payload CRC (long form, LEN <= 0x100)
//   LEN is the size of the frame, DST 02, 00 or FF, CRC = CRC-8/MAXIM over the
//   bytes after the sync byte.
//   BOOT_WRITE: CMD C5, the first block of a firmware. payload = 01, offset
//   u32 = 0, data len u16, type, crc8(data), 3 zeros, data
//   BOOT_INFO: CMD 0D, any payload. Asks for the info record
//   BOOT_SETTINGS, BOOT_MIXES: CMD 10, payload = 02, 06 or 04, total u16,
//   offset u16, length u16. Asks for a part of the settings
// Every A6/A7 byte starts a candidate, also inside a failed one, so a crafted
// stream can make one byte re-check several nested candidates, each with a
// table CRC over up to 256 bytes: call it from task context, not an ISR.
// Static buffer, one caller context (not reentrant).

enum BootRequest : uint8_t {
  BOOT_NONE,
  BOOT_WRITE,
  BOOT_INFO,
  BOOT_SETTINGS,
  BOOT_MIXES,
};

// Returns the request on the last byte of its frame. offset: only set for
// BOOT_SETTINGS and BOOT_MIXES.
BootRequest bootFrameByte(uint8_t byte, uint16_t& offset);

// The data pages of the original firmware, which our code never writes
constexpr uint32_t ORIGINAL_DATA = 0x0803D800;
constexpr uint32_t ORIGINAL_DATA_SIZE = 0x1800;

// Largest answer
constexpr uint32_t BOOT_MAX_ANSWER = 6 + 8 + 200;

// The answer to all but BOOT_WRITE, from the data pages at original. The build
// date is 0, so that our app does not take the RT for the bootloader. The info
// record has numbers of the unit: never log it. Returns the length of the frame,
// 0: no answer.
uint32_t bootFrameAnswer(BootRequest request, uint16_t offset,
                         const uint8_t* original, uint8_t* frame);
