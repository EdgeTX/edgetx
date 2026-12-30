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

#include "rt_bundle.h"

#include <string.h>

#include "rt_image_header.h"

__asm__(
    ".pushsection .rodata\n"
    ".balign 4\n"
    ".global rtBundleImage\n"
    "rtBundleImage:\n"
    ".incbin \"" RT_BUNDLE_IMAGE "\"\n"
    ".global rtBundleImageEnd\n"
    "rtBundleImageEnd:\n"
    ".global rtBundleParkingPage\n"
    "rtBundleParkingPage:\n"
    ".incbin \"" RT_BUNDLE_PARKING "\"\n"
    ".popsection\n");

static constexpr size_t HEADER = 0x200;  // of the image, see rt_image_header.py

bool rtBundleIsOurs(const uint8_t* page0)
{
  return !memcmp(page0 + HEADER, rtBundleImage + HEADER,
                 sizeof(RtImageHeader::magic));
}
