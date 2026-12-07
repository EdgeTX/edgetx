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

#include <filesystem>
#include <system_error>

#include "gtests.h"
#include "location.h"
#include "hal/usb_driver.h"

namespace fs = std::filesystem;

class LogsFsTest : public ::testing::Test
{
 protected:
  fs::path scratchDir;

  void SetUp() override
  {
    scratchDir = fs::temp_directory_path() / fs::path("edgetx-gtest-logs");
    std::error_code ec;
    fs::remove_all(scratchDir, ec);
    fs::create_directories(scratchDir, ec);
    ASSERT_FALSE(ec) << "could not create scratch SD card directory";

    simuFatfsSetPaths(scratchDir.string().c_str(), nullptr);
    strncpy(g_model.header.name, "LogTest", sizeof(g_model.header.name));

    // Logging special function active, 1 s rate
    modelFunctionsContext.activeFunctions |= (MASK_FUNC_TYPE)1 << FUNCTION_LOGS;
    logDelay100ms = 10;
  }

  void TearDown() override
  {
    modelFunctionsContext.activeFunctions &=
        ~((MASK_FUNC_TYPE)1 << FUNCTION_LOGS);
    logDelay100ms = 0;
    logsClose();
    simuSetUsb(false, USB_JOYSTICK_MODE);
    simuFatfsSetPaths(TESTS_PATH, nullptr);

    std::error_code ec;
    fs::remove_all(scratchDir, ec);
  }

  std::uintmax_t logsOnCardSize() const
  {
    std::uintmax_t size = 0;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(scratchDir / "LOGS", ec)) {
      size += entry.file_size();
    }
    return size;
  }
};

// #4023: with SD logging running, choosing USB mass storage unmounted the SD
// card while the logging timer kept the log file open (or opened it again),
// and the radio showed an SD card error once the cable was unplugged. While
// the computer owns the SD card, a tick of the logging timer must close the
// log file and must not open it again.
TEST_F(LogsFsTest, noLogFileOpenInUsbMassStorageMode)
{
  // Logging is running, as during a flight
  logsWrite();
  ASSERT_NE(nullptr, g_oLogFile.obj.fs);

  // USB plugged in, mass storage chosen: the next timer tick
  simuSetUsb(true, USB_MASS_STORAGE_MODE);
  logsWrite();
  EXPECT_EQ(nullptr, g_oLogFile.obj.fs)
      << "the log file is open on a card the computer owns";
  EXPECT_GT(logsOnCardSize(), 0u) << "the log file was not written out";

  // Later ticks must not open it again
  logsWrite();
  EXPECT_EQ(nullptr, g_oLogFile.obj.fs)
      << "the log file was opened on a card the computer owns";
}
