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

// The flash memory for the tests of the storage. Its operations need a running
// scheduler, so each case runs in a process of its own; the file stays.

#include <gtest/gtest.h>

#include <string>

#include "os/sleep.h"
#include "os/task.h"
#include "os/time.h"
#include "tasks.h"
#include "tests/rt_host/flash_emu.h"
#include "tests/rt_host/os_stepped.h"

static constexpr uint32_t SECTOR = FLASH_EMU_ERASE_SIZE;
static uint8_t oldData[SECTOR];
static uint8_t newData[SECTOR];
static uint8_t content[SECTOR];

struct RtFlash : testing::Test {
  std::string path =
      testing::TempDir() + "rtif_flash_" + std::to_string(getpid());
  FlashEmuConfig cfg = {path.c_str(),         4 * SECTOR, 2, 1,
                        FlashEmuConfig::NONE, 0, 0, 0};

  RtFlash()
  {
    for (uint32_t i = 0; i < SECTOR; i++) {
      oldData[i] = i / 8;
      newData[i] = 0xA0 ^ i;
    }
  }
  ~RtFlash() override { unlink(path.c_str()); }

  // In a new process: runs func as a task for 200 ms
  void expectRun(task_func_t func, int code = 0, const char* log = "")
  {
    EXPECT_EXIT(
        {
          flashEmuOpen(cfg);
          task_handle_t handle;
          task_create(&handle, func, "flash", nullptr, 0, LINK_TASK_PRIO);
          for (int i = 0; i < 200; i++) steppedRun();
          _exit(testing::Test::HasFailure());
        },
        testing::ExitedWithCode(code), log);
  }

  // What the next start finds in sector 1
  void readBack()
  {
    flashEmuOpen(cfg);
    EXPECT_EQ(flashEmu.read(SECTOR, content, SECTOR), 0);
  }
};

[[noreturn]] static void endTask()
{
  for (;;) sleep_ms(1000);
}

static void writeOld()
{
  EXPECT_EQ(flashEmu.erase_sector(SECTOR), 0);
  EXPECT_EQ(flashEmu.program(SECTOR, oldData, SECTOR), 0);
  endTask();
}

static void writeNew()
{
  EXPECT_EQ(flashEmu.erase_sector(SECTOR), 0);
  EXPECT_EQ(flashEmu.program(SECTOR, newData, SECTOR), 0);
  endTask();
}

TEST_F(RtFlash, KeepsItsContentOverARestart)
{
  expectRun(writeOld);
  readBack();
  EXPECT_FALSE(memcmp(content, oldData, SECTOR));
  expectRun(writeNew);
  readBack();
  EXPECT_FALSE(memcmp(content, newData, SECTOR));

  // The other sectors are still erased
  EXPECT_EQ(flashEmu.read(2 * SECTOR, content, SECTOR), 0);
  for (uint8_t byte : content) EXPECT_EQ(byte, 0xFF);
  EXPECT_EQ(flashEmu.get_size_kb(), 8u);
  EXPECT_EQ(flashEmu.get_sector(SECTOR + 1), 1u);
  EXPECT_EQ(flashEmu.get_sector_size(0), SECTOR);
}

static void programTwice()
{
  flashEmu.program(0, newData, 8);
  flashEmu.program(4, newData, 4);
}

static void programUnaligned() { flashEmu.program(2, newData, 4); }
static void programOutside() { flashEmu.program(4 * SECTOR, newData, 4); }

TEST_F(RtFlash, FindsWrongUse)
{
  expectRun(programTwice, 3, "programs flash that is not erased");
  expectRun(programUnaligned, 3, "flash address or length");
  expectRun(programOutside, 3, "outside of the flash");
}

static void eraseFails()
{
  EXPECT_NE(flashEmu.erase_sector(SECTOR), 0);
  endTask();
}

TEST_F(RtFlash, ReturnsAnError)
{
  expectRun(writeOld);
  cfg.fault = cfg.ERROR;
  expectRun(eraseFails);
  readBack();
  EXPECT_FALSE(memcmp(content, oldData, SECTOR));
}

TEST_F(RtFlash, WritesAWrongBit)
{
  cfg.fault = cfg.WRONG_BIT;
  cfg.faultAt = 1;
  expectRun(writeOld);
  readBack();
  int bits = 0;
  for (uint32_t i = 0; i < SECTOR; i++)
    bits += __builtin_popcount(content[i] ^ oldData[i]);
  EXPECT_EQ(bits, 1);
}

TEST_F(RtFlash, LosesPowerDuringAnOperation)
{
  expectRun(writeOld);
  cfg.fault = cfg.POWER_OFF;
  cfg.faultAt = 0;
  expectRun(writeNew, FLASH_EMU_POWER_OFF);
  readBack();
  EXPECT_EQ(content[0], 0xFF);  // half of the sector is erased
  EXPECT_FALSE(memcmp(content + SECTOR / 2, oldData + SECTOR / 2, SECTOR / 2));

  cfg.faultAt = 1;
  expectRun(writeNew, FLASH_EMU_POWER_OFF);
  readBack();
  EXPECT_FALSE(memcmp(content, newData, SECTOR / 2));  // half is written
  for (uint32_t i = SECTOR / 2; i < SECTOR; i++) EXPECT_EQ(content[i], 0xFF);
}

static uint32_t mixerRuns;

static void mixer()
{
  for (;;) {
    mixerRuns++;
    sleep_ms(1);
  }
}

static void eraseBesideTheMixer()
{
  static task_handle_t handle;
  task_create(&handle, mixer, "mixer", nullptr, 0, MIXER_TASK_PRIO);
  sleep_ms(1);
  const uint32_t runs = mixerRuns, start = time_get_ms();
  EXPECT_EQ(flashEmu.erase_sector(0), 0);
  EXPECT_EQ(time_get_ms() - start, 50u);
  EXPECT_EQ(mixerRuns - runs, 50u);
  endTask();
}

TEST_F(RtFlash, OtherTasksRunDuringAnErase)
{
  cfg.eraseMs = 50;
  expectRun(eraseBesideTheMixer);
}
