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

// WDT (clocked by LICK), same behaviour as the STM32 IWDG driver.

#include "at32_cmsis.h"

#include "hal/watchdog_driver.h"

// LICK typical frequency: DS_AT32F403A V2.04, table 30 (min 30, max 60 kHz)
#define LICK_VALUE 40000U

// WDT_CMD_* and WDT_CLK_DIV_* from the SDK (at32f403a_407_wdt.h)
#define WDT_DIV        32
#define WDT_RLD_MAX    0xFFF
static_assert((4 << WDT_CLK_DIV_32) == WDT_DIV, "WDT_DIV");

void watchdogInit(unsigned int duration)
{
  uint32_t rld = duration * (LICK_VALUE / 1000) / WDT_DIV;  // 500 ms: 625
  if (rld > WDT_RLD_MAX) rld = WDT_RLD_MAX;

  WDT->cmd = WDT_CMD_UNLOCK;
  WDT->div = WDT_CLK_DIV_32;

  WDT->cmd = WDT_CMD_UNLOCK;
  WDT->rld = rld;

  WDT->cmd = WDT_CMD_RELOAD;
  WDT->cmd = WDT_CMD_ENABLE;
}

void watchdogReset()
{
  WDT->cmd = WDT_CMD_RELOAD;
}
