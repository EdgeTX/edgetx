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

// 1 ms tick on MS_TIMER (TMR9 on the AX12), same behaviour as the STM32
// timers driver.

#include "at32_cmsis.h"

// Interface shared with the STM32 targets
#include "targets/common/arm/stm32/timers_driver.h"

#include "at32_timer.h"
#include "hal.h"
#include "hal/watchdog_driver.h"

static volatile uint32_t _ms_ticks;
static volatile tmr10ms_t _10ms_ticks;

static void _init_1ms_timer()
{
  at32_timer_enable_clock(MS_TIMER);
  if (MS_TIMER->ctrl1_bit.tmren) return;

  _ms_ticks = 0;
  MS_TIMER->pr = 999;  // 1 ms in us
  MS_TIMER->div = MS_TIMER_FREQ / 1000000 - 1;  // 1 us
  MS_TIMER->cctrl = 0;
  MS_TIMER->cm1 = 0;
  MS_TIMER->swevt = TMR_OVERFLOW_SWTRIG;  // load DIV now, flag cleared below
  MS_TIMER->ctrl1_bit.ovfs = TRUE;   // overflow event only on counter overflow
  MS_TIMER->ists = 0;
  MS_TIMER->iden = TMR_OVF_INT;
  MS_TIMER->ctrl1_bit.tmren = TRUE;

  NVIC_SetPriority(MS_TIMER_IRQn, 0);
  NVIC_EnableIRQ(MS_TIMER_IRQn);
}

void timersInit()
{
  _init_1ms_timer();
}

uint32_t timersGetMsTick()
{
  return _ms_ticks;
}

tmr10ms_t timersGet10msTick()
{
  return _10ms_ticks;
}

uint32_t timersGetUsTick()
{
  uint32_t ms;
  uint32_t us;

  do {
    ms = _ms_ticks;
    us = MS_TIMER->cval;
    asm volatile("nop");
    asm volatile("nop");
  } while (ms != _ms_ticks);

  return ms * 1000 + us;
}

// FreeRTOS run-time stats clock
extern "C" uint32_t timersGetRunTimeCounter() { return timersGetUsTick(); }

static volatile uint32_t watchdogTimeout = 0;

void watchdogSuspend(uint32_t timeout)
{
  watchdogTimeout = timeout;
}

static inline void _interrupt_1ms()
{
  static uint8_t pre_scale = 0;

  ++pre_scale;
  ++_ms_ticks;

  __DSB();
  __ISB();

  boardTick1ms();

  // 5ms loop
  if (pre_scale == 5 || pre_scale == 10) {
    per5ms();
  }

  // 10ms loop
  if (pre_scale == 10) {
    pre_scale = 0;
    ++_10ms_ticks;

    if (watchdogTimeout) {
      watchdogTimeout -= 1;
      WDG_RESET();  // Retrigger hardware watchdog
    }
  }
}

extern "C" void MS_TIMER_IRQHandler()
{
  MS_TIMER->ists = ~TMR_OVF_FLAG;  // rc_w0: only the overflow flag is cleared
  _interrupt_1ms();
}
