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

#pragma once

// A flash memory for tests: its content is a file, so it survives the end of
// the process. An operation takes time, and the calling task sleeps meanwhile.
// One operation can fail. Real flash can stall the processor during an
// operation, so the time says nothing about the radio.

#include "hal/flash_driver.h"

constexpr uint32_t FLASH_EMU_ERASE_SIZE = 2048;
constexpr uint32_t FLASH_EMU_PROGRAM_SIZE = 4;
constexpr int FLASH_EMU_POWER_OFF = 4;  // exit code of the process

struct FlashEmuConfig {
  enum Fault : uint8_t {
    NONE,
    ERROR,      // does nothing and returns an error
    WRONG_BIT,  // one bit is wrong in the flash, no error
    POWER_OFF,  // ends the process in the middle of the operation
    HANG,       // takes hangMs longer
  };
  const char* path;  // created if it does not exist. Null: no file
  uint32_t size;
  uint32_t eraseMs;    // for one sector
  uint32_t programMs;  // for one call
  Fault fault;
  uint32_t faultAt;  // number of the operation, 0 is the first
  uint32_t hangMs;
  uint32_t base;  // address of the first byte
};

void flashEmuOpen(const FlashEmuConfig& config);
// Changes the times and the fault. Counts the operations again.
void flashEmuConfigure(const FlashEmuConfig& config);
uint32_t flashEmuOperations();
// Called before each operation, may be null
extern void (*flashEmuHook)();

// Ends the test if something programs a unit that is not erased, or uses a
// wrong address or length
extern const etx_flash_driver_t flashEmu;
