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

// AX12 analog inputs on ADC1 (DMA1 CH1). The table order is the EdgeTX
// analog index order (ADC_MAIN_LH..RH, the pots, VBAT; at32_adc converts in
// table order).

#include "at32_cmsis.h"

#include "board.h"
#include "at32_adc.h"
#include "hal/adc_driver.h"
#include "myeeprom.h"
#include "hal_adc_inputs.inc"

static const at32_adc_input_t _adc_inputs[] = {
  {ADC_GPIO_PIN_STICK_LH, ADC_CHANNEL_STICK_LH, 1},
  {ADC_GPIO_PIN_STICK_LV, ADC_CHANNEL_STICK_LV, 0},
  {ADC_GPIO_PIN_STICK_RV, ADC_CHANNEL_STICK_RV, 1},
  {ADC_GPIO_PIN_STICK_RH, ADC_CHANNEL_STICK_RH, 0},
  {ADC_GPIO_PIN_POT1, ADC_CHANNEL_POT1, 1},
  {ADC_GPIO_PIN_POT2, ADC_CHANNEL_POT2, 1},
  {ADC_GPIO_PIN_BATT, ADC_CHANNEL_BATT, 0},
};

static const at32_adc_t _adc = {
  .ADCx = ADC1,
  .DMA_Channel = ADC_DMA_CHANNEL,
  .DMA_IRQn = ADC_DMA_IRQn,
  .inputs = _adc_inputs,
  .n_inputs = sizeof(_adc_inputs) / sizeof(_adc_inputs[0]),
  .sample_time = ADC_SAMPLE_TIME,
};

static_assert(sizeof(_adc_inputs) / sizeof(_adc_inputs[0]) == ADC_INPUTS_NUM,
              "board.h ADC_INPUTS_NUM");

extern "C" void ADC_DMA_IRQHandler(void) { at32_hal_adc_dma_isr(&_adc); }

static bool adc_init() { return at32_hal_adc_init(&_adc); }
static void adc_deinit() { at32_hal_adc_deinit(&_adc); }
static bool adc_start_read() { return at32_hal_adc_start_read(&_adc); }
static void adc_wait_completion() { at32_hal_adc_wait_completion(&_adc); }

const etx_hal_adc_driver_t _adc_driver = {
  .inputs = _hal_inputs,
  .default_pots_cfg = _pot_default_config,
  .init = adc_init,
  .deinit = adc_deinit,
  .start_conversion = adc_start_read,
  .wait_completion = adc_wait_completion,
};
