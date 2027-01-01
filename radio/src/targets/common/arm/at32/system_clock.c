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

// AT32F403A clock: SCLK 240 MHz from the 12 MHz HEXT (HEXT/2 x 40),
// AHB 240 MHz, APB1/APB2 120 MHz (timer clocks 240 MHz).
// Same sequence as Artery's system_clock_config(), register-level.

#include "at32_cmsis.h"

uint32_t SystemCoreClock = 8000000U;  // HICK after reset

#define SCLK_FREQ 240000000U

void SystemInit(void)
{
  // FPU: full access for CP10/CP11 before any float instruction
  SCB->CPACR |= (3UL << 20) | (3UL << 22);

  // HICK as SCLK, PLL and HEXT off, all dividers to reset values
  CRM->ctrl_bit.hicken = TRUE;
  while (!CRM->ctrl_bit.hickstbl) {}
  CRM->cfg_bit.sclksel = CRM_SCLK_HICK;
  while (CRM->cfg_bit.sclksts != CRM_SCLK_HICK) {}
  CRM->ctrl &= ~0x010D0000U;  // hexten, hextbyps, cfden, pllen
  CRM->cfg = 0;
  CRM->misc1 = 0;
  CRM->clkint = 0x009F0000U;  // interrupts off, pending flags cleared

  CRM->ctrl_bit.hexten = TRUE;
  while (!CRM->ctrl_bit.hextstbl) {}

  // PLL: HEXT / 2 x 40 = 240 MHz
  CRM->cfg_bit.pllrcs = TRUE;
  CRM->cfg_bit.pllhextdiv = TRUE;
  CRM->misc3_bit.hextdiv = CRM_HEXT_DIV_2;
  CRM->cfg_bit.pllmult_l = CRM_PLL_MULT_40 & 0x0F;
  CRM->cfg_bit.pllmult_h = (CRM_PLL_MULT_40 & 0x30) >> 4;
  CRM->cfg_bit.pllrange = CRM_PLL_OUTPUT_RANGE_GT72MHZ;
  CRM->ctrl_bit.pllen = TRUE;
  while (!CRM->ctrl_bit.pllstbl) {}

  CRM->cfg_bit.ahbdiv = CRM_AHB_DIV_1;
  CRM->cfg_bit.apb2div = CRM_APB2_DIV_2;
  CRM->cfg_bit.apb1div = CRM_APB1_DIV_2;

  // auto step mode while switching SCLK above 108 MHz
  CRM->misc3_bit.auto_step_en = CRM_AUTO_STEP_MODE_ENABLE;
  CRM->cfg_bit.sclksel = CRM_SCLK_PLL;
  while (CRM->cfg_bit.sclksts != CRM_SCLK_PLL) {}
  CRM->misc3_bit.auto_step_en = CRM_AUTO_STEP_MODE_DISABLE;

  SystemCoreClock = SCLK_FREQ;

  // SWD only (JTAG off): frees PA15, PB3 and PB4 for the key matrix
  CRM->apb2en_bit.iomuxen = TRUE;
  IOMUX->remap7_bit.swjtag_gmux = 2;
}
