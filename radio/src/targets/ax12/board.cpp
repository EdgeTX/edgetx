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

#include "board.h"

void boardInit()
{
  // Port clocks on before the first gpio_set()/gpio_clear(): a write to a
  // clock-gated port is dropped. The read-back makes the clock active
  // before the first port access.
  CRM->apb2en_bit.gpioaen = TRUE;
  CRM->apb2en_bit.gpioben = TRUE;
  CRM->apb2en_bit.gpiocen = TRUE;
  (void)CRM->apb2en;

  // Internal module power off (PB9), external module power off (PB8, PC15).
  // Level first, then output: no glitch on the switch.
  gpio_clear(INTMODULE_PWR_GPIO);
  gpio_init(INTMODULE_PWR_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_clear(EXTMODULE_PWR_GPIO);
  gpio_init(EXTMODULE_PWR_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_clear(EXTMODULE_EN_GPIO);
  gpio_init(EXTMODULE_EN_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);

  // ESP32 BOOT released: open drain, high = not driven (ESP32 pull-up)
  gpio_set(INTMODULE_BOOTCMD_GPIO);
  gpio_init(INTMODULE_BOOTCMD_GPIO, GPIO_OD, GPIO_PIN_SPEED_LOW);

  // PB10/PB11 stay inputs (reset state) until the USART3 serial port is
  // initialised, so nothing drives the unpowered module.

  // Input of the HDMI switch
  gpio_set(HDMI_SELECT1_GPIO);
  gpio_init(HDMI_SELECT1_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_clear(HDMI_SELECT2_GPIO);
  gpio_init(HDMI_SELECT2_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);

  boardInitRt();
}

void boardTick1ms()
{
  keysTick1ms();
}
