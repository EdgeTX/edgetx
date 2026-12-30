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

#include "tests/rt_host/flash_emu.h"

#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <vector>

#include "os/sleep.h"
#include "tests/rt_host/os_stepped.h"

static FlashEmuConfig cfg;
static uint8_t* memory;
static uint32_t operations;

void (*flashEmuHook)();

void flashEmuConfigure(const FlashEmuConfig& config)
{
  cfg = config;
  operations = 0;
}

uint32_t flashEmuOperations() { return operations; }

void flashEmuOpen(const FlashEmuConfig& config)
{
  flashEmuConfigure(config);
  if (!cfg.path) {
    static std::vector<uint8_t> noFile;
    noFile.assign(cfg.size, 0xFF);
    memory = noFile.data();
    return;
  }
  const int fd = open(cfg.path, O_RDWR | O_CREAT, 0600);
  struct stat info;
  if (fd < 0 || fstat(fd, &info)) steppedFail("cannot open the flash file");
  if (info.st_size != cfg.size) {
    const std::vector<uint8_t> erased(cfg.size, 0xFF);
    if (write(fd, erased.data(), cfg.size) != cfg.size)
      steppedFail("cannot write the flash file");
  }
  void* p = mmap(nullptr, cfg.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (p == MAP_FAILED) steppedFail("cannot map the flash file");
  memory = (uint8_t*)p;
  close(fd);
}

// Returns the position in the memory
static uint32_t check(uint32_t address, uint32_t len, uint32_t unit)
{
  if (address % unit || len % unit) steppedFail("flash address or length");
  const uint32_t pos = address - cfg.base;
  if (address < cfg.base || pos > cfg.size || len > cfg.size - pos)
    steppedFail("outside of the flash");
  return pos;
}

// Half of the data changes before the time has passed, half after it
static int operate(uint32_t pos, const uint8_t* data, uint32_t len,
                   uint32_t ms)
{
  if (flashEmuHook) flashEmuHook();
  const auto fault = operations++ == cfg.faultAt ? cfg.fault : cfg.NONE;
  if (fault == cfg.ERROR) return -1;
  const uint32_t half = len / 2;
  memcpy(memory + pos, data, half);
  sleep_ms(fault == cfg.HANG ? ms + cfg.hangMs : ms);
  if (fault == cfg.POWER_OFF) _exit(FLASH_EMU_POWER_OFF);
  memcpy(memory + pos + half, data + half, len - half);
  if (fault == cfg.WRONG_BIT) memory[pos] ^= 1;
  return 0;
}

static int eraseSector(uint32_t address)
{
  const uint32_t pos =
      check(address, FLASH_EMU_ERASE_SIZE, FLASH_EMU_ERASE_SIZE);
  static const std::vector<uint8_t> erased(FLASH_EMU_ERASE_SIZE, 0xFF);
  return operate(pos, erased.data(), erased.size(), cfg.eraseMs);
}

static int program(uint32_t address, void* data, uint32_t len)
{
  const uint32_t pos = check(address, len, FLASH_EMU_PROGRAM_SIZE);
  if (std::any_of(memory + pos, memory + pos + len,
                  [](uint8_t byte) { return byte != 0xFF; }))
    steppedFail("programs flash that is not erased");
  return operate(pos, (const uint8_t*)data, len, cfg.programMs);
}

static int read(uint32_t address, void* data, uint32_t len)
{
  memcpy(data, memory + check(address, len, 1), len);
  return 0;
}

const etx_flash_driver_t flashEmu = {
    .get_size_kb = [] { return cfg.size / 1024; },
    .get_sector =
        [](uint32_t address) { return address / FLASH_EMU_ERASE_SIZE; },
    .get_sector_size = [](uint32_t) { return FLASH_EMU_ERASE_SIZE; },
    .erase_sector = eraseSector,
    .program = program,
    .read = read,
};
