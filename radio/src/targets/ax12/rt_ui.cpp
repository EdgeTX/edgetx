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

#include "rt_ui.h"

#include "boot_frames.h"
#include "hal/adc_driver.h"
#include "os/time.h"
#include "rt_diag.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"

// Of 0-4095. The bootloader waits for a firmware from 650 on.
static constexpr uint16_t STICK_UP = 750;

// In the link task, whose next frame waits for the end of this one. A request
// that comes while something is sent is dropped, the app repeats it.
static void answer(void* port, BootRequest request, uint16_t offset)
{
  static uint8_t frame[BOOT_MAX_ANSWER];  // is sent from here
  const etx_serial_driver_t* uart = rtifLinkPort.uart;
  if (rtifRebooting || uiLink || !uart->txCompleted(port)) return;
  const uint32_t len = bootFrameAnswer(
      request, offset, (const uint8_t*)(uintptr_t)ORIGINAL_DATA, frame);
  if (len) uart->sendBuffer(port, frame, len);
}

void rtUiByte(void* port, uint8_t byte)
{
  uint16_t offset = 0;
  const BootRequest request = bootFrameByte(byte, offset);
  if (request == BOOT_NONE) return;
  if (request != BOOT_WRITE) {
    answer(port, request, offset);
    return;
  }
  rtDiag.matches = rtDiag.matches + 1;
  // During the wait for the reset another block starts nothing
  if (rtifRebooting || uiLink || getAnalogValue(LEFT_VERTICAL) <= STICK_UP)
    return;
  rtDiag.matchReboots = rtDiag.matchReboots + 1;
  rtDiag.matchWriting = rtStoreBusy();
  rtifReboot();
}

static void setMax(volatile uint32_t& max, uint32_t value)
{
  if (value > max) max = value;
}

void boardUiHeartbeat(uint32_t loopCounter)
{
  static bool hasLast;
  static uint32_t lastMs, lastCounter, changedMs;
  const uint32_t now = time_get_ms();
  if (hasLast) {
    setMax(rtDiag.heartbeatGapMs, now - lastMs);
    setMax(rtDiag.loopGapMs, now - changedMs);
  }
  if (!hasLast || loopCounter != lastCounter) changedMs = now;
  hasLast = true;
  lastMs = now;
  lastCounter = loopCounter;
}
