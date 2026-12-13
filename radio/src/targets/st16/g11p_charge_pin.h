#pragma once

// Target-private PH7 owner for USB standby.
// LOW/HIGH describe GPIO commands, not measured battery current.
#if !defined(RADIO_G11P) || defined(BOOT) || defined(SIMU) || defined(HARDWARE_TOUCH)
#error "Charge output is only for the G11P no-touch application"
#endif
#include "stm32_gpio.h"
#include "stm32_gpio_driver.h"

namespace g11p_charge_pin {
inline gpio_t pin() { return GPIO_PIN(GPIOH, 7); }
inline void configure()
{
  stm32_gpio_enable_clock(GPIOH);
  gpio_clear(pin()); // preload LOW before enabling output (avoid an old latch)
  gpio_init(pin(), GPIO_OUT, GPIO_PIN_SPEED_LOW);
  // JP 2.3.1 board init: push-pull, low speed, pull-up, then explicit LOW.
  MODIFY_REG(GPIOH->PUPDR, 3u << 14, 1u << 14);
  gpio_clear(pin());
}
struct Pin {
  static void write(bool high)
  {
    if (high) gpio_set(pin());
    else gpio_clear(pin());
  }
};
} // namespace g11p_charge_pin
