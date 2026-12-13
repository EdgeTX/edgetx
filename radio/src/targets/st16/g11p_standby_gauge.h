#pragma once
#include <stdint.h>

struct StandbyGauge {
  unsigned centivolts; // zero = no fresh, plausible measurement
  int percent;         // -1 = outside the configured voltage scale
};

// ADC_INPUT_VBAT is PC1/LIBAT; PC0/2S_ADC is not part of this regular scan.
// Analog inputs are 12-bit; normal anaIn removes ANALOG_SCALE bits.
// Standby precedes settings loading; use the neutral factory conversion.
inline StandbyGauge g11pStandbyGauge(uint16_t raw, bool fresh, unsigned shift,
    unsigned divider, unsigned minCV, unsigned maxCV)
{
  if (!fresh || raw == 0 || raw >= 4095 || divider == 0 || shift >= 12 || minCV >= maxCV)
    return {0, -1};
  const unsigned cv = ((raw >> shift) * 1000u) / divider;
  // Suppress a floating/disconnected low-level input. Never infer cell count.
  if (cv < 200) return {0, -1};
  if (cv < minCV || cv > maxCV) return {cv, -1};
  const unsigned span = maxCV - minCV;
  return {cv, int(((cv - minCV) * 100u + span / 2) / span)};
}
