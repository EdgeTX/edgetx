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

#include "csd203.h"

#include "debug.h"
#include "delays_driver.h"
#include "hal/i2c_driver.h"

// CSD203 register map
#define CSD203_REG_CONFIG       0x00
#define CSD203_REG_SHUNT_V     0x01
#define CSD203_REG_BUS_V       0x02
#define CSD203_REG_POWER       0x03
#define CSD203_REG_CURRENT     0x04
#define CSD203_REG_CALIBRATION 0x05
#define CSD203_REG_MFR_ID      0xFE

#define CSD203_MFR_ID_EXPECTED 0x4153

// Calibration parameter: gain * 10000K
#define CSD203_CAL_PARAM       51200

// Config register fields (matching CSD203 datasheet)
#define CFG_RST         (1 << 15)
#define CFG_AVG_16      (2 << 9)
#define CFG_VBUS_CT_1MS (4 << 5)
#define CFG_VSHT_CT_1MS (4 << 2)
#define CFG_MODE_CONT   7

static int csd203_read_reg(csd203_t* dev, uint8_t reg, uint16_t* value)
{
  uint8_t buf[2];
  if (i2c_read(dev->bus, dev->addr, reg, 1, buf, 2) < 0)
    return -1;
  *value = (buf[0] << 8) | buf[1];
  return 0;
}

static int csd203_write_reg(csd203_t* dev, uint8_t reg, uint16_t value)
{
  uint8_t buf[2] = {(uint8_t)(value >> 8), (uint8_t)(value & 0xFF)};
  return i2c_write(dev->bus, dev->addr, reg, 1, buf, 2);
}

int csd203_init(csd203_t* dev, etx_i2c_bus_t bus, uint16_t addr,
                uint16_t rshunt, uint16_t current_lsb)
{
  dev->bus = bus;
  dev->addr = addr;
  dev->current_lsb = current_lsb;
  dev->initialized = false;

  uint16_t config = CFG_RST | CFG_AVG_16 | CFG_VBUS_CT_1MS |
                    CFG_VSHT_CT_1MS | CFG_MODE_CONT;
  if (csd203_write_reg(dev, CSD203_REG_CONFIG, config) < 0)
    return -1;

  uint16_t cal = CSD203_CAL_PARAM / (current_lsb * rshunt);
  if (csd203_write_reg(dev, CSD203_REG_CALIBRATION, cal) < 0)
    return -1;

  delay_ms(1);

  uint16_t mfr_id;
  if (csd203_read_reg(dev, CSD203_REG_MFR_ID, &mfr_id) < 0)
    return -1;

  if (mfr_id != CSD203_MFR_ID_EXPECTED)
    return -1;

  // Dummy current read to clear conversion-ready flag
  uint16_t dummy;
  csd203_read_reg(dev, CSD203_REG_CURRENT, &dummy);

  dev->initialized = true;
  return 0;
}

int csd203_read_voltage(csd203_t* dev, uint16_t* mv)
{
  uint16_t raw;
  if (csd203_read_reg(dev, CSD203_REG_BUS_V, &raw) < 0) return -1;
  *mv = (uint16_t)(((uint32_t)raw * 5) / 4);  // 1.25 mV/LSB
  return 0;
}

int csd203_read_current(csd203_t* dev, int16_t* ma)
{
  uint16_t raw;
  if (csd203_read_reg(dev, CSD203_REG_CURRENT, &raw) < 0) return -1;
  // the calibration gives a current LSB of current_lsb / 10 mA
  *ma = (int16_t)((int32_t)(int16_t)raw * dev->current_lsb / 10);
  return 0;
}
