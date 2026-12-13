// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "g11p_ant_telemetry.h"

namespace g11p_ant {
// No global RSSI or streaming flag: AUX/one-way traffic is not proof of RX.
// Local ticks are 10 ms. Only accepted fields refresh their own lifetime.
struct Display {
  Sensors data;
  uint32_t qualityAt = 0, rxAt = 0, bvdAt = 0;
  uint32_t receivedAt = 0;
  uint8_t slot = 0xff;
  bool armed = false, notified = false;

  void clear() { *this = Display{}; }
  void update(uint8_t current, bool valid, uint32_t now)
  {
    if (slot != current) { clear(); slot = current; }
    if (!valid) data = Sensors{};
    if (now - qualityAt >= 100) data.quality = -1;
    if (now - rxAt >= 100) data.rxMv = 0;
    if (now - bvdAt >= 100) { data.bvdCv = 0; data.bvdId = 0; }
  }
  void accept(const Sensors& values, uint32_t now)
  {
    if (values.quality >= 0) { qualityAt = now; data.quality = values.quality; }
    if (values.rxMv) { rxAt = now; data.rxMv = values.rxMv; }
    if (values.bvdCv) {
      bvdAt = now; data.bvdCv = values.bvdCv; data.bvdId = values.bvdId;
    }
    // Do not arm a loss warning on a lone packet or link-quality data alone.
    if (values.rxMv || values.bvdCv) {
      if (seenVoltage && now - receivedAt < 100) armed = true;
      seenVoltage = true;
      receivedAt = now;
    }
  }
  // Called by the UI once a second. +1=voltage data recovered, -1=stale.
  int notice(uint32_t now)
  {
    if (!armed) return 0;
    if (!notified && now - receivedAt >= 200) { notified = true; return -1; }
    if (notified && (data.rxMv || data.bvdCv)) { notified = false; return 1; }
    return 0;
  }
 private:
  bool seenVoltage = false;
};
} // namespace g11p_ant
