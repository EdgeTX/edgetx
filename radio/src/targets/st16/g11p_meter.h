#pragma once
#include <stdint.h>

// Display only. Never use a percentage to decide charger or alarm state.
namespace g11p_meter {
constexpr int lowCV = 700, highCV = 840;  // 2S display scale, 4.20 V per cell.

// Battery calibration returns centivolts. Round in signed arithmetic before
// narrowing. No post-calibration voltage offset is applied.
inline int percent(int cv, int low = lowCV, int high = highCV)
{
  if (cv < 600 || cv > 860 || low < 0 || high <= low || high > 1600) return -1;
  if (cv <= low) return 0;
  if (cv >= high) return 100;
  return ((cv - low) * 100 + (high - low) / 2) / (high - low);
}

struct Display {
  int lastCV = 0;
  int update(int cv, int low = lowCV, int high = highCV)
  {
    const int next = percent(cv, low, high);
    if (next < 0) {
      lastCV = 0;
      return -1;
    }
    // JP changes on >=14 mV; the smallest representable step meeting that
    // threshold is 2 cV. Always show a first reading and endpoint changes.
    if (cv - lastCV < 2 && lastCV - cv < 2) {
      const int prev = percent(lastCV, low, high);
      if (prev > 0 && prev < 100 && next > 0 && next < 100) return prev;
    }
    lastCV = cv;
    return next;
  }
};

// The original 1 s / 8-sample voltage path also feeds the low-voltage alarm.
// Keep its exact rounding for valid data. Do not mix failed reads (zero)
// into the mean, or let a stale voltage suppress the alarm indefinitely.
struct Voltage {
  uint32_t sum = 0;
  uint8_t count = 0;
  bool missed = false;
  uint8_t update(uint16_t cv, uint8_t previous)
  {
    if (!cv) {
      if (missed) {
        sum = count = 0;
        return 0;
      }
      missed = true;
      return previous;
    }
    missed = false;
    if (!previous) {
      sum = count = 0;
      return (cv + 5) / 10;
    }
    sum += cv;
    if (++count < 8) return previous;
    const uint8_t result = (sum + 40) / 80;
    sum = count = 0;
    return result;
  }
};

// One shared byte for the status bar and the HID report. Neither consumer
// can represent unknown numerically: use empty, never a wrapped high value.
uint8_t runtimePercent();
} // namespace g11p_meter
