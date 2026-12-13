#pragma once

// Called only by the G11P application's FreeRTOS idle hook. CMSIS core
// definitions must already be included by the caller. Never select deep sleep,
// change clocks, suppress SysTick, mask interrupts or block an RTOS task here.
static inline void g11pIdleSleep()
{
  // Refuse inherited deep-sleep/sleep-on-exit configuration rather than
  // changing somebody else's power policy. Likewise never wait with an
  // exception active or interrupts masked. These are fail-open-to-spinning
  // guards, not a way to enter STOP/STANDBY.
  if ((SCB->SCR & (SCB_SCR_SLEEPDEEP_Msk | SCB_SCR_SLEEPONEXIT_Msk)) ||
      __get_IPSR() || __get_PRIMASK() || __get_BASEPRI() || __get_FAULTMASK()) {
    return;
  }
  __DSB();
  __WFI();
  __ISB();
}
