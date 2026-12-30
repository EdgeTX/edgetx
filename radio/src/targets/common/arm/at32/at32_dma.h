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

#include "at32_cmsis.h"  // DMA_PRIORITY_* (dma_priority_level_type)

// DMA channel control bits (DMA_CxCTRL), shared by the AT32 drivers
#define DMA_CTRL_CHEN     (1UL << 0)
#define DMA_CTRL_FDTIEN   (1UL << 1)
#define DMA_CTRL_DTERRIEN (1UL << 3)
#define DMA_CTRL_DTD      (1UL << 4)   // memory -> peripheral
#define DMA_CTRL_LM       (1UL << 5)   // circular
#define DMA_CTRL_MINCM    (1UL << 7)   // memory increment
#define DMA_CTRL_PWIDTH16 (1UL << 8)
#define DMA_CTRL_MWIDTH16 (1UL << 10)
#define DMA_CTRL_CHPL(x)  ((uint32_t)(x) << 12)
