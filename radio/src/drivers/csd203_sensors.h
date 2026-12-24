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

// CSD203 power sensors on one bus, polled in turn by a timer (one sensor per
// 10 ms), with their readings low-pass filtered

#define CSD203_MAX_SENSORS 4

typedef struct {
  uint16_t addr;
  uint16_t rshunt;       // mOhm
  uint16_t current_lsb;  // 0.1 mA
} csd203_sensor_t;

// Probes the sensors (before the scheduler starts) and starts polling them
void csd203_sensors_start(etx_i2c_bus_t bus, const csd203_sensor_t* sensors,
                          uint8_t count);

// Readings of sensors[idx]: 0 until it answered
uint16_t csd203_sensors_voltage(uint8_t idx);  // mV
int16_t csd203_sensors_current(uint8_t idx);   // mA
