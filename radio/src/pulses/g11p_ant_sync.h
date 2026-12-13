/* G11P ANT sync scheduling; hardware/RTOS glue lives in afhds3.cpp. */
#pragma once

#include <stdint.h>

namespace g11p_ant {
// Stock task 0x4ab68 uses a 10-tick fallback; its OS tick is 1 ms.
constexpr uint16_t SyncFallbackUs = 10000;

// One demand, not an event queue. Task access is under AntGuard; the PA10 ISR
// runs at the syscall priority masked by that guard. EXTI is masked after the
// first edge and keeps later edges in its hardware pending latch until rearm.
struct Sync {
  volatile bool active = false;
  volatile bool pending = false;
  volatile bool irqArmed = false;
  bool rearm = false;
  bool retryNeeded = false;
  volatile uint8_t retries = 0;
  uint32_t generation = 0;
  uint32_t lastChannelsUs = 0;

  void stop()
  {
    active = false;
    pending = false;
    irqArmed = false;
    rearm = false;
    retryNeeded = false;
    retries = 0;
    ++generation;
  }

  void start(uint32_t now)
  {
    stop();
    lastChannelsUs = now - SyncFallbackUs;
    active = true;
    irqArmed = true;
  }

  bool edge()
  {
    if (!active) return false;
    const bool newDemand = !pending;
    pending = true;
    const bool wake = irqArmed;
    if (wake && newDemand) retries = 2;
    irqArmed = false;
    return wake;
  }

  bool due(uint32_t now) const
  {
    return active && (pending || uint32_t(now - lastChannelsUs) >= SyncFallbackUs);
  }

  // A genuinely due fallback slot displaced by control/busy DMA is a demand
  // too. Never refill an outstanding budget: a stuck UART gets only two tries.
  void defer(uint32_t now)
  {
    if (!due(now)) return;
    if (!pending) {
      pending = true;
      retries = 2;
    }
    retryNeeded = true;
  }

  // Called before encoding/submitting the live frame. Edges arriving during
  // submission remain latched in EXTI and are not cleared by the task.
  void consume()
  {
    if (pending) {
      pending = false;
      retryNeeded = false;
      retries = 0;
      rearm = !irqArmed; // software-only fallback demand did not mask PA10
    }
  }
};
// Independent bounded task demand for a budget-accepted control ACK. This is
// NOT a SYNC edge and does not arm EXTI or enter the physical-IRQ counters.
struct ControlWork {
  bool active = false, retryNeeded = false;
  uint8_t retries = 0;
  uint32_t generation = 0;
  void stop() { active = retryNeeded = false; retries = 0; ++generation; }
  void start() { stop(); active = true; retries = 2; }
};
} // namespace g11p_ant

#if defined(RADIO_G11P) && defined(AFHDS3) && !defined(SIMU) && !defined(BOOT)
namespace afhds3 {
// Only at the mixer wait boundary, outside its mutex and AntGuard. A serviced
// IRQ gets one blocking RTOS tick before rearm: a noisy input cannot spin the
// high-priority mixer indefinitely. No extra periodic polling is introduced.
void antSyncBeforeMixerWait();
}
#endif
