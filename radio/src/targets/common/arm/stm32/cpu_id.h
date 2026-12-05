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

#include <inttypes.h>
#include "definitions.h"

#include <stddef.h>

EXTERN_C(void getCPUUniqueID(char * s));

#define LEN_CPU_UID                    (3*8+2)

extern const uint32_t * const cpu_uid;

#if !defined(BOOT)
// MCU family and silicon revision, e.g. "STM32F42x/43x rev 1 (0x1007)"
void getCPUInfo(char* s, size_t len);

// STM32F42x/43x erratum ES0206 2.2.14: with PA12 in use (USB OTG_FS DP) and
// flash Bank 2 present, data read from flash may be corrupted.
// Fixed from silicon revision 3.
bool cpuHasPA12FlashErrata();

// True if the running firmware image extends into flash Bank 2 (F42x/43x only)
bool firmwareUsesFlashBank2();
#endif
