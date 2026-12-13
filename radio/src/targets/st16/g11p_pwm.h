/* G11P application TIM3 ownership: stock positive 100 kHz PWM. */
#pragma once

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
#include "stm32_pulse_driver.h"
#include "stm32_gpio.h"
#include "stm32_timer.h"

namespace g11p_pwm {

inline uint32_t compare(uint32_t percent)
{
  return (percent > 100 ? 100 : percent) * 10;
}

inline void init(const stm32_pulse_timer_t* channel)
{
  // One object shared across both driver translation units. Constant-initialized
  // before board startup: no scheduler, allocation or runtime static guard.
  // These init calls are serialized by board/display startup, never by an ISR.
  static uint32_t initializedChannels = 0;

  if (!initializedChannels) {
    // TIM3 input is 200 MHz: PSC=1, ARR=999 -> 100 kHz.
    // pulse_init rewrites the whole timer's timebase and generates UG, so it
    // must not run again when the other channel (or charge display) starts.
    // A bootloader may leave TIM3 running. Stop it and clear BOTH owned
    // compares before changing scale; pulse_init's UG latches their preloads.
    // Do not reset the peripheral or disturb any other channel configuration.
    stm32_timer_enable_clock(channel->TIMx);
    LL_TIM_DisableCounter(channel->TIMx);
    LL_TIM_OC_SetCompareCH1(channel->TIMx, 0);
    LL_TIM_OC_SetCompareCH2(channel->TIMx, 0);
    stm32_pulse_init(channel, 100000000);
    LL_TIM_SetAutoReload(channel->TIMx, 999);
    // Commit the final period even if boot left ARR preload enabled.
    LL_TIM_GenerateEvent_UPDATE(channel->TIMx);
  }
  else {
    // Also restores PC6 after backlightLowInit without changing either duty.
    gpio_init_af(channel->GPIO, channel->GPIO_Alternate, GPIO_PIN_SPEED_MEDIUM);
  }

  if (!(initializedChannels & channel->TIM_Channel)) {
    // Stock starts both outputs off; initialize only this channel, not its peer.
    stm32_pulse_config_output(channel, true, LL_TIM_OCMODE_PWM1, 0);
    initializedChannels |= channel->TIM_Channel;
    LL_TIM_EnableCounter(channel->TIMx);
  }
}

} // namespace g11p_pwm
#endif
