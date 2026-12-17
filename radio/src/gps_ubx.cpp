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
 *
 * This file is based on code from Betaflight project
 * https://github.com/betaflight/betaflight
 *
 * Cleanflight and Betaflight are free software. You can redistribute
 * this software and/or modify this software under the terms of the
 * GNU General Public License as published by the Free Software
 * Foundation, either version 3 of the License, or (at your option)
 * any later version.
 *
 * Cleanflight and Betaflight are distributed in the hope that they
 * will be useful, but WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this software.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 */

#include <ctype.h>

#include "gps.h"
#include "gps_ubx.h"
#include "edgetx.h"
#if defined(GPS_RECEIVER_DIAGNOSTICS)
#include "crc.h"
#include <stddef.h>
#endif

extern const etx_serial_driver_t* gpsSerialDrv;
extern void* gpsSerialCtx;

// https://docs.ros.org/en/noetic/api/ublox_msgs/html/msg/NavPVT.html
typedef struct ubxNavPvt_s {
  uint32_t time;         // GPS Millisecond time of week [ms]
  uint16_t year;         // Year (UTC)
  uint8_t month;         // Month, range 1..12 (UTC)
  uint8_t day;           // Day of month, range 1..31 (UTC)
  uint8_t hour;          // Hour of day, range 0..23 (UTC)
  uint8_t min;           // Minute of hour, range 0..59 (UTC)
  uint8_t sec;           // Seconds of minute, range 0..60 (UTC)
  uint8_t valid;         // Validity flags
  uint32_t tAcc;         // time accuracy estimate [ns] (UTC)
  int32_t nano;          // fraction of a second [ns], range -1e9 .. 1e9 (UTC)
  uint8_t fixType;       // GNSS fix Type
  uint8_t flags;         // Fix Status Flags
  uint8_t flags2;        // Additional Flags
  uint8_t numSV;         // Number of SVs used in Nav Solution
  int32_t lon;           // Longitude [deg / 1e-7]
  int32_t lat;           // Latitude [deg / 1e-7]
  int32_t height;        // Height above Ellipsoid [mm]
  int32_t hMSL;          // Height above mean sea level [mm]
  uint32_t hAcc;         // Horizontal Accuracy Estimate [mm]
  uint32_t vAcc;         // Vertical Accuracy Estimate [mm]
  int32_t velN;          // NED north velocity [mm/s]
  int32_t velE;          // NED east velocity [mm/s]
  int32_t velD;          // NED down velocity [mm/s]
  int32_t gSpeed;        // Ground Speed (2-D) [mm/s]
  int32_t headMot;       // Heading of motion 2-D [deg / 1e-5]
  uint32_t sAcc;         // Speed Accuracy Estimate [mm/s]
  uint32_t headAcc;      // Heading Accuracy Estimate (both motion & vehicle)
  uint16_t pDOP;         // Position DOP [1 / 0.01]
  uint8_t flags3;        // Additional Flags
  uint8_t reserved0[5];  // Reserved
  int32_t headVeh;       // Heading of vehicle (2-D) [deg / 1e-5]
  int16_t magDec;        // # Magnetic declination [deg / 1e-2]
  uint16_t magAcc;       // Magnetic declination accuracy [deg / 1e-2]
} ubxNavPvt_t;

typedef struct ubxNavDop_s {
  uint32_t itow;  // GPS Millisecond Time of Week
  uint16_t gdop;  // Geometric DOP
  uint16_t pdop;  // Position DOP
  uint16_t tdop;  // Time DOP
  uint16_t vdop;  // Vertical DOP
  uint16_t hdop;  // Horizontal DOP
  uint16_t ndop;  // Northing DOP
  uint16_t edop;  // Easting DOP
} ubxNavDop_t;

typedef struct ubxCfgMsg_s {
  uint8_t msgClass;
  uint8_t msgID;
  uint8_t rate;
} ubxCfgMsg_t;

static void gpsSendMessage(uint16_t msg_type, uint16_t msg_len,
                           uint8_t* payload)
{
  if (!gpsSerialDrv) return;

  auto _sendByte = gpsSerialDrv->sendByte;
  if (!_sendByte) return;

  uint8_t ck_a, ck_b;
  gpsSerialDrv->sendByte(gpsSerialCtx, 0xb5);
  gpsSerialDrv->sendByte(gpsSerialCtx, 0x62);

  ck_b = ck_a = (msg_type >> 8);
  gpsSerialDrv->sendByte(gpsSerialCtx, msg_type >> 8);

  ck_b += (ck_a += (msg_type & 0xff));
  gpsSerialDrv->sendByte(gpsSerialCtx, msg_type & 0xff);
  ck_b += (ck_a += (msg_len & 0xff));
  gpsSerialDrv->sendByte(gpsSerialCtx, msg_len & 0xff);
  ck_b += (ck_a += (msg_len >> 8));
  gpsSerialDrv->sendByte(gpsSerialCtx, msg_len >> 8);
  for (int n = 0; n < msg_len; n++) {
    ck_b += (ck_a += payload[n]);
  }
  if (msg_len > 0) {
    gpsSerialDrv->sendBuffer(gpsSerialCtx, payload, msg_len);
  }
  gpsSerialDrv->sendByte(gpsSerialCtx, ck_a);
  gpsSerialDrv->sendByte(gpsSerialCtx, ck_b);
}

