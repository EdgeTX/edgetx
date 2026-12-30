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

// Host test: the AT32 flash driver's write bound
// _writable() = [FLASH_WRITE_MIN, FLASH_WRITE_END), and erase/program refuse
// a request outside it before touching the controller. Inside, they change
// only what they were asked to: the test has memory at the addresses of the
// flash. Built by run.sh with the AX12 app bounds from
// targets/ax12/CMakeLists.txt.

#include "targets/common/arm/at32/flash_driver.cpp"

#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#include <algorithm>
#include <vector>

flash_type flashStub;

static uint32_t ms, readyMs;  // the controller is busy until readyMs
uint32_t ticksNow()
{
  if (++ms >= readyMs) flashStub.sts = FLASH_OBF_FLAG;
  return ms * (CPU_FREQ / 1000);
}

static int failures;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                           \
    }                                                       \
  } while (0)

static bool flashUntouched()
{
  static const flash_type zero = {};
  return memcmp(&flashStub, &zero, sizeof(zero)) == 0;
}

#define FLASH_WORDS (FLASH_BANK1_SIZE / 4)
static uint32_t* flash;

void flashStubUnlock(uint32_t key)
{
  if (flashStub.unlock.last == FLASH_UNLOCK_KEY1 && key == FLASH_UNLOCK_KEY2)
    flashStub.ctrl_bit.oplk = 0;
}

void flashStubErase()
{
  CHECK(!flashStub.ctrl_bit.oplk && !flashStub.ctrl_bit.usders);
  if (flashStub.ctrl_bit.bankers) std::fill_n(flash, FLASH_WORDS, 0xFFFFFFFF);
  if (flashStub.ctrl_bit.secers)
    std::fill_n(&flash[at32_flash_get_sector(flashStub.addr) *
                       FLASH_SECTOR_SIZE / 4],
                FLASH_SECTOR_SIZE / 4, 0xFFFFFFFF);
}

int main()
{
  const uint32_t MIN = FLASH_WRITE_MIN;
  const uint32_t END = FLASH_WRITE_END;

  // inside
  CHECK(_writable(MIN, 4));
  CHECK(_writable(MIN, END - MIN));
  CHECK(_writable(END - 4, 4));
  CHECK(_writable(END - 4, 0));

  // END and above
  CHECK(!_writable(END, 4));
  CHECK(!_writable(END, 0));
  CHECK(!_writable(END + 4, 4));
  CHECK(!_writable(0xFFFFFFFC, 4));

  // span crossing END
  CHECK(!_writable(END - 4, 8));
  CHECK(!_writable(MIN, END - MIN + 4));

  // len overflow: address + len wraps past 2^32
  CHECK(!_writable(MIN, 0xFFFFFFFF));
  CHECK(!_writable(END - 4, 0xFFFFFFFC));
  CHECK(!_writable(MIN, 0xFFFFFFFFu - MIN + 1));

  // below MIN, also a span crossing MIN
  CHECK(!_writable(MIN - 4, 4));
  CHECK(!_writable(MIN - 4, 8));
  CHECK(!_writable(0, 4));

  // the driver entry points refuse before the controller is touched
  uint32_t word = 0;
  CHECK(at32_flash_driver.erase_sector(END) < 0);
  CHECK(at32_flash_driver.erase_sector(END - FLASH_SECTOR_SIZE / 2) < 0);
  CHECK(at32_flash_driver.erase_sector(MIN - FLASH_SECTOR_SIZE) < 0);
  CHECK(at32_flash_driver.program(END, &word, 4) < 0);
  CHECK(at32_flash_driver.program(END - 4, &word, 8) < 0);
  CHECK(at32_flash_driver.program(MIN - 4, &word, 4) < 0);
  // Bootloader, program, original data, their last units, option bytes, nothing
  static const uint32_t others[] = {0x08000000, 0x08003800, 0x08004000,
                                    0x08038000, 0x0803D800, 0x0803F800,
                                    0x1FFFF800, 0};
  for (uint32_t address : others) {
    CHECK(at32_flash_driver.erase_sector(address) < 0);
    CHECK(at32_flash_driver.program(address, &word, 4) < 0);
    CHECK(at32_flash_driver.program(address + FLASH_SECTOR_SIZE - 4, &word, 4) <
          0);
  }
  CHECK(flashUntouched());

  // Erase and program change what they should, and nothing else
  flash = (uint32_t*)mmap((void*)(uintptr_t)FLASH_BANK1_START_ADDR,
                          FLASH_BANK1_SIZE, PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1,
                          0);
  if (flash != (void*)(uintptr_t)FLASH_BANK1_START_ADDR) {
    printf("FAIL: no memory at the address of the flash\n");
    return 1;
  }
  std::vector<uint32_t> expected(FLASH_WORDS);
  for (uint32_t i = 0; i < FLASH_WORDS; i++) expected[i] = flash[i] = ~i;
  const auto isAsExpected = [&] {
    return !memcmp(flash, expected.data(), FLASH_BANK1_SIZE);
  };
  const auto indexOf = [](uint32_t address) {
    return (address - FLASH_BANK1_START_ADDR) / 4;
  };

  for (uint32_t a = FLASH_BANK1_START_ADDR; a <= FLASH_BANK1_END_ADDR;
       a += FLASH_SECTOR_SIZE) {
    const bool inside = a >= MIN && a < END;
    CHECK((at32_flash_driver.erase_sector(a) == 0) == inside);
    if (inside)
      std::fill_n(&expected[indexOf(a)], FLASH_SECTOR_SIZE / 4, 0xFFFFFFFF);
    CHECK(isAsExpected());
  }
  for (uint32_t a = FLASH_BANK1_START_ADDR; a <= FLASH_BANK1_END_ADDR; a += 4) {
    const bool inside = a >= MIN && a < END;
    CHECK((at32_flash_driver.program(a, &a, 4) == 0) == inside);
    if (inside) expected[indexOf(a)] = a;
  }
  CHECK(isAsExpected());
  // Several words, at the end of the range
  uint32_t block[16];
  for (uint32_t i = 0; i < 16; i++) block[i] = i;
  CHECK(at32_flash_driver.program(END - sizeof(block), block, sizeof(block)) ==
        0);
  memcpy(&expected[indexOf(END - sizeof(block))], block, sizeof(block));
  CHECK(isAsExpected());

  // An operation that is late is an error, but the driver waits for its end
  for (uint32_t eraseMs : {500, 700}) {
    readyMs = ms + eraseMs;
    flashStub.sts.value = FLASH_OBF_FLAG;
    CHECK((at32_flash_driver.erase_sector(MIN) == 0) == (eraseMs == 500));
    CHECK(ms >= readyMs && !(flashStub.sts & FLASH_OBF_FLAG));
  }

  printf("flash_writable_test [0x%08X, 0x%08X): %s (%d failures)\n",
         (unsigned)MIN, (unsigned)END, failures ? "FAIL" : "PASS", failures);
  return failures ? 1 : 0;
}
