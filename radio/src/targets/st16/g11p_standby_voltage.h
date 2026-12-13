#pragma once
#include <stdint.h>
#include "g11p_battery_voltage.h"

namespace g11p_standby_voltage {
// Display-only calibration from a single USB-standby measurement:
// ADC 3737, multimeter 8.31 V. Assumes gain error and zero offset;
// one point does NOT establish accuracy over the range or on another radio.
// Never use this helper for charge eligibility, GPIO control or termination.
constexpr unsigned referenceRaw = g11p_battery_voltage::referenceRaw;
constexpr unsigned referenceCV = g11p_battery_voltage::referenceCV;
inline unsigned calibrate(uint16_t raw, unsigned baselineCV)
{
  // Retain the existing gauge's freshness/plausibility gate unchanged.
  if (!baselineCV || raw == 0 || raw >= 4095) return 0;
  // Raw is unshifted; preserve its low bit. Round to the nearest centivolt.
  return g11p_battery_voltage::fromRaw(raw);
}
} // namespace g11p_standby_voltage
