#pragma once
#include "g11p_passive_diag.h"

namespace g11p_charge {
// Single decision source: the displayed Trace also owns the sequence that drives
// PH7. Pin supplies write(bool); this header has no HAL or hardware dependencies.
// This restores the stock feedback sequence, NOT complete stock lifecycle:
// Trace retains input qualification, 250 ms/duplicate-clock guards and no rearm.
// There is no session/high-duration cap: stock awaits PD4 HIGH indefinitely.
// LOW is a GPIO command, not proof of zero battery current. These software
// guards cannot operate while execution is blocked; no hardware cutoff or
// electrical charge-termination capability is claimed.
template<class Pin> struct Control {
  g11p_passive::Trace trace{};
  bool outputHigh=false;
  unsigned highWrites=0, lowWrites=0;

  void enter(unsigned now) {
    *this = Control{};
    write(false);
    trace.enter(now);
  }
  void leave(unsigned now, g11p_passive::Reason why) {
    // Also command LOW before admission and on repeated shutdown requests.
    // Trace preserves the first stop reason/sample if already inactive.
    write(false);
    trace.leave(now, why);
  }
  void poll(unsigned now, g11p_passive::Sample sample) {
    const auto before=trace.seq.phase;
    trace.poll(now, sample);
    if (!trace.active) {
      if (outputHigh) write(false);
      return;
    }
    using g11p_dev::Phase;
    const auto after=trace.seq.phase;
    // Feedback changes at most one phase per poll. These are precisely its
    // two HIGH-emitting edges and its one LOW-emitting edge.
    if ((before==Phase::initial || before==Phase::retry) &&
        after==Phase::await_high) write(true);
    else if (before==Phase::interval && after==Phase::await_low) write(false);
  }
 private:
  void write(bool high) {
    Pin::write(high);
    outputHigh=high;
    if (high) ++highWrites; else ++lowWrites;
  }
};
} // namespace g11p_charge
