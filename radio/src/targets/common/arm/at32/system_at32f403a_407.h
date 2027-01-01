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

// Replaces the system header of the Artery library, which renames
// SystemCoreClock to system_core_clock. at32_cmsis.h includes this file first;
// the include guard below then keeps out the library's file, which the device
// header would otherwise take from its own directory.
// SystemCoreClock and SystemInit() are defined in system_clock.c.

#pragma once

#define __SYSTEM_AT32F403A_407_H

#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

extern uint32_t SystemCoreClock;
void SystemInit(void);

#if defined(__cplusplus)
}
#endif
