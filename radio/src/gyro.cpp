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

#include "edgetx.h"
#include "hal.h"
#include "hal/i2c_driver.h"
#include "hal/usb_driver.h"
#include "os/timer.h"

#define _USE_MATH_DEFINES
#include <math.h>

#define COMPLEMENTARY_ALPHA  0.92f
#define LP_FILTER_ALPHA      0.9f
#define SAMPLE_TIME_S        0.01f
#define GYRO_POLL_PERIOD_MS  10
#define G_FILTER_ALPHA       0.5f
#define G_BASE_ALPHA         0.98f    // 1 g reference, only tracked at rest
#define G_BASE_GATE          0.08f    // rest window, fraction of 1 g
#define G_BASE_RESEED        200      // samples outside the window before re-seeding
#define G_FULL_SCALE         4.0f     // dynamic g that maps to +RESX

int16_t gyroOutputs[2];

static imu_read_fn readFn;
static etx_i2c_bus_t i2cBus;
static uint8_t errors;
static int16_t offset_x, offset_y;
static int16_t range_x = 8192, range_y = 8192;
static int16_t raw_ax, raw_ay;
static float gForce;
static float gBase;
static uint16_t gOutside;

static timer_handle_t _gyro_timer = TIMER_INITIALIZER;

// filter state
static bool filterInitialized;
static float roll, pitch, yaw;
static float filteredAccel[3];
static float prevAccel[3];
static float filteredGyro[3];
static float prevGyro[3];

static float lowPass(float val, float prev, float alpha)
{
  return alpha * prev + (1.0f - alpha) * val;
}

static void gyroFilter(etx_imu_data_t* raw)
{
  // low-pass
  filteredAccel[0] = lowPass(raw->accel_x, prevAccel[0], LP_FILTER_ALPHA);
  filteredAccel[1] = lowPass(raw->accel_y, prevAccel[1], LP_FILTER_ALPHA);
  filteredAccel[2] = lowPass(raw->accel_z, prevAccel[2], LP_FILTER_ALPHA);

  filteredGyro[0] = lowPass(raw->gyro_x, prevGyro[0], LP_FILTER_ALPHA);
  filteredGyro[1] = lowPass(raw->gyro_y, prevGyro[1], LP_FILTER_ALPHA);
  filteredGyro[2] = lowPass(raw->gyro_z, prevGyro[2], LP_FILTER_ALPHA);

  prevAccel[0] = filteredAccel[0];
  prevAccel[1] = filteredAccel[1];
  prevAccel[2] = filteredAccel[2];

  prevGyro[0] = filteredGyro[0];
  prevGyro[1] = filteredGyro[1];
  prevGyro[2] = filteredGyro[2];

  // complementary filter for attitude
  float ax = raw->accel_x;
  float ay = raw->accel_y;
  float az = raw->accel_z;

  float norm = sqrtf(ax * ax + ay * ay + az * az);
  if (norm == 0.0f) return;
  ax /= norm;
  ay /= norm;
  az /= norm;

  float accelRoll  = atan2f(ay, sqrtf(ax * ax + az * az));
  float accelPitch = atan2f(-ax, sqrtf(ay * ay + az * az));

  if (!filterInitialized) {
    roll  = accelRoll;
    pitch = accelPitch;
    yaw   = 0.0f;
    filterInitialized = true;
  } else {
    float dt = SAMPLE_TIME_S;
    roll  = COMPLEMENTARY_ALPHA * (roll  + raw->gyro_x * dt) +
            (1.0f - COMPLEMENTARY_ALPHA) * accelRoll;
    pitch = COMPLEMENTARY_ALPHA * (pitch + raw->gyro_y * dt) +
            (1.0f - COMPLEMENTARY_ALPHA) * accelPitch;
    yaw  += raw->gyro_z * dt;

    if (yaw > (float)M_PI) yaw -= 2.0f * (float)M_PI;
    if (yaw < -(float)M_PI) yaw += 2.0f * (float)M_PI;
  }
}

// Fixed hardware mounting correction from the target hal.h (X = bit 0, Y = bit 1).
// This accounts for how the chip is physically positioned and is always applied.
static uint8_t imuHwInvertMask()
{
  uint8_t mask = 0;
#if defined(IMU_INVERT_X)
  mask |= (1 << IMU_AXIS_X);
#endif
#if defined(IMU_INVERT_Y)
  mask |= (1 << IMU_AXIS_Y);
#endif
  return mask;
}

