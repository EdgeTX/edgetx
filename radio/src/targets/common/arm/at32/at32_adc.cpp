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

// ADC1 + DMA driver, same behaviour as the STM32 ADC driver (oversampling by
// repeat, completion by the DMA interrupt, 500 us timeout).

#include "at32_cmsis.h"

#include "at32_adc.h"
#include "at32_dma.h"

#include "hal/adc_driver.h"
#include "targets/common/arm/stm32/delays_driver.h"
#include "targets/common/arm/stm32/timers_driver.h"
#include "FreeRTOSConfig.h"
#include "hal.h"

#include <string.h>

#define OVERSAMPLING 4
#define SAMPLING_TIMEOUT_US 500
#define CALIBRATION_TIMEOUT_US 1000
#define MAX_ADC_INPUTS 16  // ordinary sequence length

// ADCCLK <= 28 MHz (datasheet): APB2 / 6. SystemInit leaves APB2 / 2.
static_assert(PERI2_FREQUENCY / 6 <= 28000000, "ADCCLK above 28 MHz");

// the oversampling sum is uint16_t
static_assert(OVERSAMPLING * ADC_MAX_VALUE <= UINT16_MAX, "oversampling sum");

#define ADC_CTRL2_ADCAL     (1UL << 2)
#define ADC_CTRL2_ADCALINIT (1UL << 3)

// DMA_STS / DMA_CLR: 4 bits per channel (GL, FDT, HDT, DTERR)
#define DMA_FLAGS_ALL  0xFUL
#define DMA_FLAG_DTERR 0x8UL

static uint16_t _dma_buffer[MAX_ADC_INPUTS];
static uint16_t _oversampling[MAX_ADC_INPUTS];
static uint8_t _run;
static volatile uint8_t _completed;
static volatile bool _timeout_error;

static inline dma_type* _dma(const dma_channel_type* ch)
{
  // channels sit at +0x08, 0x14 apart, in the DMA1/DMA2 register block
  return (dma_type*)((uintptr_t)ch & ~0xFFUL);
}

static inline uint32_t _dma_flags_shift(const dma_channel_type* ch)
{
  return ((((uintptr_t)ch & 0xFFUL) - 0x08) / 0x14) * 4;
}

static bool _wait_bit_clear(volatile uint32_t* reg, uint32_t bit)
{
  uint32_t start = ticksNow();
  while (*reg & bit) {
    if (ticksNow() - start > CALIBRATION_TIMEOUT_US * (CPU_FREQ / 1000000))
      return false;
  }
  return true;
}

// power-up and calibration (init, and the next read after a timeout).
// A calibration timeout powers down again, so the next read retries it.
static bool _power_up(adc_type* ADCx)
{
  ADCx->ctrl2_bit.adcen = TRUE;
  delay_us(10);  // power-up before the calibration

  ADCx->ctrl2_bit.adcalinit = TRUE;
  if (_wait_bit_clear(&ADCx->ctrl2, ADC_CTRL2_ADCALINIT)) {
    ADCx->ctrl2_bit.adcal = TRUE;
    if (_wait_bit_clear(&ADCx->ctrl2, ADC_CTRL2_ADCAL)) return true;
  }
  ADCx->ctrl2_bit.adcen = FALSE;
  return false;
}

bool at32_hal_adc_init(const at32_adc_t* adc)
{
  // ADC1 only (the AX12 has no other)
  if (adc->ADCx != ADC1 || !adc->n_inputs || adc->n_inputs > MAX_ADC_INPUTS)
    return false;

  CRM->apb2en_bit.adc1en = TRUE;
  CRM->apb2rst_bit.adc1rst = TRUE;
  CRM->apb2rst_bit.adc1rst = FALSE;
  CRM->cfg_bit.adcdiv_h = CRM_ADC_DIV_6 >> 2;
  CRM->cfg_bit.adcdiv_l = CRM_ADC_DIV_6 & 0x3;

  if ((uintptr_t)adc->DMA_Channel >= DMA2_BASE) {
    CRM->ahben_bit.dma2en = TRUE;
  } else {
    CRM->ahben_bit.dma1en = TRUE;
  }
  (void)CRM->ahben;  // read back: clocks active before the first access

  auto ADCx = adc->ADCx;
  uint32_t osq[3] = {0, 0, 0};  // OSQ3 (1st-6th), OSQ2 (7th-12th), OSQ1
  uint32_t spt1 = 0, spt2 = 0;
  for (uint8_t i = 0; i < adc->n_inputs; i++) {
    const auto& in = adc->inputs[i];
    gpio_init_analog(in.pin);
    osq[i / 6] |= (uint32_t)in.channel << (5 * (i % 6));
    if (in.channel < 10) {
      spt2 |= (uint32_t)adc->sample_time << (3 * in.channel);
    } else {
      spt1 |= (uint32_t)adc->sample_time << (3 * (in.channel - 10));
    }
  }

  ADCx->ctrl1_bit.sqen = TRUE;  // scan the ordinary sequence
  ADCx->ctrl2_bit.octesel_l = ADC12_ORDINARY_TRIG_SOFTWARE & 0x7;
  ADCx->ctrl2_bit.octesel_h = ADC12_ORDINARY_TRIG_SOFTWARE >> 3;
  ADCx->ctrl2_bit.octen = TRUE;  // needed for the software trigger too
  ADCx->ctrl2_bit.ocdmaen = TRUE;
  ADCx->spt1 = spt1;
  ADCx->spt2 = spt2;
  ADCx->osq3 = osq[0];
  ADCx->osq2 = osq[1];
  ADCx->osq1 = osq[2] | ((uint32_t)(adc->n_inputs - 1) << 20);  // OCLEN

  if (!_power_up(ADCx)) {
    at32_hal_adc_deinit(adc);
    return false;
  }

  NVIC_SetPriority(adc->DMA_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY);
  NVIC_EnableIRQ(adc->DMA_IRQn);
  return true;
}

