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

// Header of the RT image of a split radio, at a fixed offset of the target after
// the vector table (RT_IMAGE_HEADER_OFFSET in the linker layout). The app links
// rtImageHeader (rt_image_header.cpp) with placeholder values; the tool
// radio/util/rt_image_header.py fills in size, buildId, boardId and crc32 in the
// .bin.

#include <stddef.h>
#include <stdint.h>

// stored little-endian: the bytes at +0 are 'M' 'I' 'T' 'R'
#define RT_IMAGE_MAGIC 0x5254494DUL
#define RT_IMAGE_HDR_VERSION 1

struct RtImageHeader {
  uint32_t magic;       // padded to the program unit of the flash
  uint32_t hdrVersion;
  uint32_t size;        // image length in bytes, a multiple of 4
  uint32_t crc32;       // CRC-32 (zlib) over [0, size), this field read as 0
  uint8_t buildId[8];   // 0: not known
  uint16_t boardId;     // RT_BOARD_ID (board.h): unique, 0 invalid
  uint16_t pad;
};

static_assert(sizeof(RtImageHeader) == 28, "RtImageHeader size");
static_assert(offsetof(RtImageHeader, magic) == 0, "RtImageHeader layout");
static_assert(offsetof(RtImageHeader, hdrVersion) == 4, "RtImageHeader layout");
static_assert(offsetof(RtImageHeader, size) == 8, "RtImageHeader layout");
static_assert(offsetof(RtImageHeader, crc32) == 12, "RtImageHeader layout");
static_assert(offsetof(RtImageHeader, buildId) == 16, "RtImageHeader layout");
static_assert(offsetof(RtImageHeader, boardId) == 24, "RtImageHeader layout");
static_assert(offsetof(RtImageHeader, pad) == 26, "RtImageHeader layout");

// in section .rt_image_header, placed by the app linker script
extern "C" const RtImageHeader rtImageHeader;
