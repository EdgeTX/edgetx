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

#include "hal/gpio.h"
#include "stm32_gpio.h"
#include "stm32_timer.h"
#include "stm32_pulse_driver.h"
 
#include "edgetx_types.h"
#include "board.h"

#include "globals.h"
#include "lcd_driver.h"
#include "g11p_pwm.h"

static const stm32_pulse_timer_t _bl_timer = {
  .GPIO = (gpio_t)BACKLIGHT_GPIO,
  .GPIO_Alternate = BACKLIGHT_GPIO_AF,
  .TIMx = BACKLIGHT_TIMER,
  .TIM_Freq = BACKLIGHT_TIMER_FREQ,
  .TIM_Channel = LL_TIM_CHANNEL_CH1,
  .TIM_IRQn = (IRQn_Type)-1,
  .DMAx = nullptr,
  .DMA_Stream = 0,
  .DMA_Channel = 0,
  .DMA_IRQn = (IRQn_Type)-1,
  .DMA_TC_CallbackPtr = nullptr,
};

void backlightLowInit()
{
  gpio_init(BACKLIGHT_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_clear(BACKLIGHT_GPIO);
}

void backlightInit()
{
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  g11p_pwm::init(&_bl_timer);
#else
  stm32_pulse_init(&_bl_timer, 10000);
  stm32_pulse_config_output(&_bl_timer, true, LL_TIM_OCMODE_PWM1, 100);
  LL_TIM_SetAutoReload(_bl_timer.TIMx, 100);
  LL_TIM_EnableCounter(_bl_timer.TIMx);
#endif
}

#if !defined(RADIO_G11P) || defined(BOOT) || defined(SIMU)
uint8_t lastDutyCycle = 0;
#endif

void backlightEnable(uint8_t dutyCycle)
{
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  stm32_pulse_set_cmp_val(&_bl_timer, g11p_pwm::compare(dutyCycle));

  // ST7796S init already sends Display ON even though PWM starts at zero.
  // Remember an actual OFF command, not the duty or the dimmed UI flag.
  static bool panelOff = false;
  if (!dutyCycle) {
    if (!panelOff && lcdOffFunction) {
      lcdOffFunction();
      panelOff = true;
    }
  } else if (panelOff || !lcdOnFunction) {
    if (lcdOnFunction) lcdOnFunction();
    else lcdInit();
    panelOff = false;
  }
#else
  stm32_pulse_set_cmp_val(&_bl_timer, dutyCycle);

  if(!dutyCycle) {
    //experimental to turn off LCD when no backlight
    if(lcdOffFunction) lcdOffFunction();
  }
  else if(!lastDutyCycle) {
    if(lcdOnFunction) lcdOnFunction();
    else lcdInit();
  }

  lastDutyCycle = dutyCycle;
#endif
}

void lcdOff() {
  backlightEnable(0);
}

void lcdOn(){
#if !defined(RADIO_G11P) || defined(BOOT) || defined(SIMU)
  if(lcdOnFunction) lcdOnFunction();
  else lcdInit();
#endif
  backlightEnable(BACKLIGHT_LEVEL_MAX);
}

bool boardBacklightOn;

bool isBacklightEnabled()
{
  return boardBacklightOn;
}
