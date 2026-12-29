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

#include "stm32_pulse_driver.h"
#include "stm32_gpio_driver.h"
#include "stm32_gpio.h"
#include "trainer_driver.h"

#include "hal/gpio.h"
#include "hal/module_port.h"
#include "dataconstants.h"

#include "hal.h"
#include "myeeprom.h"

#if defined(PCBPA01) && !defined(SIMU)
#include "os/time.h"
#include "trainer.h"
#endif

__WEAK void board_trainer_init()
{
#if defined(TRAINER_DETECT_GPIO)
  gpio_init(TRAINER_DETECT_GPIO, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
#endif

  trainer_init();
}

#if defined(TRAINER_IN_GPIO)

bool trainer_dsc_available() { return true; }

static_assert(__IS_TRAINER_TIMER_OUT_CHANNEL_SUPPORTED(TRAINER_OUT_TIMER_Channel),
              "Unsupported trainer timer output channel");

static_assert(__IS_TRAINER_TIMER_IN_CHANNEL_SUPPORTED(TRAINER_IN_TIMER_Channel),
              "Unsupported trainer timer input channel");

static const stm32_pulse_timer_t trainerOutputTimer = {
  .GPIO = TRAINER_OUT_GPIO,
  .GPIO_Alternate = TRAINER_GPIO_AF,
  .TIMx = TRAINER_TIMER,
  .TIM_Freq = TRAINER_TIMER_FREQ,
  .TIM_Channel = TRAINER_OUT_TIMER_Channel,
  .TIM_IRQn = TRAINER_TIMER_IRQn,
  .DMAx = nullptr,
  .DMA_Stream = 0,
  .DMA_Channel = 0,
  .DMA_IRQn = (IRQn_Type)0,
  .DMA_TC_CallbackPtr = nullptr,
};

static const stm32_pulse_timer_t trainerInputTimer = {
  .GPIO = TRAINER_IN_GPIO,
  .GPIO_Alternate = TRAINER_GPIO_AF,
  .TIMx = TRAINER_TIMER,
  .TIM_Freq = TRAINER_TIMER_FREQ,
  .TIM_Channel = TRAINER_IN_TIMER_Channel,
  .TIM_IRQn = TRAINER_TIMER_IRQn,
  .DMAx = nullptr,
  .DMA_Stream = 0,
  .DMA_Channel = 0,
  .DMA_IRQn = (IRQn_Type)0,
  .DMA_TC_CallbackPtr = nullptr,
};

#if defined(TRAINER_JACK_CROSSOVER)
// Trainer in is on the jack tip and out on the ring, for the crossover lead
// the radio ships with. A mono lead grounds the ring, so optionally send on
// the tip (the input pin) as well.
static_assert(__IS_TRAINER_TIMER_OUT_CHANNEL_SUPPORTED(TRAINER_IN_TIMER_Channel),
              "Unsupported trainer timer input channel for tip-only output");
#endif

void trainer_init_dsc_out()
{
#if defined(TRAINER_JACK_CROSSOVER)
  if (g_eeGeneral.trainerTipOnly) {
    trainer_init_output(&trainerInputTimer);
    return;
  }
#endif
  trainer_init_output(&trainerOutputTimer);
}

#if defined(PCBPA01) && !defined(SIMU)
static_assert(__IS_TRAINER_TIMER_IN_CHANNEL_SUPPORTED(TRAINER_OUT_TIMER_Channel),
              "Unsupported trainer timer channel for alternate input");
static constexpr uint32_t DSC_POLL_INTERVAL_MS = 100;
static uint32_t dscLastPoll;
static bool dscOnOutputPin;

void trainer_poll_dsc_input()
{
  const uint32_t now = time_get_ms();
  if (isTrainerValid()) {
    dscLastPoll = now;
    return;
  }
  if (now - dscLastPoll < DSC_POLL_INTERVAL_MS) return;

  trainer_stop();
  dscOnOutputPin = !dscOnOutputPin;
  trainer_init_capture(dscOnOutputPin ? &trainerOutputTimer : &trainerInputTimer);
  dscLastPoll = now;
}
#endif

void trainer_init_dsc_in()
{
#if defined(PCBPA01) && !defined(SIMU)
  dscOnOutputPin = false;
  dscLastPoll = time_get_ms();
#endif
  trainer_init_capture(&trainerInputTimer);
}

void trainer_stop_dsc() { trainer_stop(); }

#else
bool trainer_dsc_available() { return false; }
void trainer_init_dsc_out() {}
void trainer_init_dsc_in() {}
void trainer_stop_dsc() {}
#endif

__WEAK bool is_trainer_dsc_connected()
{
#if defined(TRAINER_DETECT_GPIO)
  bool set = gpio_read(TRAINER_DETECT_GPIO);
#if defined(TRAINER_DETECT_INVERTED)
  return !set;
#else
  return set;
#endif
#else // TRAINER_DETECT_GPIO
  return true;
#endif
}

void trainer_init_module_cppm()
{
#if defined(HARDWARE_EXTERNAL_MODULE)
  auto port =  modulePortFind(EXTERNAL_MODULE, ETX_MOD_TYPE_TIMER,
                              ETX_MOD_PORT_TIMER, ETX_Pol_Normal,
                              ETX_MOD_DIR_RX);
  if (!port) return;

  auto tim = (const stm32_pulse_timer_t*)port->hw_def;
  if (!tim) return;

  modulePortSetPower(EXTERNAL_MODULE,true);
  trainer_init_capture(tim);
#endif
}

void trainer_stop_module_cppm()
{
#if defined(HARDWARE_EXTERNAL_MODULE)
  trainer_stop();
  modulePortSetPower(EXTERNAL_MODULE,false);
#endif
}

#if defined(TRAINER_TIMER_IRQHandler)
extern "C" void TRAINER_TIMER_IRQHandler() { trainer_timer_isr(); }
#endif

#if defined(TRAINER_MODULE_CPPM_TIMER_IRQHandler) && \
  TRAINER_TIMER_IRQHandler != TRAINER_MODULE_CPPM_TIMER_IRQHandler
extern "C" void TRAINER_MODULE_CPPM_TIMER_IRQHandler() { trainer_timer_isr(); }
#endif
