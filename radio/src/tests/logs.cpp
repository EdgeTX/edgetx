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
#include <fstream>
#include <string>
#include <system_error>

#include "gtests.h"
#include "hal/usb_driver.h"
#include "location.h"

namespace fs = std::filesystem;

#if defined(LUA)
extern tmr10ms_t luaCycleStart;
#endif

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

  // Closes the log file and counts lines. Should be only used as an assertion
  // operation.
  int countLogLinesOnCard() const
  {
    logsClose();
    int lines = 0;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(scratchDir / "LOGS", ec)) {
      std::ifstream file(entry.path());
      std::string line;
      while (std::getline(file, line)) {
        lines++;
      }
    }
    return lines;
  }

  void logsWriteWithWait()
  {
    g_tmr10ms += logDelay100ms * 10;
#if defined(LUA)
    // as LuaAccessFrame::advanceTime() in lua.cpp: start a new Lua task cycle
    // when the clock moves, or later Lua tests yield
    luaCycleStart = g_tmr10ms;
#endif
    logsWrite();
  }
};

// Log with no USB connection
TEST_F(LogsFsTest, logsSaveWithoutUsb)
{
  logsWriteWithWait();
  ASSERT_NE(nullptr, g_oLogFile.obj.fs);
  EXPECT_EQ(2, countLogLinesOnCard()) << "the log file was not written out";
}

// #4023: with SD logging running, choosing USB mass storage unmounted the SD
// card while the logging timer kept the log file open (or opened it again),
// and the radio showed an SD card error once the cable was unplugged. While
// the computer owns the SD card, a tick of the logging timer must close the
// log file and must not open it again.
TEST_F(LogsFsTest, noLogFileOpenInUsbMassStorageMode)
{
  logsWriteWithWait();
  simuSetUsb(true, USB_MASS_STORAGE_MODE);
  logsWriteWithWait();
  logsWriteWithWait();
  EXPECT_EQ(nullptr, g_oLogFile.obj.fs)
      << "the log file was opened on a card the computer owns";
}

// #5549: SD Card logging should continue when USB is freshly connected
TEST_F(LogsFsTest, logsSaveInUsbUnselectedMode)
{
  logsWriteWithWait();
  simuSetUsb(true, USB_UNSELECTED_MODE);
  logsWriteWithWait();
  EXPECT_EQ(3, countLogLinesOnCard()) << "logging stopped";
}

// #5549: SD Card logging should continue during USB Serial mode
TEST_F(LogsFsTest, logsSaveInOpenInUsbSerialMode)
{
  logsWriteWithWait();
  simuSetUsb(true, USB_SERIAL_MODE);
  logsWriteWithWait();
  EXPECT_EQ(3, countLogLinesOnCard()) << "logging stopped";
}

// #5549: SD Card logging should continue during Joystick mode
TEST_F(LogsFsTest, logsSaveInUsbJoystickMode)
{
  logsWriteWithWait();
  simuSetUsb(true, USB_JOYSTICK_MODE);
  logsWriteWithWait();
  EXPECT_EQ(3, countLogLinesOnCard()) << "logging stopped";
}

// #5549: Logging should stop during mass storage and resume on disconnection.
TEST_F(LogsFsTest, logsSaveAfterExitingUsbMassStorageMode)
{
  logsWriteWithWait();
  simuSetUsb(true, USB_MASS_STORAGE_MODE);
  logsWriteWithWait();
  simuSetUsb(false, USB_JOYSTICK_MODE);
  logsWriteWithWait();
  EXPECT_EQ(3, countLogLinesOnCard()) << "logging stopped";
}
