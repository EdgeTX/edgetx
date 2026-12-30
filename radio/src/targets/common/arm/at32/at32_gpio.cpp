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

#include "at32_gpio.h"

// F1-style pin configuration, 4 bits per pin in CFGLR (pins 0-7) and
// CFGHR (pins 8-15): IOMC[1:0] = mode, IOFC[1:0] = function.
enum {
  IOMC_INPUT    = 0x0,
  IOMC_STRONGER = 0x1,  // output, stronger sourcing/sinking
  IOMC_MODERATE = 0x2,  // output, moderate sourcing/sinking
};

enum {
  IOFC_IN_ANALOG   = 0x0,
  IOFC_IN_FLOATING = 0x1,
  IOFC_IN_PULL     = 0x2,  // pull direction from ODT: 1 = up, 0 = down
  IOFC_OUT_PP      = 0x0,
  IOFC_OUT_OD      = 0x1,
  IOFC_MUX_PP      = 0x2,
};

#define IOFC_OD_BIT 0x1
#define IOFC_MUX_BIT 0x2

static inline gpio_type* _port(gpio_t pin)
{
  return (gpio_type*)(pin & ~(0x0f));
}

static inline int _pin_num(gpio_t pin)
{
  return (pin & 0x0f);
}

static inline void _enable_clock(gpio_type* port)
{
  // GPIOA..GPIOE enable bits are APB2EN[6:2], ports are 0x400 apart
  uint32_t idx = (((uint32_t)port) - GPIOA_BASE) / 0x0400UL;
  CRM->apb2en |= (1UL << (2 + idx));
  (void)CRM->apb2en;  // read back: clock active before the first access
}

static inline __IO uint32_t* _cfg_reg(gpio_type* port, int pin_num)
{
  return (pin_num < 8) ? &port->cfglr : &port->cfghr;
}

static inline unsigned _get_cfg(gpio_type* port, int pin_num)
{
  return (*_cfg_reg(port, pin_num) >> ((pin_num & 7) * 4)) & 0xf;
}

static inline void _set_cfg(gpio_type* port, int pin_num, unsigned iomc,
                            unsigned iofc)
{
  __IO uint32_t* reg = _cfg_reg(port, pin_num);
  unsigned shift = (pin_num & 7) * 4;
  uint32_t tmp = *reg;
  tmp &= ~(0xfUL << shift);
  tmp |= ((iomc | (iofc << 2)) & 0xfUL) << shift;
  *reg = tmp;
}

static inline unsigned _out_iomc(gpio_speed_t speed)
{
  return (speed >= GPIO_PIN_SPEED_HIGH) ? IOMC_STRONGER : IOMC_MODERATE;
}

gpio_type* gpio_get_port(gpio_t pin)
{
  return _port(pin);
}

uint32_t gpio_get_pin(gpio_t pin)
{
  return _pin_num(pin);
}

void gpio_init(gpio_t pin, gpio_mode_t mode, gpio_speed_t speed)
{
  gpio_type* port = _port(pin);
  int pin_num = _pin_num(pin);

  _enable_clock(port);

  if (mode & 0x3) {
    // output: the output level is kept (set it before switching to output)
    unsigned iofc = ((mode >> 4) & 1) ? IOFC_OUT_OD : IOFC_OUT_PP;
    _set_cfg(port, pin_num, _out_iomc(speed), iofc);
    return;
  }

  unsigned pull = (mode >> 2) & 0x3;
  if (pull == 0) {
    _set_cfg(port, pin_num, IOMC_INPUT, IOFC_IN_FLOATING);
    return;
  }

  // pull direction is set via the output data register. From output-low,
  // IN_PU drives the pin high for one RMW before it is an input: the line
  // is charged actively.
  if (pull == 1) {
    port->scr = (1UL << pin_num);
  } else {
    port->clr = (1UL << pin_num);
  }
  _set_cfg(port, pin_num, IOMC_INPUT, IOFC_IN_PULL);
}

void gpio_init_af(gpio_t pin, gpio_af_t af, gpio_speed_t speed)
{
  (void)af;
  gpio_type* port = _port(pin);
  int pin_num = _pin_num(pin);

  _enable_clock(port);
  _set_cfg(port, pin_num, _out_iomc(speed), IOFC_MUX_PP);
}

void gpio_set_af(gpio_t pin, gpio_af_t af)
{
  (void)af;
  gpio_type* port = _port(pin);
  int pin_num = _pin_num(pin);

  unsigned cfg = _get_cfg(port, pin_num);
  unsigned iomc = cfg & 0x3;
  unsigned iofc = cfg >> 2;
  if (iomc == IOMC_INPUT) {
    iomc = IOMC_MODERATE;
    iofc = 0;
  }
  // keep push-pull / open-drain, switch to the peripheral function
  _set_cfg(port, pin_num, iomc, (iofc & IOFC_OD_BIT) | IOFC_MUX_BIT);
}

void gpio_init_analog(gpio_t pin)
{
  gpio_type* port = _port(pin);
  int pin_num = _pin_num(pin);

  _enable_clock(port);
  _set_cfg(port, pin_num, IOMC_INPUT, IOFC_IN_ANALOG);
}

// Same values as STM32 MODER: 0 input, 1 output, 2 alternate, 3 analog
gpio_mode_t gpio_get_mode(gpio_t pin)
{
  unsigned cfg = _get_cfg(_port(pin), _pin_num(pin));
  unsigned iomc = cfg & 0x3;
  unsigned iofc = cfg >> 2;

  if (iomc == IOMC_INPUT) {
    return (iofc == IOFC_IN_ANALOG) ? 3 : 0;
  }
  return (iofc & IOFC_MUX_BIT) ? 2 : 1;
}

int gpio_read(gpio_t pin)
{
  return (_port(pin)->idt & (1UL << _pin_num(pin)));
}

void gpio_set(gpio_t pin)
{
  _port(pin)->scr = (1UL << _pin_num(pin));
}

void gpio_clear(gpio_t pin)
{
  _port(pin)->clr = (1UL << _pin_num(pin));
}

void gpio_toggle(gpio_t pin)
{
  if (gpio_read(pin)) {
    gpio_clear(pin);
  } else {
    gpio_set(pin);
  }
}

void gpio_write(gpio_t pin, int value)
{
  if (value) {
    gpio_set(pin);
  } else {
    gpio_clear(pin);
  }
}