// M10 configuration keys use the UBX-CFG-VALSET key/value interface.
// Layer 1 is volatile RAM: never silently modify BBR or flash.
static bool gpsUbxSetU1(uint32_t key, uint8_t value)
{
  if (!gpsSerialDrv || !gpsSerialDrv->sendByte || !gpsSerialDrv->sendBuffer)
    return false;
  if (gpsSerialDrv->txCompleted && !gpsSerialDrv->txCompleted(gpsSerialCtx))
    return false;
  uint8_t payload[9] = {0, 1, 0, 0, uint8_t(key), uint8_t(key >> 8),
                        uint8_t(key >> 16), uint8_t(key >> 24), value};
  gpsSendMessage(0x068a, sizeof(payload), payload);
  return true;
}

#if defined(GPS_RECEIVER_DIAGNOSTICS)
static constexpr uint32_t UART1_BAUD_KEY = 0x40520001;

bool gpsUbxSetBaud(uint32_t baud)
{
  if (!gpsSerialDrv || !gpsSerialDrv->sendByte || !gpsSerialDrv->sendBuffer ||
      (gpsSerialDrv->txCompleted && !gpsSerialDrv->txCompleted(gpsSerialCtx)))
    return false;

  const uint32_t key = UART1_BAUD_KEY;
  uint8_t payload[12] = {0, 1, 0, 0, uint8_t(key), uint8_t(key >> 8),
                         uint8_t(key >> 16), uint8_t(key >> 24), uint8_t(baud),
                         uint8_t(baud >> 8), uint8_t(baud >> 16), uint8_t(baud >> 24)};
  gpsSendMessage(0x068a, sizeof(payload), payload); // VALSET, RAM only
  return true;
}

bool gpsUbxPollBaud()
{
  if (!gpsSerialDrv || !gpsSerialDrv->sendByte || !gpsSerialDrv->sendBuffer ||
      (gpsSerialDrv->txCompleted && !gpsSerialDrv->txCompleted(gpsSerialCtx)))
    return false;

  const uint32_t key = UART1_BAUD_KEY;
  uint8_t payload[8] = {0, 0, 0, 0, uint8_t(key), uint8_t(key >> 8),
                        uint8_t(key >> 16), uint8_t(key >> 24)};
  gpsSendMessage(0x068b, sizeof(payload), payload); // VALGET, RAM layer
  return true;
}

