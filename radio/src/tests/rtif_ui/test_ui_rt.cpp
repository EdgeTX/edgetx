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

// The UI program with the RT program (tests/rt_host) behind its port. run.sh
// sets the path of the RT program in RT_HOST.

#include <gtest/gtest.h>

#include "crc.h"
#include "edgetx.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "targets/simu/rt_host_port.h"
#include "tasks/mixer_task.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

static bool connected() { return uiLink.peer() == UiLink::PEER_UP; }

TEST(UiRt, ConnectsBeforeTheFirstDialog)
{
  UiProgram ui;
  ui.start();
  EXPECT_TRUE(ui.runUntil(500, connected));
  EXPECT_TRUE(ui.runUntil(500, [] { return !uiLink.lost(); }));
}

TEST(UiRt, FirstInputsDoNotEndTheSplashScreen)
{
  UiProgram ui;
  ui.start();
  ui.run(3000);
  EXPECT_FALSE(uiLink.lost());
  EXPECT_FALSE(mixerTaskStarted());
}

TEST(UiRt, ConnectsToARestartedRt)
{
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  ASSERT_TRUE(connected());
  ui.run(1000);  // so that the program starts again at once
  const unsigned starts = rtHostStarts;
  rtHostKill();
  EXPECT_TRUE(ui.runUntil(350, [] { return !connected(); }));
  EXPECT_TRUE(ui.runUntil(1000, connected));
  EXPECT_EQ(rtHostStarts, starts + 1);
}

TEST(UiRt, TheEndOfTheThreadEndsTheRt)
{
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  ASSERT_TRUE(connected());
  ui.call(rtifUiStop);
  const unsigned starts = rtHostStarts;
  ui.run(2000);
  EXPECT_EQ(rtHostStarts, starts);
}

// ---- A script and a module that answers it

struct UiRtModule : public testing::Test {
  static constexpr int PING = 0x28, DEVICE_INFO = 0x29, PARAMETER = 0x2B,
                       READ_PARAMETER = 0x2C;
  UiProgram ui;

  UiRtModule()
  {
    rtHostStep = [this](const std::vector<uint8_t>& rx,
                        std::vector<uint8_t>& tx) {
      rtHostProcessStep(rx, tx);
      const std::vector<uint8_t>& frame = rtHostModuleTx[EXTERNAL_MODULE];
      if (frame.size() < 4) return;
      // To the radio, from the module
      if (frame[2] == PING)  // a name, 12 bytes of numbers, two more bytes
        answer(DEVICE_INFO, {0xEA, 0xEE, 'M', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                             0, 0, 1, 0});
      else if (frame[2] == READ_PARAMETER && frame.size() == 8)
        answer(PARAMETER, {0xEA, 0xEE, frame[5], 0, 77});
    };
  }
  ~UiRtModule() { rtHostStep = rtHostProcessStep; }

  static void answer(uint8_t type, const std::vector<uint8_t>& data)
  {
    std::vector<uint8_t>& frame = rtHostModuleRx[EXTERNAL_MODULE];
    frame = {0xEA, (uint8_t)(data.size() + 2), type};
    frame.insert(frame.end(), data.begin(), data.end());
    frame.push_back(crc8(&frame[2], frame.size() - 2));
  }

  // The type of the next frame for the script, 0: none. The script keeps the
  // data in "data".
  static int pop()
  {
    return luaValue("(function() local c, d = crossfireTelemetryPop() "
                    "data = d return c or 0 end)()");
  }
};

TEST_F(UiRtModule, AnswersReachTheScript)
{
  ASSERT_TRUE(ui.startToMainView());
  ui.call([] {
    g_model.moduleData[EXTERNAL_MODULE].type = MODULE_TYPE_CROSSFIRE;
    storageDirty(EE_MODEL);
  });
  const auto canPush = [] {
    return luaValue("crossfireTelemetryPush() and 1 or 0") == 1;
  };
  pop();  // the first one asks the RT for the frames
  ui.run(1000);
  ASSERT_TRUE(ui.runUntil(5000, canPush));
  while (pop()) {
  }

  EXPECT_EQ(luaValue("crossfireTelemetryPush(0x28, {0, 0xEA}) and 1 or 0"), 1);
  EXPECT_TRUE(ui.runUntil(1000, [] { return pop() == DEVICE_INFO; }));
  EXPECT_EQ(luaValue("data and #data or 0"), 18);
  EXPECT_EQ(luaValue("data and data[3] or 0"), 'M');

  ASSERT_TRUE(ui.runUntil(1000, canPush));
  EXPECT_EQ(luaValue("crossfireTelemetryPush(0x2C, {0xEE, 0xEA, 5, 0}) and 1 "
                     "or 0"),
            1);
  EXPECT_TRUE(ui.runUntil(1000, [] { return pop() == PARAMETER; }));
  EXPECT_EQ(luaValue("data and data[3] * 1000 + data[5] or 0"), 5077);
}
