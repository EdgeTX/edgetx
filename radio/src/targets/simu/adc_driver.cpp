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

#include "simulib.h"
#include "hal/adc_driver.h"

#include "definitions.h"
#include "myeeprom.h"

#include "translations/translations.h"
#include "hal_adc_inputs.inc"

extern uint8_t g_vbat100mV;

static_assert(DIM(_flex_inputs) <= MAX_POTS, "Too many pots and sliders");

void enableVBatBridge(){}
void disableVBatBridge(){}
bool isVBatBridgeEnabled(){ return false; }

uint16_t getLuxSensorValue()
{
  if (adcGetMaxInputs(ADC_INPUT_LUX) < 1) return 0;
  return anaIn(adcGetInputOffset(ADC_INPUT_LUX));
}

uint16_t getBatteryVoltage()
{
#if defined(RTIF_ROLE_UI)
  return g_vbat100mV * 10;  // only the RT measures it
#else
  if (adcGetMaxInputs(ADC_INPUT_VBAT) < 1) {
    // Battery is not an ADC input on this board (e.g. read from an I2C
    // sensor on hardware), so report the same default as simu_start_conversion
    uint16_t vBatWarn = BATTERY_WARN;
    if (g_eeGeneral.vBatWarn > 0) vBatWarn = g_eeGeneral.vBatWarn;
    return (vBatWarn + 5) * 10;
  }
  return anaIn(adcGetInputOffset(ADC_INPUT_VBAT));
#endif
}

uint16_t getRTCBatteryVoltage()
{
  return 300;
}

#if defined(CSD203_SENSOR)
// No CSD203 current/voltage sensors in the simulator
uint16_t getBatteryMidVoltage() { return 0; }
uint16_t getExtModuleVoltage() { return 0; }
int16_t getExtModuleCurrent() { return 0; }
int16_t getSystemCurrent() { return 0; }
int16_t getIntModuleCurrent() { return 0; }
#endif

extern uint16_t simuGetAnalog(uint8_t idx);

// Negative = no override, fall back to the vBatWarn-derived default below.
static int32_t s_simuTxVoltageOverride = -1;

void simuSetTxVoltage(int32_t decivolts)
{
  s_simuTxVoltageOverride = decivolts;
}

static bool simu_start_conversion()
{
  int max_input = adcGetMaxInputs(ADC_INPUT_ALL);
  for (int i = 0; i < max_input; i++) {
    setAnalogValue(i, simuGetAnalog(i));
  }

  int i = adcGetInputOffset(ADC_INPUT_VBAT);
  if (i > 0) {
    uint16_t vBatDeciVolts;
    if (s_simuTxVoltageOverride >= 0) {
      vBatDeciVolts = (uint16_t)s_simuTxVoltageOverride;
    } else {
      // set battery default voltage: +0.5V above the warning threshold
      uint16_t vBatWarn = BATTERY_WARN;
      if (g_eeGeneral.vBatWarn > 0) vBatWarn = g_eeGeneral.vBatWarn;
      vBatDeciVolts = vBatWarn + 5;
    }
    uint16_t volts = vBatDeciVolts * 10; // prec2
    setAnalogValue(i, volts * 2);
  }

  return true;
}

extern const etx_hal_adc_driver_t simu_adc_driver;

const etx_hal_adc_driver_t simu_adc_driver = {
  .inputs = _hal_inputs,
  .default_pots_cfg = _pot_default_config,
  .init = nullptr,
  .start_conversion = simu_start_conversion,
  .wait_completion = nullptr,
};
