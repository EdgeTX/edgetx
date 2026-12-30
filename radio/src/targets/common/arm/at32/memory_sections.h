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

// No CCM and no data cache on the AT32F403A: DMA buffers can be anywhere
// in SRAM.
#define __INIT_HOOK    __attribute__((section(".init_hook"), used))
#define __CCMRAM
#define __DMA          __attribute__((aligned(4)))
#define __DMA_NO_CACHE __DMA
#define __FLASH        __attribute__((section(".flash")))
#define __IRAM
#define __SDRAM
