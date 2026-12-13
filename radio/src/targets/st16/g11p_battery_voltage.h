#pragma once
#include <stdint.h>

namespace g11p_battery_voltage {
// Unit-specific, one-point reference: raw ADC 3737 = 8.31 V.
// Both modes use unshifted ADC counts. Runtime supplies FILTERED raw counts.
// This is voltage calibration, not SOC or a charge-termination decision.
constexpr unsigned referenceRaw = 3737u;
constexpr unsigned referenceCV = 831u;
inline uint16_t fromRaw(uint32_t raw, int8_t trim = 0)
{
  if (raw == 0 || raw >= 4095) return 0;
  // Saved manual trim remains per mille about the new base. At zero this is
  // the nearest-centivolt formula, including the original low bit.
  constexpr uint32_t denominator = referenceRaw * 1000u;
  const uint32_t numerator = raw * referenceCV * unsigned(1000 + int(trim));
  return uint16_t((numerator + denominator / 2u) / denominator);
}
static_assert(uint64_t(4094u) * referenceCV * 1127u + referenceRaw * 500u
                  <= UINT32_MAX, "voltage numerator must fit in 32 bits");
} // namespace g11p_battery_voltage
