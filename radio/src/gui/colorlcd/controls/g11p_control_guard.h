// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <stdint.h>

namespace g11p_control {

// Only consecutive observations count. The UI can pause, e.g. while POWER
// is held. Time spent without observations is not proof of stability.
struct Stable {
  bool update(uint32_t now, bool ok, uint32_t duration)
  {
    if (!active || now - previous > 60) since = now;
    previous = now;
    active = ok;
    return ok && now - since >= duration;
  }
  uint32_t since = 0, previous = 0;
  bool active = false;
};

constexpr uint32_t stableMs = 300;

} // namespace g11p_control
