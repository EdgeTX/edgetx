/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

// Power handling common to all radios (firmware only)

#include "board.h"

#if defined(POWER_ON_BY_USB) && !defined(SIMU)

#include "debug.h"
#include "delays_driver.h"
#include "hal/abnormal_reboot.h"
#include "hal/pwr_driver.h"
#include "hal/usb_driver.h"
#include "hal/watchdog_driver.h"

__attribute__((weak)) void boardChargingStart() {}
__attribute__((weak)) void boardChargingUpdate() {}

void pwrChargingMode()
{
#if defined(DEBUG_SEGGER_RTT)
  // Started by the debugger, with the radio powered by the cable
  return;
#endif

  // Powered on by the cable: a power on reset (or a restart from
  // pwrOffToChargingMode()) with the cable plugged in and no press
  if (abnormalRebootGetCause() != ARC_None || !usbPlugged() || pwrPressed() ||
      pwrHoldSeen()) {
    return;
  }

  TRACE("charging mode");
  boardChargingStart();

  while (usbPlugged()) {
    // The watchdog still runs after a restart from pwrOffToChargingMode()
    WDG_RESET();
    if (pwrHoldActive()) {
      // Boot: pwrOnCheck() checks the press against the power on delay
      return;
    }
    boardChargingUpdate();
    delay_ms(10);
  }

  pwrOff();
  // Wait for the power to drain
  while (true) {
    WDG_RESET();
  }
}

void pwrOffToChargingMode()
{
  if (!usbPlugged()) return;

  // The press that switched the radio off would end the charging mode
  while (pwrPressed()) {
    WDG_RESET();
  }

  abnormalRebootSetCmd(REBOOT_CMD_CHARGING);
  NVIC_SystemReset();
}

#endif // POWER_ON_BY_USB
