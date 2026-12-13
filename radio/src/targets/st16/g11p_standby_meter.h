#pragma once
#include "g11p_meter.h"
#include "g11p_passive_diag.h"

namespace g11p_meter {
// Display only. The existing standby loop publishes one regular ADC frame
// after polling the controller, even while the LCD is asleep. On a rising
// command that frame is already too late: use the preceding LOW window.
class StandbyMeter {
 public:
  void preview(int cv)
  {
    // Cold first render, before controller admission. No filter history from
    // this single reading should influence the first qualified measurement.
    shown = percent(cv);
  }

  void observe(const g11p_passive::Trace& trace, bool rising, int cv)
  {
    using g11p_dev::Phase;
    if (!trace.active || !trace.qualified) {
      *this = StandbyMeter{};
      return;
    }
    const uint32_t now = trace.last;
    // A normal cycle takes about 10.3 s. A stalled feedback input must not
    // leave an old percentage on screen indefinitely. UI expiry only.
    if (uint32_t(now - savedAt) > 15000 && trace.sawHigh && shown >= 0)
      shown = display.update(0);

    // Normal poll spacing is ~14 ms. Never bridge a missing or delayed frame.
    if (count && uint32_t(now - lastAt) > 60) count = 0;
    if (rising) {
      // Reject a lone spike without mixing samples from different phases.
      int middle = 0;
      if (count == 3) {
        const int lo = a < b ? a : b;
        const int hi = a > b ? a : b;
        middle = c < lo ? lo : (c > hi ? hi : c);
      }
      shown = display.update(middle);
      savedAt = lastAt;
      count = 0;
      return;
    }

    // await_low can still include the previous active phase. Only sample
    // during the initial delay or the final retry delay after feedback LOW.
    if ((trace.seq.phase != Phase::initial && trace.seq.phase != Phase::retry) ||
        percent(cv) < 0) {
      count = 0;
      return;
    }
    a = b;
    b = c;
    c = cv;
    if (count < 3) ++count;
    lastAt = now;
  }

  int value() const { return shown; }

 private:
  Display display;
  int shown = -1;
  uint32_t savedAt = 0, lastAt = 0;
  uint16_t a = 0, b = 0, c = 0;
  uint8_t count = 0;
};
} // namespace g11p_meter
