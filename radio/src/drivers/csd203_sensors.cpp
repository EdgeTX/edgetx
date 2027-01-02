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

#include "csd203_sensors.h"
#include "csd203.h"

#include "debug.h"
#include "delays_driver.h"
#include "hal/i2c_driver.h"
#include "os/timer.h"

extern bool suspendI2CTasks;

static etx_i2c_bus_t csd203_bus;
static uint8_t csd203_count;
static csd203_t csd203_dev[CSD203_MAX_SENSORS];

static uint16_t csd203VoltMv[CSD203_MAX_SENSORS];
static int16_t csd203CurrMa[CSD203_MAX_SENSORS];

// EMA low-pass: value += (sample - value) / 2^shift
#define CSD203_VOLT_EMA_SHIFT 4
#define CSD203_CURR_EMA_SHIFT 3

typedef struct {
  int32_t value;
  bool inited;
} csd203_ema_t;

static csd203_ema_t csd203VoltFilt[CSD203_MAX_SENSORS];
static csd203_ema_t csd203CurrFilt[CSD203_MAX_SENSORS];

static int32_t csd203Ema(csd203_ema_t* filt, int32_t sample, uint8_t shift)
{
  if (!filt->inited) {
    filt->value = sample;
    filt->inited = true;
  } else {
    filt->value += (sample - filt->value) >> shift;
  }
  return filt->value;
}

static int16_t csd203ClampI16(int32_t value)
{
  if (value > INT16_MAX) return INT16_MAX;
  if (value < INT16_MIN) return INT16_MIN;
  return (int16_t)value;
}

static uint16_t csd203ClampU16(int32_t value)
{
  if (value < 0) return 0;
  if (value > UINT16_MAX) return UINT16_MAX;
  return (uint16_t)value;
}

static timer_handle_t csd203_timer = TIMER_INITIALIZER;

#define CSD203_POLL_PERIOD_MS 10

// Read one sensor (bus lock held by the caller)
static void csd203Sample(uint8_t idx)
{
  csd203_t* dev = &csd203_dev[idx];
  if (!dev->initialized) return;

  // on error, keep the last readings
  int16_t ma;
  if (csd203_read_current(dev, &ma) == 0)
    csd203CurrMa[idx] = csd203ClampI16(
        csd203Ema(&csd203CurrFilt[idx], ma, CSD203_CURR_EMA_SHIFT));

  uint16_t mv;
  if (csd203_read_voltage(dev, &mv) == 0)
    csd203VoltMv[idx] = csd203ClampU16(
        csd203Ema(&csd203VoltFilt[idx], mv, CSD203_VOLT_EMA_SHIFT));
}

static void csd203TimerCb(timer_handle_t* timer)
{
  (void)timer;
  static uint8_t idx = 0;

  if (suspendI2CTasks) return;
  if (!i2c_trylock(csd203_bus)) return;
  csd203Sample(idx);
  i2c_unlock(csd203_bus);
  if (++idx >= csd203_count) idx = 0;
}

void csd203_sensors_start(etx_i2c_bus_t bus, const csd203_sensor_t* sensors,
                          uint8_t count)
{
  if (count > CSD203_MAX_SENSORS) count = CSD203_MAX_SENSORS;
  csd203_bus = bus;
  csd203_count = count;

  if (i2c_init(bus) < 0)
    return;

  bool any = false;
  for (uint8_t i = 0; i < count; i++) {
    if (i > 0) delay_ms(5);
    csd203_init(&csd203_dev[i], bus, sensors[i].addr, sensors[i].rshunt,
                sensors[i].current_lsb);
    any = any || csd203_dev[i].initialized;
  }

  // Prime the readings so that they don't read a false 0 until the timer's
  // first poll of each sensor. Runs pre-scheduler, so no bus lock is needed
  // (matches the init reads above).
  for (uint8_t i = 0; i < count; i++) csd203Sample(i);

  if (any) {
    timer_create(&csd203_timer, csd203TimerCb, "csd203",
                 CSD203_POLL_PERIOD_MS, true);
    timer_start(&csd203_timer);
  }
}

uint16_t csd203_sensors_voltage(uint8_t idx)
{
  return idx < csd203_count ? csd203VoltMv[idx] : 0;
}

int16_t csd203_sensors_current(uint8_t idx)
{
  return idx < csd203_count ? csd203CurrMa[idx] : 0;
}
