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

// The image of the settings that the UI sends to the RT: the bytes of
// ModelCoreData and RadioCoreData. Included by datastructs.h only.

namespace rtif
{

// Byte offset of the first field with a value that the RT must not use, or -1
int rtImageValidate(const ModelCoreData& image);
int rtImageValidate(const RadioCoreData& image);

// CRC-32 of the image. Values that the RT changes itself count as 0.
uint32_t rtImageCrc(const ModelCoreData& image);
uint32_t rtImageCrc(const RadioCoreData& image);

uint32_t crc32Add(uint32_t crc, const void* data, size_t size);

#if defined(RTIF_ROLE_RT)
// Except for the label and for a value that the RT changes itself
bool isSameSensor(TelemetrySensor a, TelemetrySensor b);
#else
// Copies the inputs of the flex switches from the switch driver. Call it before
// the image is compared or sent.
void rtImageSetFlexSwitches(RadioCoreData& image);

// The Lua outputs that a throttle channel depends on, found only from the
// settings. Bit n is output n % 6 of script n / 6.
uint64_t luaThrottleOutputs(const ModelData& data);
#endif

#if defined(RTIF_ROLE_UI)
constexpr size_t FIELD_NAME_SIZE = 32;
// Of the field at a byte offset, for example mixData[12]
void rtImageFieldName(char (&name)[FIELD_NAME_SIZE], bool isModel,
                      uint16_t offset);
#endif
}  // namespace rtif

#include "chksize.h"

// The sizes must be the same in both roles. They only change together with the
// data layout.
#define RTIMG_MODEL_SIZE 6161
#define RTIMG_RADIO_SIZE 918

static inline void check_rt_image()
{
  check_size<ModelCoreData, RTIMG_MODEL_SIZE>();
  check_size<RadioCoreData, RTIMG_RADIO_SIZE>();
#if !defined(RTIF_ROLE_RT)
  // One generated YAML file serves all boards, so the complete structs must not
  // depend on the board either
  check_size<ModelData, 7918>();
  check_size<RadioData, 1065>();
#endif
}
