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

#include "at32_cmsis.h"

// Called from the 1 ms tick (timers_driver.cpp) at NVIC priority 0; every
// AT32 board provides it (AX12: key/LED matrix)
void boardTick1ms();

// Enable the bus clock of a timer (as stm32_timer_enable_clock())
static inline void at32_timer_enable_clock(tmr_type* tmr)
{
  if (tmr == TMR1) CRM->apb2en_bit.tmr1en = TRUE;
  else if (tmr == TMR8) CRM->apb2en_bit.tmr8en = TRUE;
  else if (tmr == TMR9) CRM->apb2en_bit.tmr9en = TRUE;
  else if (tmr == TMR10) CRM->apb2en_bit.tmr10en = TRUE;
  else if (tmr == TMR11) CRM->apb2en_bit.tmr11en = TRUE;
  else if (tmr == TMR2) CRM->apb1en_bit.tmr2en = TRUE;
  else if (tmr == TMR3) CRM->apb1en_bit.tmr3en = TRUE;
  else if (tmr == TMR4) CRM->apb1en_bit.tmr4en = TRUE;
  else if (tmr == TMR5) CRM->apb1en_bit.tmr5en = TRUE;
  else if (tmr == TMR6) CRM->apb1en_bit.tmr6en = TRUE;
  else if (tmr == TMR7) CRM->apb1en_bit.tmr7en = TRUE;
  else if (tmr == TMR12) CRM->apb1en_bit.tmr12en = TRUE;
  else if (tmr == TMR13) CRM->apb1en_bit.tmr13en = TRUE;
  else if (tmr == TMR14) CRM->apb1en_bit.tmr14en = TRUE;
}
