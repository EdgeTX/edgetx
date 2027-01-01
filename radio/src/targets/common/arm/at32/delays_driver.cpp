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

#include "at32_cmsis.h"

// Interface shared with the STM32 targets
#include "targets/common/arm/stm32/delays_driver.h"

#include "hal.h"

#define SYSTEM_TICKS_1MS  ((CPU_FREQ + 500) / 1000)
#define SYSTEM_TICKS_1US  ((CPU_FREQ + 500000)  / 1000000)
#define SYSTEM_TICKS_01US ((CPU_FREQ + 5000000) / 10000000)

// The cycle counter belongs to the debug unit. A debugger that disconnects
// clears TRCENA, and a counter that stands still must not hang a wait loop.
static bool counterEnabled()
{
  return (CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk) &&
         (DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk);
}

void delaysInit()
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t ticksNow()
{
  if (!counterEnabled()) delaysInit();
  return DWT->CYCCNT;
}

static void waitTicks(uint32_t ticks)
{
  uint32_t start = ticksNow();
  while (true) {
    uint32_t now = DWT->CYCCNT;
    if (!counterEnabled())
      start = ticksNow();  // "now" is not reliable: wait the whole time again
    else if (now - start >= ticks)
      return;
  }
}

void delay_01us(uint32_t count) { waitTicks(SYSTEM_TICKS_01US * count); }

void delay_us(uint32_t count) { waitTicks(SYSTEM_TICKS_1US * count); }

void delay_ms(uint32_t count)
{
  while (count--) waitTicks(SYSTEM_TICKS_1MS);
}