void at32_hal_adc_deinit(const at32_adc_t* adc)
{
  NVIC_DisableIRQ(adc->DMA_IRQn);
  adc->DMA_Channel->ctrl = 0;
  adc->ADCx->ctrl2_bit.adcen = FALSE;
  CRM->apb2en_bit.adc1en = FALSE;
}

static void _start_sequence(const at32_adc_t* adc)
{
  auto ch = adc->DMA_Channel;
  ch->ctrl = 0;
  _dma(ch)->clr = DMA_FLAGS_ALL << _dma_flags_shift(ch);
  ch->paddr = (uint32_t)&adc->ADCx->odt;
  ch->maddr = (uint32_t)_dma_buffer;
  ch->dtcnt = adc->n_inputs;
  ch->ctrl = DMA_CTRL_PWIDTH16 | DMA_CTRL_MWIDTH16 | DMA_CTRL_MINCM |
             DMA_CTRL_CHPL(DMA_PRIORITY_VERY_HIGH) | DMA_CTRL_FDTIEN |
             DMA_CTRL_DTERRIEN | DMA_CTRL_CHEN;
  adc->ADCx->ctrl2_bit.ocswtrg = TRUE;
}

bool at32_hal_adc_start_read(const at32_adc_t* adc)
{
  _timeout_error = false;
  _completed = 0;
  _run = 0;
  memset(_oversampling, 0, sizeof(_oversampling));
  // stopped by a timeout: start from a powered-up, idle ADC
  if (!adc->ADCx->ctrl2_bit.adcen && !_power_up(adc->ADCx)) return false;
  _start_sequence(adc);
  return true;
}

void at32_hal_adc_wait_completion(const at32_adc_t* adc)
{
  auto start = timersGetUsTick();
  while (!_completed) {
    if ((uint32_t)(timersGetUsTick() - start) >= SAMPLING_TIMEOUT_US) {
      _timeout_error = true;
      // stop the DMA and the scan (it may be mid-sequence after a DMA
      // error): a re-armed DMA must not start on another channel's value
      adc->DMA_Channel->ctrl = 0;
      adc->ADCx->ctrl2_bit.adcen = FALSE;
      return;
    }
  }
}

void at32_hal_adc_dma_isr(const at32_adc_t* adc)
{
  auto ch = adc->DMA_Channel;
  uint32_t shift = _dma_flags_shift(ch);
  uint32_t flags = (_dma(ch)->sts >> shift) & DMA_FLAGS_ALL;
  _dma(ch)->clr = DMA_FLAGS_ALL << shift;
  ch->ctrl = 0;

  // a transfer error or a late sequence after the timeout ends the read
  // (wait_completion reports the timeout)
  if ((flags & DMA_FLAG_DTERR) || _timeout_error) return;

  for (uint8_t i = 0; i < adc->n_inputs; i++) {
    uint16_t v = _dma_buffer[i];
    _oversampling[i] += adc->inputs[i].inverted ? ADC_INVERT_VALUE(v) : v;
  }

  if (++_run < OVERSAMPLING) {
    _start_sequence(adc);
    return;
  }

  auto values = getAnalogValues();
  for (uint8_t i = 0; i < adc->n_inputs; i++) {
    values[i] = _oversampling[i] / OVERSAMPLING;
  }
  _completed = 1;
}
