/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "rt_boot.h"

#include "rtif/rt/rtif_rt_store.h"

#define ATTEMPTS_WITHOUT_RF 3
#define ATTEMPTS 6

uint32_t rtBoot(uint32_t ctrlsts)
{
  RtNoInitBoot& boot = rtNoInit.boot;
  uint32_t cause = 0;
  if (boot.resetCause.valid()) {  // a loader has cleared the flags
    cause = boot.resetCause.value;
  } else {
    if (ctrlsts & CTRLSTS_POWER_ON) cause |= RESET_POWER_ON;
    if (ctrlsts & CTRLSTS_WATCHDOG) cause |= RESET_WATCHDOG;
    if (ctrlsts & CTRLSTS_SOFTWARE) cause |= RESET_SOFTWARE;
    if (ctrlsts & CTRLSTS_PIN) cause |= RESET_PIN;
  }
  boot.resetCause = {};  // it belongs to this start only
  if (cause & RESET_POWER_ON) {
    boot = {};
    rtNoInit.magic = 0;  // also if a reset comes before rtStorageLoad()
  }
  // No flag at all: not known, so no start with RF from the RAM. The boot guard
  // goes on counting, because this can be a reset after a fault, too.
  if (!cause) cause = RESET_POWER_ON;

  // Boot guard. The RT sets the number to 0 after it has run for 5 s.
  const uint32_t attempts = boot.bootAttempts.get() + 1;
  boot.bootAttempts.set(attempts);
  if (attempts >= ATTEMPTS ||
      (attempts >= ATTEMPTS_WITHOUT_RF && !boot.rfPins.get()))
    boot.ignoreNvm.set(1);
  if (attempts >= ATTEMPTS) boot.rfPins.set(0);
  return cause;
}

static uint8_t resetCause;
void rtSetResetCause(uint32_t cause) { resetCause = cause; }
uint8_t rtResetCause() { return resetCause; }
