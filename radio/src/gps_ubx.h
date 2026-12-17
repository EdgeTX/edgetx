/*
 * Copyright (C) EdgeTX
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

#include <inttypes.h>

bool gpsNewFrameUBX(uint8_t c);
void gpsUbxReset();
#if defined(GPS_RECEIVER_DIAGNOSTICS)
void gpsUbxResetParser();
bool gpsUbxSetBaud(uint32_t baud);
bool gpsUbxPollBaud();

struct GpsUbxSettings {
  uint32_t baud;
  uint16_t measurementMs;
  uint16_t navRatio;
  uint8_t constellations;
  bool fresh;
  bool pending;
  const char* status;
  const char* profileStatus;
  uint32_t savedBaud;
  const char* requested;
  uint32_t requestedValue;
};

extern const char* const gpsUbxConstellationNames[6];
GpsUbxSettings gpsUbxGetSettings();
const char* gpsUbxProfileStatus();
bool gpsUbxRequestSetting(const char* setting, uint32_t value);
#endif
void gpsUbxWakeup(bool detecting);

// Optional u-blox configuration. Changes affect receiver RAM only.
// Return false if the UBX protocol/serial driver is not active.
constexpr uint8_t GPS_UBX_MIN_RATE_HZ = 1;
constexpr uint8_t GPS_UBX_MAX_RATE_HZ = 10;

constexpr uint16_t gpsUbxRateIntervalMs(uint32_t hz)
{
  return hz >= GPS_UBX_MIN_RATE_HZ && hz <= GPS_UBX_MAX_RATE_HZ
      ? (1000u + hz / 2) / hz : 0;
}

bool gpsUbxSetRate(uint8_t hz);
bool gpsUbxSetConstellation(uint32_t key, bool enabled);
