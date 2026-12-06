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
#include "hal/abnormal_reboot.h"
#include "hal/gpio.h"
#include "hal/pwr_driver.h"
#include "hal/usb_driver.h"
#include "stm32_gpio.h"
#include "stm32_gpio_driver.h"
#include "timers_driver.h"

void pwrInit()
{

#if defined(SD_PRESENT_GPIO)
  gpio_init(SD_PRESENT_GPIO, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
#endif

#if defined(SD2_PRESENT_GPIO)
  gpio_init(SD2_PRESENT_GPIO, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
#endif

#if defined(INTMODULE_BOOTCMD_GPIO)
  gpio_init(INTMODULE_BOOTCMD_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_write(INTMODULE_BOOTCMD_GPIO, INTMODULE_BOOTCMD_DEFAULT);
#endif

  // Internal module power
#if defined(HARDWARE_INTERNAL_MODULE) && defined(INTMODULE_PWR_GPIO)
  gpio_init(INTMODULE_PWR_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  INTERNAL_MODULE_OFF();
#endif

  // Internal module select
#if defined(HARDWARE_INTERNAL_MODULE) && defined(INTMODULE_ANTSEL_GPIO)
  gpio_init(INTMODULE_ANTSEL_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_clear(INTMODULE_ANTSEL_GPIO);
#endif

  // External module power
#if defined(HARDWARE_EXTERNAL_MODULE) && defined(EXTMODULE_PWR_GPIO)
  gpio_init(EXTMODULE_PWR_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  EXTERNAL_MODULE_PWR_OFF();
#endif

  // PWR switch
#if defined(PWR_SWITCH_GPIO)
  gpio_init(PWR_SWITCH_GPIO, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
#endif

#if defined(PWR_EXTRA_SWITCH_GPIO)
  // PWR Extra switch
  gpio_init(PWR_EXTRA_SWITCH_GPIO, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
#endif

#if defined(PCBREV_HARDCODED)
  hardwareOptions.pcbrev = PCBREV_HARDCODED;
#elif defined(PCBREV_GPIO)
  #if defined(PCBREV_GPIO_PULL_DOWN)
    gpio_init(PCBREV_GPIO, GPIO_IN_PD, GPIO_PIN_SPEED_LOW);
  #else
    gpio_init(PCBREV_GPIO, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
  #endif
  hardwareOptions.pcbrev = PCBREV_VALUE();
#elif defined(PCBREV_GPIO_1) && defined(PCBREV_GPIO_2)
  gpio_init(PCBREV_GPIO_1, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
  gpio_init(PCBREV_GPIO_2, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
  #if defined(PCBREV_TOUCH_GPIO)
    gpio_init(PCBREV_TOUCH_GPIO, PCBREV_TOUCH_PULL_TYPE, GPIO_PIN_SPEED_LOW);
  #endif
  hardwareOptions.pcbrev = PCBREV_VALUE();
#endif

  // Aux serial port power
#if defined(AUX_SERIAL_PWR_GPIO)
  gpio_init(AUX_SERIAL_PWR_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
#endif
#if defined(AUX2_SERIAL_PWR_GPIO)
  gpio_init(AUX2_SERIAL_PWR_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
#endif
}

void pwrOn()
{
#if defined(PWR_ON_GPIO)
  // set high before output mode to avoid a low glitch
  stm32_gpio_enable_clock(gpio_get_port(PWR_ON_GPIO));
  gpio_set(PWR_ON_GPIO);
  gpio_init(PWR_ON_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
#endif
}

void pwrOff()
{
#if defined(PWR_ON_GPIO)
  gpio_clear(PWR_ON_GPIO);
#endif
}

#if defined(PWR_EXTRA_SWITCH_GPIO)
bool pwrForcePressed()
{
  return !gpio_read(PWR_SWITCH_GPIO) && !gpio_read(PWR_EXTRA_SWITCH_GPIO);
}
#endif

bool pwrPressed()
{
#if defined(RADIO_C14) && defined(DEBUG_SEGGER_RTT)
  // Required to allow powering with USB the MCU for RTT flashing
  // and not have the radio turn itself off on power on
  if (usbPlugged()) {
    return false;
  }
  else {
    return !gpio_read(PWR_SWITCH_GPIO);
  }
#endif
#if defined(PWR_EXTRA_SWITCH_GPIO)

  #if defined(PWR_BUTTON_DUAL)
    return pwrForcePressed();
  #else
    return !gpio_read(PWR_SWITCH_GPIO) || !gpio_read(PWR_EXTRA_SWITCH_GPIO);
  #endif

#elif defined(PWR_SWITCH_GPIO)
  return !gpio_read(PWR_SWITCH_GPIO);
#else
  return true;
#endif
}

bool pwrOffPressed()
{
#if defined(PWR_BUTTON_PRESS)
  return pwrPressed();
#elif defined(PWR_SWITCH_GPIO)
  return !pwrPressed();
#else
  return false;
#endif
}

#if defined(PWR_BUTTON_PRESS) && !defined(PWR_BUTTON_MANAGED) && !defined(BOOT)

enum PwrHoldState : uint8_t {
  PWR_HOLD_FIRST_SAMPLE = 0,
  PWR_HOLD_RELEASED,
  PWR_HOLD_PRESSED,
};

static volatile uint8_t _pwr_hold_state = PWR_HOLD_FIRST_SAMPLE;
static volatile bool _pwr_hold_seen = false;
static volatile uint32_t _pwr_hold_start = 0;
static volatile uint32_t _pwr_hold_end = 0;

void pwrHoldSample()
{
  bool pressed = pwrPressed();
  uint32_t now = timersGetMsTick();

  switch (_pwr_hold_state) {
    case PWR_HOLD_FIRST_SAMPLE:
      // A press going on at the first sample powered the radio on:
      // it started before the timer, count it from the boot
      if (pressed) {
        _pwr_hold_start = 0;
        _pwr_hold_seen = true;
        _pwr_hold_state = PWR_HOLD_PRESSED;
      } else {
        _pwr_hold_state = PWR_HOLD_RELEASED;
      }
      break;

    case PWR_HOLD_RELEASED:
      // A later press (e.g. leaving a charging screen) restarts the count
      if (pressed) {
        _pwr_hold_start = now;
        _pwr_hold_seen = true;
        _pwr_hold_state = PWR_HOLD_PRESSED;
      }
      break;

    case PWR_HOLD_PRESSED:
      if (!pressed) {
        _pwr_hold_end = now;
        _pwr_hold_state = PWR_HOLD_RELEASED;
      }
      break;
  }
}

bool pwrHoldSeen() { return _pwr_hold_seen; }

bool pwrHoldActive() { return _pwr_hold_state == PWR_HOLD_PRESSED; }

uint32_t pwrHoldDuration()
{
  if (!_pwr_hold_seen) return 0;
  uint32_t end =
      _pwr_hold_state == PWR_HOLD_PRESSED ? timersGetMsTick() : _pwr_hold_end;
  return end - _pwr_hold_start;
}

#elif defined(PWR_BUTTON_PRESS) && !defined(PWR_BUTTON_MANAGED)

// The bootloader does not track the power button. No weak default in
// timers_driver.cpp: with LTO, GCC 14 inlined it instead of this definition
void pwrHoldSample() {}

#elif !defined(BOOT)

// No power button to hold (power switch, or power managed by the hardware):
// the radio was started on purpose, any power on delay is satisfied
bool pwrHoldSeen() { return true; }
bool pwrHoldActive() { return false; }
uint32_t pwrHoldDuration() { return UINT32_MAX; }
#endif

void pwrResetHandler()
{
  if (WAS_RESET_BY_WATCHDOG_OR_SOFTWARE()) {
    pwrOn();
  }
}

#if defined(BOOT)
void* _pwr_init_hook[] __INIT_HOOK = {
  (void*)pwrResetHandler,
};
#endif
