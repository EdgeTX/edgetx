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

// Power sensors of the HelloRadioSky V14 and V16 (3 CSD203 on I2C bus 1)
void powerSensorsInit();

// Device supply battery
uint16_t getBatteryVoltage();     // 10mV steps
int16_t getExtModuleCurrent();    // mA

// 2S pack mid-cell tap / system consumption
uint16_t getBatteryMidVoltage();  // 10mV steps
int16_t getSystemCurrent();       // mA

// External RF module supply / internal RF module
uint16_t getExtModuleVoltage();   // 10mV steps
int16_t getIntModuleCurrent();    // mA
