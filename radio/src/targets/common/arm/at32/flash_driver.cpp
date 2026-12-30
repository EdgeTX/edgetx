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

// Internal flash driver for the AT32F403A (flash bank 1, up to 512 KB):
// 2 KB sectors, sector erase, 32-bit word programming. Interrupts stay
// enabled: erase/program do not stall fetches from other sectors
// (measured: sector erase 19-23 ms, word program 7.5 us).

#include "at32_cmsis.h"

#include "flash_driver.h"
#include "targets/common/arm/stm32/delays_driver.h"
#include "hal.h"

#include <string.h>

#define FLASH_SIZE_REG    0x1FFFF7E0UL  // flash size in KB (16 bits)
#define FLASH_SECTOR_SIZE 2048UL
#define FLASH_BANK1_SIZE  (FLASH_BANK1_END_ADDR - FLASH_BANK1_START_ADDR + 1)

#define FLASH_ERRORS (FLASH_PRGMERR_FLAG | FLASH_EPPERR_FLAG)

// Data sheet: at most 500 ms for a sector erase, 200 us for a word
#define FLASH_TIMEOUT_US 600000UL

static uint32_t at32_flash_get_size_kb()
{
  return *(const uint16_t*)FLASH_SIZE_REG;
}

static uint32_t at32_flash_get_sector(uint32_t address)
{
  return (address - FLASH_BANK1_START_ADDR) / FLASH_SECTOR_SIZE;
}

static uint32_t at32_flash_get_sector_size(uint32_t sector)
{
  (void)sector;
  return FLASH_SECTOR_SIZE;
}

// Erase/program may touch only [FLASH_WRITE_MIN, FLASH_WRITE_END): both
// required from the build (no defaults, so a forgotten bound cannot leave the
// bootloader or the data pages above the writable range open).
#if !defined(FLASH_WRITE_MIN)
#error "FLASH_WRITE_MIN: lowest writable flash address (board/build)"
#endif
#if !defined(FLASH_WRITE_END)
#error "FLASH_WRITE_END: end of the writable flash range, exclusive (board/build)"
#endif
static_assert(FLASH_WRITE_MIN >= FLASH_BANK1_START_ADDR, "FLASH_WRITE_MIN");
static_assert(FLASH_WRITE_MIN < FLASH_WRITE_END, "FLASH_WRITE_END");
static_assert(FLASH_WRITE_END <= FLASH_BANK1_START_ADDR + FLASH_BANK1_SIZE,
              "FLASH_WRITE_END");  // bank 2: not used

static bool _writable(uint32_t address, uint32_t len)
{
  return address >= FLASH_WRITE_MIN && address < FLASH_WRITE_END &&
         len <= FLASH_WRITE_END - address;
}

// false: still locked (a wrong key sequence locks until the next reset), so
// erase/program would be ignored and look successful
static bool _unlock()
{
  if (FLASH->ctrl_bit.oplk) {
    FLASH->unlock = FLASH_UNLOCK_KEY1;
    FLASH->unlock = FLASH_UNLOCK_KEY2;
  }
  FLASH->sts = FLASH_ODF_FLAG | FLASH_ERRORS;  // rc_w1
  return !(FLASH->ctrl_bit.oplk);
}

static void _lock() { FLASH->ctrl_bit.oplk = TRUE; }

// true: operation done without error. A late operation is a failure, but
// it is waited for: the mode bits and OPLK must not change while busy
// (the controller always finishes; a stuck OBF hangs the caller, the WDT
// is fed elsewhere and does not catch it).
static bool _wait_done()
{
  uint32_t start = ticksNow();
  bool late = false;
  while (FLASH->sts & FLASH_OBF_FLAG) {
    if (ticksNow() - start > FLASH_TIMEOUT_US * (CPU_FREQ / 1000000))
      late = true;
  }
  uint32_t sts = FLASH->sts;
  FLASH->sts = FLASH_ODF_FLAG | FLASH_ERRORS;
  return !late && !(sts & FLASH_ERRORS);
}

static int at32_flash_erase_sector(uint32_t address)
{
  if (address & (FLASH_SECTOR_SIZE - 1) ||
      !_writable(address, FLASH_SECTOR_SIZE))
    return -1;
  if (!_unlock()) return -1;

  FLASH->ctrl_bit.secers = TRUE;
  FLASH->addr = address;
  FLASH->ctrl_bit.erstr = TRUE;
  bool ok = _wait_done();
  FLASH->ctrl_bit.secers = FALSE;
  _lock();

  return ok ? 0 : -1;
}

static int at32_flash_program(uint32_t address, void* data, uint32_t len)
{
  if ((address | len) & 3 || !_writable(address, len)) return -1;
  if (!_unlock()) return -1;

  const uint8_t* src = (const uint8_t*)data;
  int ret = 0;

  FLASH->ctrl_bit.fprgm = TRUE;
  for (uint32_t i = 0; i < len; i += 4) {
    uint32_t w;
    memcpy(&w, src + i, 4);  // the caller's buffer may be unaligned
    *(volatile uint32_t*)(address + i) = w;
    if (!_wait_done()) {
      ret = -1;
      break;
    }
  }
  FLASH->ctrl_bit.fprgm = FALSE;
  _lock();

  return ret;
}

static int at32_flash_read(uint32_t address, void* data, uint32_t len)
{
  memcpy(data, (void*)address, len);
  return 0;
}

const etx_flash_driver_t at32_flash_driver = {
  .get_size_kb = at32_flash_get_size_kb,
  .get_sector = at32_flash_get_sector,
  .get_sector_size = at32_flash_get_sector_size,
  .erase_sector = at32_flash_erase_sector,
  .program = at32_flash_program,
  .read = at32_flash_read,
};
