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


#include "power_sensors.h"

#include "drivers/csd203_sensors.h"
#include "stm32_i2c_driver.h"

// Sensor roles, by address (A1/A0 strapping); shunt 10 mOhm, current LSB 1 mA
enum { SENSOR_MAIN, SENSOR_INTERNAL, SENSOR_EXTERNAL };

static const csd203_sensor_t _sensors[] = {
    {0x44, 10, 10},  // main: A1=VS, A0=GND
    {0x45, 10, 10},  // internal: A1=VS, A0=VS
    {0x41, 10, 10},  // external: A1=GND, A0=VS
};

void powerSensorsInit()
{
  csd203_sensors_start(I2C_Bus_1, _sensors,
                       sizeof(_sensors) / sizeof(_sensors[0]));
}

uint16_t getBatteryVoltage()
{
  return csd203_sensors_voltage(SENSOR_EXTERNAL) / 10;
}

int16_t getExtModuleCurrent()
{
  return csd203_sensors_current(SENSOR_EXTERNAL);
}

uint16_t getBatteryMidVoltage()
{
  return csd203_sensors_voltage(SENSOR_MAIN) / 10;
}

int16_t getSystemCurrent() { return csd203_sensors_current(SENSOR_MAIN); }

uint16_t getExtModuleVoltage()
{
  return csd203_sensors_voltage(SENSOR_INTERNAL) / 10;
}

int16_t getIntModuleCurrent()
{
  return csd203_sensors_current(SENSOR_INTERNAL);
}
