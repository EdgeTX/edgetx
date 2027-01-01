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

#include <stdint.h>
#include "at32_gpio.h"

// ADC ops of hal/adc_driver.h for the AT32F403A: one ADC, ordinary scan
// sequence by software trigger, DMA (fixed channel, 16-bit, one transfer
// per sequence), oversampling by repeating the sequence (as STM32).
// Values go to getAnalogValues()[i] in table order, inverted where flagged.

struct at32_adc_input_t {
  gpio_t  pin;
  uint8_t channel;
  uint8_t inverted;
};

struct at32_adc_t {
  adc_type*                ADCx;
  dma_channel_type*        DMA_Channel;
  IRQn_Type                DMA_IRQn;
  const at32_adc_input_t*  inputs;  // in conversion order
  uint8_t                  n_inputs;
  uint8_t                  sample_time;  // ADC_SAMPLETIME_xx, all channels
};

bool at32_hal_adc_init(const at32_adc_t* adc);
void at32_hal_adc_deinit(const at32_adc_t* adc);
bool at32_hal_adc_start_read(const at32_adc_t* adc);
void at32_hal_adc_wait_completion(const at32_adc_t* adc);

// to be called from the DMA channel interrupt handler
void at32_hal_adc_dma_isr(const at32_adc_t* adc);
