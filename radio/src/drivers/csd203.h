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

#include "hal/i2c_driver.h"

typedef struct {
  etx_i2c_bus_t bus;
  uint16_t addr;
  uint16_t current_lsb;  // in 0.1 mA
  bool initialized;
} csd203_t;

// rshunt in mOhm, current_lsb in 0.1 mA (bus lock held by the caller).
// Returns < 0 if the sensor doesn't answer.
int csd203_init(csd203_t* dev, etx_i2c_bus_t bus, uint16_t addr,
                uint16_t rshunt, uint16_t current_lsb);

// Bus voltage in mV and current in mA (bus lock held by the caller).
// Return < 0 on I2C error.
int csd203_read_voltage(csd203_t* dev, uint16_t* mv);
int csd203_read_current(csd203_t* dev, int16_t* ma);