// User-selectable inversion, stored verbatim and defaulting to off.
bool getImuInversion(uint8_t axis)
{
  return (g_eeGeneral.imuInvert >> axis) & 1;
}

void setImuInversion(uint8_t axis, bool value)
{
  if (value)
    g_eeGeneral.imuInvert |= (1 << axis);
  else
    g_eeGeneral.imuInvert &= ~(1 << axis);
}

// Effective inversion applied to sensor data: hardware correction XOR user choice.
static bool imuAxisInverted(uint8_t axis)
{
  uint8_t effective = g_eeGeneral.imuInvert ^ imuHwInvertMask();
  return (effective >> axis) & 1;
}

static void gyroTimerCb(timer_handle_t* timer)
{
  (void)timer;

  if (!readFn || errors >= 100 || usbPluggedInStorageMode())
    return;

  if (!i2c_trylock(i2cBus))
    return;

  etx_imu_data_t raw;
  int rc = readFn(&raw);
  i2c_unlock(i2cBus);

  if (rc < 0) {
    ++errors;
    return;
  }

  errors = 0;

  if (imuAxisInverted(IMU_AXIS_X)) {
    raw.accel_x = -raw.accel_x;
    raw.gyro_x  = -raw.gyro_x;
  }
  if (imuAxisInverted(IMU_AXIS_Y)) {
    raw.accel_y = -raw.accel_y;
    raw.gyro_y  = -raw.gyro_y;
  }

  gyroFilter(&raw);

  raw_ax = (int16_t)filteredAccel[0];
  raw_ay = (int16_t)filteredAccel[1];

  int16_t ax = raw_ax - offset_x;
  int16_t ay = raw_ay - offset_y;

  gyroOutputs[0] = (ax * float(RESX)) / range_x;
  gyroOutputs[1] = (ay * float(RESX)) / range_y;

  float mag = sqrtf(raw.accel_x * raw.accel_x + raw.accel_y * raw.accel_y +
                    raw.accel_z * raw.accel_z);
  if (gBase == 0.0f) gBase = mag;
  if (fabsf(mag - gBase) < G_BASE_GATE * gBase) {
    gBase = lowPass(mag, gBase, G_BASE_ALPHA);
    gOutside = 0;
  } else if (++gOutside >= G_BASE_RESEED) {
    gBase = mag;
    gOutside = 0;
  }
  gForce = lowPass(mag - gBase, gForce, G_FILTER_ALPHA);
}

int16_t gyroScaledG()
{
  if (!imuHasGForce() || gBase <= 0.0f) return -RESX;
  // |dynamic g|: 0 g -> -RESX, G_FULL_SCALE g -> +RESX
  float v = fabsf(gForce) * 2.0f * float(RESX) / (gBase * G_FULL_SCALE) - RESX;
  return limit<int16_t>(-RESX, v, RESX);
}

void gyroStart(const etx_imu_t* imu)
{
  if (imu) {
    readFn = imu->driver->read;
    i2cBus = imu->bus;

    timer_create(&_gyro_timer, gyroTimerCb, "gyro",
                 GYRO_POLL_PERIOD_MS, true);
    timer_start(&_gyro_timer);
  } else {
    readFn = nullptr;
  }
}

void gyroStop()
{
  timer_stop(&_gyro_timer);
  readFn = nullptr;
}

int16_t gyroScaledX()
{
#if defined(IMU_SWAP_TILT_XY)
  float v = gyroOutputs[1];
#else
  float v = gyroOutputs[0];
#endif
#if defined(IMU_INVERT_TILT_X)
  v = -v;
#endif
  return limit<int16_t>(-RESX, v, RESX);
}

int16_t gyroScaledY()
{
#if defined(IMU_SWAP_TILT_XY)
  float v = gyroOutputs[0];
#else
  float v = gyroOutputs[1];
#endif
#if defined(IMU_INVERT_TILT_Y)
  v = -v;
#endif
  return limit<int16_t>(-RESX, v, RESX);
}

void gyroSetIMU_X(int16_t offset, int16_t range)
{
  if (offset == -1) offset_x = raw_ax;
  else offset_x = offset;
  range_x = range * 8192 / 180;
}

void gyroSetIMU_Y(int16_t offset, int16_t range)
{
  if (offset == -1) offset_y = raw_ay;
  else offset_y = offset;
  range_y = range * 8192 / 180;
}
