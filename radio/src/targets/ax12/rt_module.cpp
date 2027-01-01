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

#include "rt_module.h"

#include <string.h>

#include "crc.h"
#include "hal/module_port.h"
#include "myeeprom.h"
#include "pulses/modules_helpers.h"
#include "pulses/pulses.h"
#include "targets/common/arm/stm32/stm32_exti_driver.h"
#include "timers_driver.h"
#include "telemetry/crossfire.h"

// Only this keeps a model with modules in both bays without supply. The tests on
// a PC have another hal.h than the firmware.
#if !defined(MUTUALLY_EXCLUSIVE_MODULES)
#error "hal.h has to define MUTUALLY_EXCLUSIVE_MODULES"
#endif

volatile RtModuleDiag rtModuleDiag;

bool rtModuleMayOpen(uint8_t module)
{
  if (module == EXTERNAL_MODULE) {
    // The type alone is not enough: a trainer in the bay opens the same port
    if (!(isModuleCrossfire(module) || isModuleMultimodule(module)) ||
        !isExternalModuleAvailable(g_model.moduleData[module].type))
      return false;
    // The direction pin of the bay is an output of the internal module
    return !modulePortPowered(INTERNAL_MODULE);
  }
  if (!isModuleCrossfire(module)) return false;
  // If one push changes the types of both, the mixer starts the internal module
  // before it stops the bay
  pulsesStopModule(EXTERNAL_MODULE);
  return true;
}

// ---- To the module

constexpr uint8_t PARAMETER_READ_ID = 0x2C;
constexpr uint8_t PARAMETER_WRITE_ID = 0x2D;

// One complete frame as pulses/crossfire.cpp creates it: address, length of
// the rest, type, data, CRC. A module could find another frame inside of a
// wrong one, so all of it has to be right.
static bool isAllowed(const uint8_t* frame, uint32_t size)
{
  if (size < 4 || frame[1] != size - 2 ||
      (frame[0] != MODULE_ADDRESS && frame[0] != UART_SYNC) ||
      crc8(frame + 2, size - 3) != frame[size - 1])
    return false;
  switch (frame[2]) {
    case CHANNELS_ID:
      return size == 27;
    case PING_DEVICES_ID:
      return size == 6;
    case PARAMETER_READ_ID:
      return size == 8;
    case PARAMETER_WRITE_ID:
      return size >= 8;
    case COMMAND_ID:
      return size == 10 && frame[5] == SUBCOMMAND_CRSF &&
             frame[6] == COMMAND_MODEL_SELECT_ID;
    default:
      return false;
  }
}

static uint32_t lastChannelsUs;
static bool hasChannels;  // since restartGap()

static void restartGap()
{
  hasChannels = false;
  rtModuleDiag.gapUs = 0;
}

static void add(volatile uint32_t& counter) { counter = counter + 1; }

static void channelsSent()
{
  const uint32_t now = timersGetUsTick();
  const uint32_t gap = now - lastChannelsUs;
  if (hasChannels && gap > rtModuleDiag.gapUs) rtModuleDiag.gapUs = gap;
  lastChannelsUs = now;
  hasChannels = true;
}

bool rtModulePasses(const uint8_t* frame, uint32_t size)
{
  if (!isAllowed(frame, size)) {
    add(rtModuleDiag.dropped);
    return false;
  }
  if (frame[2] == CHANNELS_ID) {
    channelsSent();
  } else if (frame[2] == COMMAND_ID) {
    add(rtModuleDiag.modelIds);
    restartGap();
  }
  return true;
}

// Every frame has 16 channels, and up to 9 bytes more for some protocols
bool rtMultiPasses(const uint8_t* frame, uint32_t size)
{
  if (size < 27 || size > 36 || (frame[0] & 0xFC) != 0x54) {
    add(rtModuleDiag.dropped);
    return false;
  }
  channelsSent();
  return true;
}

// ---- From the module

// pulses/crossfire.cpp tells the end of a frame from the bay with a software
// interrupt, because on other boards the UART interrupts a critical section of
// FreeRTOS. Here it has priority 5 for both modules, which may call FreeRTOS. So
// the callback is called directly. It is not there yet, or not any more, when
// the port opens and closes.
static volatile stm32_exti_handler_t frameCallback;

void stm32_exti_enable(uint32_t, uint8_t, stm32_exti_handler_t callback)
{
  frameCallback = callback;
}

void stm32_exti_disable(uint32_t) { frameCallback = nullptr; }

void stm32_exti_trigger_swi(uint32_t)
{
  const stm32_exti_handler_t callback = frameCallback;
  if (callback) callback();
}

// The drivers count nothing, so this finds the frames once more, with the same
// rules: after an error it goes on with the next byte
constexpr uint32_t MAX_FRAME = 64;
static uint8_t rx[MAX_FRAME];
static uint32_t rxSize;

static void countFrame()
{
  add(rtModuleDiag.frames);
  if (rtModuleDiag.frames == 1) rtModuleDiag.firstFrameMs = timersGetMsTick();
}

// "MP", type, length of the data, data
static uint32_t takeMultiFrame()
{
  if (rx[0] != 'M') return 1;
  if (rxSize < 4) return 0;
  const uint32_t size = rx[3] + 4;
  if (rx[1] != 'P' || size > MAX_FRAME) return 1;
  if (rxSize < size) return 0;
  countFrame();
  return size;
}

// The bytes that are done, 0: the frame is not complete
static uint32_t takeFrame()
{
  if (isModuleMultimodule(EXTERNAL_MODULE)) return takeMultiFrame();
  if (rx[0] != RADIO_ADDRESS && rx[0] != UART_SYNC) return 1;
  if (rxSize < 2) return 0;
  const uint32_t size = rx[1] + 2;
  if (size < 5 || size > MAX_FRAME) return 1;
  if (rxSize < size) return 0;
  if (crc8(rx + 2, size - 3) != rx[size - 1]) {
    add(rtModuleDiag.crcErrors);
    return 1;
  }
  countFrame();
  // The highest one, so that a short connection is seen, too
  if (rx[2] == LINK_ID && size >= 7 && rx[5] > rtModuleDiag.uplinkMax)
    rtModuleDiag.uplinkMax = rx[5];
  return size;
}

void rtModuleReceived(const uint8_t* data, uint32_t size)
{
  while (size--) {
    rx[rxSize++] = *data++;
    while (rxSize) {
      const uint32_t done = takeFrame();
      if (!done) break;
      rxSize -= done;
      memmove(rx, rx + done, rxSize);
    }
  }
}

void rtModuleSupply(bool on)
{
  if (!on) return;
  restartGap();
  rxSize = 0;
  if (!rtModuleDiag.supplyMs) rtModuleDiag.supplyMs = timersGetMsTick();
}