static uint32_t ubxReadU4(const uint8_t* bytes)
{
  return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
         (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
}
#endif

bool gpsUbxSetRate(uint8_t hz)
{
  const uint16_t interval = gpsUbxRateIntervalMs(hz);
  if (!interval) return false;
  // CFG-RATE-MEAS (U2) = measurement interval, milliseconds.
  if (!gpsSerialDrv || !gpsSerialDrv->sendByte || !gpsSerialDrv->sendBuffer)
    return false;
  if (gpsSerialDrv->txCompleted && !gpsSerialDrv->txCompleted(gpsSerialCtx))
    return false;
  uint32_t key = 0x30210001;
  uint8_t payload[16] = {0, 1, 0, 0, uint8_t(key), uint8_t(key >> 8),
                         uint8_t(key >> 16), uint8_t(key >> 24),
                         uint8_t(interval), uint8_t(interval >> 8),
                         0x02, 0x00, 0x21, 0x30, 1, 0}; // CFG-RATE-NAV = 1
  gpsSendMessage(0x068a, sizeof(payload), payload);
  return true;
}

bool gpsUbxSetConstellation(uint32_t key, bool enabled)
{
  switch (key) {
    case 0x1031001f:  // GPS
    case 0x10310020:  // SBAS
    case 0x10310021:  // Galileo
    case 0x10310022:  // BeiDou
    case 0x10310024:  // QZSS
    case 0x10310025:  // GLONASS
      return gpsUbxSetU1(key, enabled ? 1 : 0);
    default:
      return false;
  }
}

#if defined(GPS_RECEIVER_DIAGNOSTICS)
const char* const gpsUbxConstellationNames[6] = {
  "gps", "sbas", "galileo", "beidou", "qzss", "glonass",
};
static constexpr uint32_t gpsUbxConstellationKeys[] = {
  0x1031001f, 0x10310020, 0x10310021, 0x10310022, 0x10310024, 0x10310025,
};
static constexpr size_t NUM_CONSTELLATIONS = sizeof(gpsUbxConstellationKeys) /
                                             sizeof(gpsUbxConstellationKeys[0]);
static constexpr uint32_t RATE_MEAS_KEY = 0x30210001;
static constexpr uint32_t RATE_NAV_KEY = 0x30210002;
static constexpr uint32_t SETTINGS_REFRESH_TICKS = 300;
static constexpr uint32_t SETTINGS_EXPIRY_TICKS = 800;
static constexpr uint32_t SETTINGS_VERIFY_TICKS = 800;

enum class SettingsStage : uint8_t { Idle, Queued, Verifying, Baud };
struct SettingsState {
  GpsUbxSettings snapshot{};
  uint32_t receivedTick = 0;
  uint32_t receivedCount = 0;
  uint32_t interestTick = 0;
  uint32_t pollTick = 0;
  uint32_t requestTick = 0;
  uint32_t requestCount = 0;
  uint32_t requestPvtCount = 0;
  size_t constellation = NUM_CONSTELLATIONS;
  SettingsStage stage = SettingsStage::Idle;
  bool interested = false;
  bool polled = false;
};
static SettingsState settings;

constexpr uint32_t GPS_PROFILE_MAGIC = 0x31535047; // GPS1
struct GpsProfile {
  uint32_t magic;
  uint32_t generation;
  uint32_t baud;
  uint16_t measurementMs;
  uint16_t navRatio;
  uint8_t constellations;
  uint8_t reserved;
  uint16_t checksum;
};
static_assert(sizeof(GpsProfile) == 20 && offsetof(GpsProfile, checksum) == 18,
              "Unexpected GPS profile format");
static constexpr const char* gpsProfileFiles[] = {
  RADIO_PATH "/gps0.cfg", RADIO_PATH "/gps1.cfg",
};

// Alternate SD files so that an interrupted save leaves the last profile valid.
enum class ProfileStage : uint8_t { Unloaded, Reading, Applying, Baud, Done };
static GpsProfile gpsProfile{};
static ProfileStage gpsProfileStage = ProfileStage::Unloaded;
static uint32_t gpsProfileTick;
static int gpsProfileSlot = -1;
static bool gpsProfileNavVerified;
static const char* gpsProfileStatus = "Waiting for SD card";

static uint16_t gpsProfileChecksum(const GpsProfile& profile)
{
  return crc16(CRC_1021, reinterpret_cast<const uint8_t*>(&profile),
               offsetof(GpsProfile, checksum));
}

static bool gpsReadProfile(int slot, GpsProfile& profile)
{
  FIL file;
  if (f_open(&file, gpsProfileFiles[slot], FA_READ) != FR_OK) return false;
  UINT count;
  const bool full = f_size(&file) == sizeof(profile) &&
                    f_read(&file, &profile, sizeof(profile), &count) == FR_OK &&
                    count == sizeof(profile);
  f_close(&file);
  return full && profile.magic == GPS_PROFILE_MAGIC &&
         profile.checksum == gpsProfileChecksum(profile) &&
         (profile.baud == 0 || profile.baud == 115200 || profile.baud == 230400) &&
         profile.measurementMs >= 25 && profile.navRatio >= 1 && profile.navRatio <= 127 &&
         profile.constellations < (1u << NUM_CONSTELLATIONS) && profile.reserved == 0;
}

static bool gpsProfileRestoring()
{
  return gpsProfileStage == ProfileStage::Reading ||
         gpsProfileStage == ProfileStage::Applying ||
         gpsProfileStage == ProfileStage::Baud;
}

static bool gpsSaveAppliedSetting(uint32_t now)
{
  auto& active = settings.snapshot;
  if (!sdMounted() || !settings.receivedCount ||
      now - settings.receivedTick > SETTINGS_EXPIRY_TICKS) return false;

  GpsProfile next = gpsProfile;
  if (gpsProfileSlot < 0) {
    const uint32_t baud = active.baud == 115200 || active.baud == 230400 ? active.baud : 0;
    next = {GPS_PROFILE_MAGIC, 0, baud, active.measurementMs, active.navRatio,
            active.constellations, 0, 0};
  }
  if (settings.stage == SettingsStage::Baud) {
    next.baud = active.requestedValue;
  } else if (settings.constellation < NUM_CONSTELLATIONS) {
    const uint8_t bit = 1u << settings.constellation;
    next.constellations = (next.constellations & ~bit) | (active.constellations & bit);
  } else {
    next.measurementMs = active.measurementMs;
    next.navRatio = active.navRatio;
  }
  if (gpsProfileSlot >= 0 && next.baud == gpsProfile.baud &&
      next.measurementMs == gpsProfile.measurementMs && next.navRatio == gpsProfile.navRatio &&
      next.constellations == gpsProfile.constellations) return true;

  ++next.generation;
  next.checksum = gpsProfileChecksum(next);
  const int slot = gpsProfileSlot == 0 ? 1 : 0;
  FIL file;
  if (f_open(&file, gpsProfileFiles[slot], FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
    return false;
  UINT count;
  const bool written = f_write(&file, &next, sizeof(next), &count) == FR_OK &&
                       count == sizeof(next);
  if (f_close(&file) != FR_OK || !written) return false;
  gpsProfile = next;
  gpsProfileSlot = slot;
  gpsProfileStatus = "Profile saved on SD";
  return true;
}

static void gpsWriteProfileNavigation()
{
  uint8_t payload[4 + 5 * NUM_CONSTELLATIONS + 12] = {0, 1}; // RAM only
  size_t offset = 4;
  const auto append = [&](uint32_t value, unsigned size) {
    for (unsigned i = 0; i < size; ++i)
      payload[offset++] = uint8_t(value >> (i * 8));
  };
  for (size_t i = 0; i < NUM_CONSTELLATIONS; ++i) {
    append(gpsUbxConstellationKeys[i], 4);
    append((gpsProfile.constellations >> i) & 1u, 1);
  }
  append(RATE_MEAS_KEY, 4);
  append(gpsProfile.measurementMs, 2);
  append(RATE_NAV_KEY, 4);
  append(gpsProfile.navRatio, 2);
  gpsSendMessage(0x068a, sizeof(payload), payload);
}

// Runs only while the UBX link is active and the UART is ready to transmit.
static bool gpsRestoreProfile(uint32_t now)
{
  if (gpsProfileStage == ProfileStage::Unloaded) {
    if (!sdMounted()) return false;
    for (int i = 0; i < 2; ++i) {
      GpsProfile candidate{};
      if (gpsReadProfile(i, candidate) &&
          (gpsProfileSlot < 0 || int32_t(candidate.generation - gpsProfile.generation) > 0)) {
        gpsProfile = candidate;
        gpsProfileSlot = i;
      }
    }
    gpsProfileStage = gpsProfileSlot >= 0 ? ProfileStage::Reading : ProfileStage::Done;
    gpsProfileStatus = gpsProfileSlot >= 0 ? "Restoring saved profile" : "No saved GPS profile";
    gpsProfileTick = now;
    settings.polled = false;
  }
  if (gpsProfileStage == ProfileStage::Done) return false;

  if (gpsProfileStage == ProfileStage::Baud) {
    const auto* result = gpsBaudStatus();
    if (strcmp(result, "pending") == 0) return false;
    gpsProfileStatus = strcmp(result, "fallback verified") == 0 ? "Saved baud failed, using 115200" :
                       strcmp(result, "verified") != 0 ? "Saved baud not verified" :
                       gpsProfileNavVerified ? "Saved profile restored" : "Saved navigation settings unverified";
    gpsProfileStage = ProfileStage::Done;
    settings.receivedCount = 0;
    settings.polled = false;
    return false;
  }

  const auto& active = settings.snapshot;
  const bool readback = settings.receivedCount && now - settings.receivedTick <= SETTINGS_EXPIRY_TICKS;
  const bool matches = readback && active.constellations == gpsProfile.constellations &&
                       active.measurementMs == gpsProfile.measurementMs &&
                       active.navRatio == gpsProfile.navRatio;
  const bool expired = now - gpsProfileTick >= SETTINGS_VERIFY_TICKS;
  if (!matches && gpsProfileStage == ProfileStage::Reading && readback && !expired) {
    gpsWriteProfileNavigation();
    gpsProfileStage = ProfileStage::Applying;
    gpsProfileTick = now;
    settings.polled = false;
    return true;
  }
  if (!matches && !expired) return false;

  gpsProfileNavVerified = matches;
  if (readback && gpsProfile.baud && active.baud != gpsProfile.baud &&
      gpsRequestBaud(gpsProfile.baud)) {
    gpsProfileStage = ProfileStage::Baud;
    return true;
  } else {
    gpsProfileStatus = matches && (!gpsProfile.baud || active.baud == gpsProfile.baud)
        ? "Saved profile restored" : "Saved profile not fully verified";
    gpsProfileStage = ProfileStage::Done;
  }
  return false;
}

const char* gpsUbxProfileStatus()
{
  return gpsProfileStatus;
}

GpsUbxSettings gpsUbxGetSettings()
{
  const auto now = get_tmr10ms();
  settings.interested = true;
  settings.interestTick = now;
  auto result = settings.snapshot;
  result.pending = settings.stage != SettingsStage::Idle || gpsProfileRestoring();
  result.profileStatus = gpsProfileStatus;
  result.savedBaud = gpsProfile.baud;
  result.fresh = gpsGetProtocol() == GPS_PROTOCOL_UBX && settings.receivedCount &&
                 now - settings.receivedTick <= SETTINGS_EXPIRY_TICKS &&
                 settings.stage != SettingsStage::Baud &&
                 strcmp(gpsBaudStatus(), "pending") != 0;
  if (result.pending)
    result.status = "Applying";
  else if (!result.status)
    result.status = result.fresh ? "Receiver readback" : "Reading receiver";
  return result;
}

bool gpsUbxRequestSetting(const char* name, uint32_t value)
{
  if (gpsGetProtocol() != GPS_PROTOCOL_UBX || settings.stage != SettingsStage::Idle ||
      gpsProfileRestoring() || strcmp(gpsBaudStatus(), "pending") == 0)
    return false;

  size_t constellation = 0;
  while (constellation < NUM_CONSTELLATIONS &&
         strcmp(name, gpsUbxConstellationNames[constellation]) != 0)
    ++constellation;
  const bool baud = strcmp(name, "baud") == 0;
  const bool rate = strcmp(name, "rate") == 0;
  if (baud) {
    if (!gpsRequestBaud(value)) return false;
  } else if (rate) {
    if (!gpsUbxRateIntervalMs(value)) return false;
  } else if (constellation == NUM_CONSTELLATIONS || value > 1) {
    return false;
  }

  settings.snapshot.requested = baud ? "baud" :
                                 rate ? "rate" : gpsUbxConstellationNames[constellation];
  settings.snapshot.requestedValue = value;
  settings.snapshot.status = nullptr;
  settings.constellation = constellation;
  settings.requestTick = get_tmr10ms();
  settings.stage = baud ? SettingsStage::Baud : SettingsStage::Queued;
  return true;
}

static void gpsUbxPollSettings()
{
  uint8_t payload[4 + 4 * (NUM_CONSTELLATIONS + 3)]{};
  size_t offset = 4; // Version 0 and RAM layer (0) for VALGET.
  const auto append = [&](uint32_t key) {
    for (unsigned shift = 0; shift < 32; shift += 8)
      payload[offset++] = uint8_t(key >> shift);
  };
  for (auto key : gpsUbxConstellationKeys) append(key);
  append(RATE_MEAS_KEY);
  append(RATE_NAV_KEY);
  append(UART1_BAUD_KEY);
  gpsSendMessage(0x068b, sizeof(payload), payload);
}

static void gpsUbxReadSettings(const uint8_t* payload, uint16_t length)
{
  if (length < 4 || payload[0] != 1 || payload[1] != 0) return;
  uint16_t mask = 0;
  uint8_t constellations = 0;
  uint32_t baud = 0;
  uint16_t measurementMs = 0, navRatio = 0;
  size_t pos = 4;
  while (pos + 4 <= length) {
    const uint32_t key = ubxReadU4(payload + pos);
    pos += 4;
    const uint8_t type = key >> 28;
    const size_t size = type == 1 ? 1 : type == 3 ? 2 : type == 4 ? 4 : 0;
    if (!size || pos + size > length) return;
    switch (key) {
      case UART1_BAUD_KEY:
        baud = ubxReadU4(payload + pos);
        mask |= 1u << NUM_CONSTELLATIONS;
        break;
      case RATE_MEAS_KEY:
        measurementMs = payload[pos] | (payload[pos + 1] << 8);
        mask |= 2u << NUM_CONSTELLATIONS;
        break;
      case RATE_NAV_KEY:
        navRatio = payload[pos] | (payload[pos + 1] << 8);
        mask |= 4u << NUM_CONSTELLATIONS;
        break;
      default:
        for (size_t i = 0; i < NUM_CONSTELLATIONS; ++i) {
          if (key != gpsUbxConstellationKeys[i]) continue;
          mask |= 1u << i;
          if (payload[pos]) constellations |= 1u << i;
          break;
        }
        break;
    }
    pos += size;
  }
  if (pos != length) return;
  if (baud) gpsData.ubxUartBaud = baud; // Also handles the baud handshake's single-key reply.
  if (mask != (1u << (NUM_CONSTELLATIONS + 3)) - 1 || !baud || !measurementMs || !navRatio)
    return;

  settings.snapshot.baud = baud;
  settings.snapshot.measurementMs = measurementMs;
  settings.snapshot.navRatio = navRatio;
  settings.snapshot.constellations = constellations;
  settings.receivedTick = get_tmr10ms();
  ++settings.receivedCount;
}

static void gpsUbxSettingsWakeup(uint32_t now)
{
  if (gpsRestoreProfile(now)) return;
  auto& display = settings.snapshot;
  if (settings.stage == SettingsStage::Baud) {
    const auto* result = gpsBaudStatus();
    if (strcmp(result, "pending") == 0) return;
    if (strcmp(result, "verified") == 0) {
      display.status = gpsSaveAppliedSetting(now) ? "Applied and saved" : "Applied, SD save failed";
    } else {
      display.status = strcmp(result, "fallback verified") == 0
          ? "Fallback to 115200 verified" : "Baud change unverified";
    }
    settings.stage = SettingsStage::Idle;
    settings.receivedCount = 0;
    settings.polled = false;
  } else if (settings.stage != SettingsStage::Idle &&
             now - settings.requestTick >= SETTINGS_VERIFY_TICKS) {
    display.status = "Not verified";
    settings.stage = SettingsStage::Idle;
  }

  if (settings.stage == SettingsStage::Queued) {
    const bool sent = settings.constellation < NUM_CONSTELLATIONS
        ? gpsUbxSetConstellation(gpsUbxConstellationKeys[settings.constellation],
                                 display.requestedValue != 0)
        : gpsUbxSetRate(display.requestedValue);
    if (sent) {
      settings.stage = SettingsStage::Verifying;
      settings.requestCount = settings.receivedCount;
      settings.requestPvtCount = gpsData.ubxPvtCount;
      settings.polled = false;
    }
    return;
  }

  if (settings.stage == SettingsStage::Verifying &&
      settings.receivedCount != settings.requestCount) {
    bool applied;
    if (settings.constellation < NUM_CONSTELLATIONS) {
      applied = ((display.constellations >> settings.constellation) & 1u) ==
                 display.requestedValue;
    } else {
      const auto interval = gpsUbxRateIntervalMs(display.requestedValue);
      applied = uint32_t(display.measurementMs) * display.navRatio == interval &&
                gpsData.ubxPvtCount - settings.requestPvtCount >= 3 &&
                gpsMeasuredPvtIntervalMs() == interval;
    }
    if (applied) {
      display.status = gpsSaveAppliedSetting(now) ? "Applied and saved" : "Applied, SD save failed";
      settings.stage = SettingsStage::Idle;
    }
  }

  const bool pending = settings.stage == SettingsStage::Verifying || gpsProfileRestoring();
  if ((pending || (settings.interested && now - settings.interestTick < 500)) &&
      (!settings.polled || now - settings.pollTick >= (pending ? 50u : SETTINGS_REFRESH_TICKS))) {
    gpsUbxPollSettings();
    settings.pollTick = now;
    settings.polled = true;
  }
}
#endif

#if defined(GPS_RECEIVER_DIAGNOSTICS)
// NAV-SAT can exceed the generic UBX buffer. Stage one record at a time
// and publish the snapshot only after checking the complete frame.
static GpsNavSatSnapshot navSat;
static uint8_t navSatVersion;
static uint8_t navSatRecord[12];
static constexpr uint16_t NAV_SAT_HEADER_SIZE = 8;
static constexpr uint16_t MAX_UBX_PAYLOAD = NAV_SAT_HEADER_SIZE + 255 * sizeof(navSatRecord);

static void readNavSatByte(uint16_t position, uint8_t byte)
{
  if (position < 4) {
    navSat.towMs |= uint32_t(byte) << (8 * position);
  } else if (position == 4) {
    navSatVersion = byte;
  } else if (position == 5) {
    navSat.reported = byte;
  } else if (position >= NAV_SAT_HEADER_SIZE) {
    const auto offset = position - NAV_SAT_HEADER_SIZE;
    const auto index = offset / sizeof(navSatRecord);
    const auto field = offset % sizeof(navSatRecord);
    if (index >= navSat.reported) return;
    navSatRecord[field] = byte;
    if (field != sizeof(navSatRecord) - 1) return;

    const auto* record = navSatRecord;
    const uint32_t flags = uint32_t(record[8]) | (uint32_t(record[9]) << 8) |
                           (uint32_t(record[10]) << 16) | (uint32_t(record[11]) << 24);
    if (record[2] > navSat.maxCn0) navSat.maxCn0 = record[2];
    if (flags & (1u << 3)) navSat.used++;
    if (index < GPS_NAV_SAT_CAPACITY) {
      navSat.satellites[index] = {
        record[0], record[1], record[2], int8_t(record[3]),
        int16_t(record[4] | (record[5] << 8)),
        int16_t(record[6] | (record[7] << 8)), flags,
      };
    }
  }
}

#else
// Skip oversized or unhandled messages without allocating a satellite snapshot.
static constexpr uint16_t MAX_UBX_PAYLOAD = 3068;
#endif

static uint8_t monVerLen = 0;
static char monVer[31];

static uint8_t ubxParserState;
static uint8_t configStep;
static bool probeSent;
static tmr10ms_t lastProbe;
#if defined(GPS_RECEIVER_DIAGNOSTICS)
static tmr10ms_t lastSatPoll;
static bool throttleGsv;
#endif

#if defined(GPS_RECEIVER_DIAGNOSTICS)
void gpsUbxResetParser()
{
  ubxParserState = 0;
}
#endif

void gpsUbxReset()
{
  ubxParserState = 0;
  configStep = 0;
  probeSent = false;
#if defined(GPS_RECEIVER_DIAGNOSTICS)
  throttleGsv = false;
  settings = {};
#endif
}

void gpsUbxWakeup(bool detecting)
{
  if (!gpsSerialDrv->sendByte || !gpsSerialDrv->sendBuffer) return;
  bool (*txCompleted)(void*) = gpsSerialDrv->txCompleted;
  if (txCompleted && !txCompleted(gpsSerialCtx)) return;

  const auto now = get_tmr10ms();
  if (!probeSent || (detecting && now - lastProbe >= 300)) {
    // Retry at the current baud if a NMEA stream has already established a lock.
    gpsSendMessage(0x0a04, 0, nullptr);  // UBX-MON-VER, read-only baud probe
    probeSent = true;
    lastProbe = now;
    return;
  }
  if (detecting) return;

#if defined(GPS_RECEIVER_DIAGNOSTICS)
  if (throttleGsv) {
    // On this M10, GSV groups every navigation epoch nearly fill the UART.
    // Reduce GSV to every fifth epoch in receiver RAM to leave room for NAV-SAT.
    if (gpsUbxSetU1(0x209100c5, 5)) throttleGsv = false; // CFG-MSGOUT-NMEA_ID_GSV_UART1
    return;
  }
#endif

  switch (configStep) {
    case 0:
    case 1: {
      ubxCfgMsg_t message{0x01, uint8_t(configStep == 0 ? 0x07 : 0x04), 1};
      gpsSendMessage(0x0601, sizeof(message), reinterpret_cast<uint8_t*>(&message));
      ++configStep;
      return;
    }
    case 2:
      ++configStep;
      break;
    default:
#if defined(GPS_RECEIVER_DIAGNOSTICS)
      // Retry missed responses more quickly, then resume normal polling.
      if (now - lastSatPoll < (gpsRfFresh() ? 300u : 100u)) {
        gpsUbxSettingsWakeup(now);
      } else {
        gpsSendMessage(0x0135, 0, nullptr);  // UBX-NAV-SAT, read-only
        lastSatPoll = now;
      }
#endif
      break;
  }
}

static void gpsProcessMessage(uint16_t msg_type, uint16_t msg_len,
                              uint8_t* payload)
{
  if (msg_type == 0x0107 && msg_len >= 92) {
    auto pvt = (ubxNavPvt_t*)payload;
    const auto now = get_tmr10ms();
    constexpr uint32_t GPS_WEEK_MS = 604800000;
    gpsData.ubxPvtIntervalMs = 0;
    if (gpsData.lastUbxPvtTick && uint32_t(now - gpsData.lastUbxPvtTick) <= 200 &&
        pvt->time < GPS_WEEK_MS && gpsData.ubxPvtTowMs < GPS_WEEK_MS) {
      gpsData.ubxPvtIntervalMs =
          (pvt->time + GPS_WEEK_MS - gpsData.ubxPvtTowMs) % GPS_WEEK_MS;
    }
    gpsData.lastUbxPvtTick = now;
    gpsData.ubxPvtTowMs = pvt->time;
    gpsData.ubxPvtCount++;
    gpsData.ubxFixType = pvt->fixType;
    gpsData.ubxFixFlags = pvt->flags;
    gpsData.ubxHAccMm = pvt->hAcc;
    gpsData.ubxVAccMm = pvt->vAcc;
    gpsData.ubxSAccMms = pvt->sAcc;
    gpsData.ubxPDop = pvt->pDOP;
    gpsData.fix = pvt->flags & 0x01;
    gpsData.numSat = pvt->numSV;
    gpsData.speed = pvt->gSpeed / 100;            // speed in 0.1m/s
    gpsData.groundCourse = pvt->headMot / 10000;  // degrees * 10
    if (gpsData.fix) {
      gpsData.longitude = pvt->lon / 10;   // degrees * 1.000.000
      gpsData.latitude = pvt->lat / 10;    // degrees * 1.000.000
      gpsData.altitude = pvt->hMSL / 100;  // altitude in 0.1m
    }

#if defined(RTCLOCK)
    // set RTC clock if needed
    if (g_eeGeneral.adjustRTC && (pvt->valid & 0x03) == 0x03) {
      rtcAdjust(pvt->year, pvt->month, pvt->day, pvt->hour, pvt->min, pvt->sec);
    }
#endif
  }

  if (msg_type == 0x0104 && msg_len >= sizeof(ubxNavDop_t)) {
    auto dop = (ubxNavDop_t*)payload;
    gpsData.hdop = dop->hdop;
    gpsData.lastHdopTick = get_tmr10ms();
  }
}

bool gpsNewFrameUBX(uint8_t c)
{
  auto& state = ubxParserState;
  const auto BUFFER_SIZE = 100u;
  static uint16_t msg_type;
  static uint16_t msg_len;
  static uint16_t msg_pos;
  static uint8_t buf[BUFFER_SIZE];
#if defined(GPS_RECEIVER_DIAGNOSTICS)
  static bool streamSat = false;
#else
  constexpr bool streamSat = false;
#endif
  static bool streamVersion = false;
  static uint8_t ck_a;
  static uint8_t ck_b;

  bool result = false;

  switch (state) {
    case 0:  // Search Sync Char 1
      if (c == 0xb5) {
        state = 1;
      }
      break;
    case 1:  // Search Sync Char 2
      if (c == 0x62) {
        state = 2;
      } else {
        state = (c == 0xb5) ? 1 : 0;
      }
      break;
    case 2:  // Get message class
      ck_b = ck_a = c;
      msg_type = c << 8;
      state = 3;
      break;
    case 3:  // Get message id
      ck_b += (ck_a += c);
      msg_type |= c;
      state = 4;
      break;
    case 4:  // Get length 1
      ck_b += (ck_a += c);
      msg_len = c;
      state = 5;
      break;
    case 5:  // Get length 2
      ck_b += (ck_a += c);
      msg_len |= c << 8;
      // A corrupted length must not consume seconds of the stream before resync.
      if (msg_len > MAX_UBX_PAYLOAD) {
        gpsData.errorCount++;
        state = 0;
        break;
      }
      msg_pos = 0;
      streamVersion = msg_type == 0x0a04 && msg_len >= 30 && msg_len <= 1024;
#if defined(GPS_RECEIVER_DIAGNOSTICS)
      streamSat = msg_type == 0x0135 && msg_len >= NAV_SAT_HEADER_SIZE;
      if (streamSat) {
        navSat.towMs = 0;
        navSat.reported = navSat.used = navSat.maxCn0 = 0;
        navSatVersion = 0;
      }
#endif
      if (streamVersion) {
        monVerLen = 0;
      }
      if (msg_len == 0) {
        state = 7;
        break;
      }
      if (!streamSat && !streamVersion &&
          ((msg_type != 0x0107 && msg_type != 0x0104 &&
            msg_type != 0x0500 && msg_type != 0x0501
#if defined(GPS_RECEIVER_DIAGNOSTICS)
            && msg_type != 0x068b
#endif
            ) || msg_len > BUFFER_SIZE)) {
        state = 9;
        break;
      }
      state = 6;
      break;
    case 6:  // Get payload
      ck_b += (ck_a += c);
#if defined(GPS_RECEIVER_DIAGNOSTICS)
      if (streamSat) {
        readNavSatByte(msg_pos, c);
      } else
#endif
      if (streamVersion && msg_pos < 30) {
        monVer[msg_pos] = c;
        monVerLen = msg_pos + 1;
      } else if (!streamVersion) {
        buf[msg_pos] = c;
      }
      msg_pos++;
      if (msg_pos >= msg_len) {
        state = 7;
      }
      break;
    case 7:  // Get checksum 1
      if (c == ck_a) {
        state = 8;
      } else {
        gpsData.errorCount++;
        state = 0;
      }
      break;
    case 8:  // Get checksum 2, end of frame
      if (c == ck_b) {
#if defined(GPS_RECEIVER_DIAGNOSTICS)
        if (msg_type == 0x0135) {
          if (!streamSat || navSatVersion != 1 ||
              msg_len != NAV_SAT_HEADER_SIZE + navSat.reported * sizeof(navSatRecord)) {
            gpsData.errorCount++;
            state = 0;
            break;
          }
          navSat.tick = get_tmr10ms();
          gpsPublishNavSat(navSat);
        } else
#endif
        if (streamVersion) {
          for (int i = 0; i < monVerLen && i < 30; i++)
            gpsData.ubxVersion[i] = monVer[i];
          gpsData.ubxVersion[monVerLen < 30 ? monVerLen : 30] = 0;
#if defined(GPS_RECEIVER_DIAGNOSTICS)
          throttleGsv = strncmp(gpsData.ubxVersion, "ROM SPG 5.10", 12) == 0;
#endif
#if defined(GPS_RECEIVER_DIAGNOSTICS)
        } else if (msg_type == 0x068b) {
          gpsUbxReadSettings(buf, msg_len);
#endif
        } else if ((msg_type == 0x0500 || msg_type == 0x0501) && msg_len == 2) {
          gpsData.ubxAckType = msg_type == 0x0501 ? 1 : 0;
          gpsData.ubxAckClass = buf[0];
          gpsData.ubxAckId = buf[1];
          gpsData.ubxAckCount++;
        } else {
          gpsProcessMessage(msg_type, msg_len, buf);
        }
        gpsData.packetCount++;
        result = true;
      } else {
        gpsData.errorCount++;
      }
      state = 0;
      break;
    case 9:  // Discard message
      ck_b += (ck_a += c);
      msg_pos++;
      if (msg_pos >= msg_len) state = 10;
      break;
    case 10:  // Get checksum 1 of discarded message
      if (c == ck_a) {
        state = 11;
      } else {
        gpsData.errorCount++;
        state = 0;
      }
      break;
    case 11:  // Get checksum 2 of discarded message
      if (c == ck_b
#if defined(GPS_RECEIVER_DIAGNOSTICS)
          && msg_type != 0x0135
#endif
      ) {
        // We have a valid UBX message
        gpsData.packetCount++;
        result = true;
      } else {
        gpsData.errorCount++;
      }
      state = 0;
      break;
  }

  return result;
}
