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

// Mixer scheduler on MIXER_SCHEDULER_TIMER (TMR10 on the AX12), same API,
// behaviour and IRQ priority as the STM32 driver.

#include "mixer_scheduler.h"

#include "at32_timer.h"
#include "FreeRTOSConfig.h"
#include "hal.h"

// Start scheduler with default period
void mixerSchedulerStart()
{
  at32_timer_enable_clock(MIXER_SCHEDULER_TIMER);

  MIXER_SCHEDULER_TIMER->ctrl1_bit.tmren = FALSE;
  MIXER_SCHEDULER_TIMER->div = MIXER_SCHEDULER_TIMER_FREQ / 1000000 - 1;  // 1 us
  MIXER_SCHEDULER_TIMER->cctrl = 0;
  MIXER_SCHEDULER_TIMER->cm1 = 0;
  MIXER_SCHEDULER_TIMER->pr = getMixerSchedulerPeriod() - 1;
  MIXER_SCHEDULER_TIMER->cval = 0;
  // ovfien may still be set from a previous run: mask it, so the software
  // update below (loads DIV) cannot latch the IRQ
  MIXER_SCHEDULER_TIMER->iden = 0;
  MIXER_SCHEDULER_TIMER->swevt = TMR_OVERFLOW_SWTRIG;
  MIXER_SCHEDULER_TIMER->ists = ~TMR_OVF_FLAG;  // clear interrupt flag
  NVIC_ClearPendingIRQ(MIXER_SCHEDULER_TIMER_IRQn);

  NVIC_SetPriority(MIXER_SCHEDULER_TIMER_IRQn,
                   configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY);
  NVIC_EnableIRQ(MIXER_SCHEDULER_TIMER_IRQn);

  MIXER_SCHEDULER_TIMER->iden_bit.ovfien = TRUE;
  MIXER_SCHEDULER_TIMER->ctrl1_bit.tmren = TRUE;
}

void mixerSchedulerStop()
{
  MIXER_SCHEDULER_TIMER->ctrl1_bit.tmren = FALSE;
  NVIC_DisableIRQ(MIXER_SCHEDULER_TIMER_IRQn);
}

void mixerSchedulerEnableTrigger()
{
  MIXER_SCHEDULER_TIMER->iden_bit.ovfien = TRUE;
}

void mixerSchedulerDisableTrigger()
{
  MIXER_SCHEDULER_TIMER->iden_bit.ovfien = FALSE;
}

bool mixerSchedulerRearmTrigger()
{
  // As the STM32 driver: a period that ended while the mixer ran is skipped
  bool skipped = MIXER_SCHEDULER_TIMER->ists & TMR_OVF_FLAG;
  MIXER_SCHEDULER_TIMER->ists = ~TMR_OVF_FLAG;  // clear interrupt flag
  MIXER_SCHEDULER_TIMER->iden_bit.ovfien = TRUE;
  return skipped;
}

void mixerSchedulerSoftTrigger()
{
  // Generate an update event to reload the prescaler immediately; the
  // timer interrupt then fires after this ISR returns and does the FreeRTOS
  // calls (see the STM32 driver).
  MIXER_SCHEDULER_TIMER->swevt = TMR_OVERFLOW_SWTRIG;
}

extern "C" void MIXER_SCHEDULER_TIMER_IRQHandler(void)
{
  MIXER_SCHEDULER_TIMER->ists = ~TMR_OVF_FLAG;  // clear flag
  mixerSchedulerDisableTrigger();

  // set next period
  MIXER_SCHEDULER_TIMER->pr = getMixerSchedulerPeriod() - 1;

  // trigger mixer start
  mixerSchedulerISRTrigger();
}
