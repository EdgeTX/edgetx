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

#include "targets/common/arm/stm32/cpu_id.h"
#include "strhelpers.h"

// 96-bit unique ID (AT32F403A reference manual: UID at 0x1FFFF7E8)
const uint32_t* const cpu_uid = (const uint32_t*)0x1FFFF7E8;

void getCPUUniqueID(char* s)
{
  char* tmp = strAppendUnsigned(s, cpu_uid[0], 8, 16);
  *tmp = ' ';
  tmp = strAppendUnsigned(tmp + 1, cpu_uid[1], 8, 16);
  *tmp = ' ';
  strAppendUnsigned(tmp + 1, cpu_uid[2], 8, 16);
}
