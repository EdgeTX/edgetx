#pragma once
// Standby feedback state machine; the caller handles GPIO and timing.
// JP 2.3.1 / board 1 / class 0. Both stock timer reads use the same tick here.
static_assert(sizeof(unsigned) == 4, "JP uses a 32-bit tick");
namespace g11p_dev {
enum class Phase { initial, await_high, interval, await_low, retry };
enum class Event { none, high_observed_in_stock, low_observed_in_stock };
struct Feedback {
  Phase phase = Phase::initial;
  unsigned stamp = 0;
  Event step(unsigned tick, bool vbus, bool chrg, bool shutdown_mode) {
    if (!vbus) {
      if (phase != Phase::initial) { phase = Phase::initial; stamp = tick; }
      return Event::none;
    }
    if (shutdown_mode) return Event::none; // separate shutdown handler in stock
    // Thumb code compares stamp - (tick >= stamp) - tick as unsigned.
    // Keeping that expression preserves its one-tick wrap boundary.
    const unsigned remaining = stamp - unsigned(tick >= stamp) - tick;
    switch (phase) {
      case Phase::initial:
        if (remaining >= -500u) break;
        phase = Phase::await_high; stamp = tick;
        return Event::high_observed_in_stock;
      case Phase::await_high:
        if (chrg) { phase = Phase::interval; stamp = tick; }
        break;
      case Phase::interval:
        if (remaining > -10001u) break;
        phase = Phase::await_low; stamp = tick;
        return Event::low_observed_in_stock;
      case Phase::await_low:
        if (chrg) stamp = tick;
        else if (remaining <= -201u) { phase = Phase::retry; stamp = tick; }
        break;
      case Phase::retry:
        if (remaining > -111u) break;
        phase = Phase::await_high; stamp = tick;
        return Event::high_observed_in_stock;
    }
    return Event::none;
  }
};
} // namespace g11p_dev
