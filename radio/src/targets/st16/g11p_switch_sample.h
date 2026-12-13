// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <stdint.h>

// A rejected sample never changes last. Caller seeds it with MID because
// EdgeTX indexes three-entry mixer lookup tables with the returned position.
template <typename Pos>
inline bool g11pSwitchSample(bool sc, uint16_t raw, Pos up, Pos mid, Pos down,
                             Pos &last)
{
  const uint16_t high = sc ? 2758 : 2757;
  if (raw >= 3999 && raw <= 4095) last = mid;
  else if (raw >= 1986 && raw <= 2178) last = sc ? up : down;
  else if (raw >= high - 96 && raw <= high + 96) last = sc ? down : up;
  else return false;
  return true;
}

namespace g11p_switch {
// EdgeTX ADC slots, not STM32 channel numbers. The PA3 rocker and PC3_C
// switch are independent. Never substitute one when the other is invalid.
constexpr uint8_t tr4 = 8, sw2 = 12, sw3 = 13, sw4 = 14;

// Invalid readings preserve the last valid position for the mixer. Report
// them separately in Switches Test so they cannot be mistaken for centre.
template <typename Pos>
inline bool decode(uint8_t input, uint16_t raw, Pos up, Pos mid, Pos down,
                   Pos& last)
{
  // SW4 uses the SW3 ladder convention pending physical direction checks.
  if (input == sw2 || input == sw3 || input == sw4)
    return g11pSwitchSample(input != sw2, raw, up, mid, down, last);
  if (input != tr4) return false;
  if (raw >= 3999 && raw <= 4095) last = mid;
  else if (raw >= 1982 && raw <= 2174) last = up;
  else if (raw >= 2662 && raw <= 2854) last = down;
  else return false;
  return true;
}
} // namespace g11p_switch
