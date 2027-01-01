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
// Lua functions whose work the RT does

#include <gtest/gtest.h>

#include "crc.h"
#include "edgetx.h"
#include "lua/lua_api.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "targets/simu/simulib.h"
#include "telemetry/crossfire.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

struct UiLua : public testing::Test {
  FakeRt rt;
  UiProgram ui;

  void SetUp() override
  {
    ASSERT_TRUE(ui.startToMainView());
    ui.run(300);
    rt.end.msgs.clear();
  }

  // The commands since the last call, without their tokens
  std::vector<Bytes> commands()
  {
    ui.run(100);
    std::vector<Bytes> result;
    for (auto& msg : rt.end.msgs) {
      if (msg.first != MSG_CMD || msg.second[0] == CMD_SUBSCRIBE) continue;
      Bytes cmd = msg.second;
      cmd.erase(cmd.begin() + 1);
      result.push_back(cmd);
    }
    rt.end.msgs.clear();
    return result;
  }

  int countOf(uint8_t type) const
  {
    int count = 0;
    for (auto& msg : rt.end.msgs) count += msg.first == type;
    return count;
  }

  void reportCrossfire(bool credit)
  {
    StSlow slow = {};
    slow.modules[1].protocol = PROTOCOL_CHANNELS_CROSSFIRE;
    slow.telemCredit = credit;
    rt.send(MSG_ST_SLOW, slow);
    ui.run(100);
  }
};

static bool isTrue(const std::string& call)
{
  return luaValue(("(" + call + ") == true and 1 or 0").c_str());
}
static bool isFalse(const std::string& call)
{
  return luaValue(("(" + call + ") == false and 1 or 0").c_str());
}
static bool isNil(const std::string& call)
{
  return luaValue(("(" + call + ") == nil and 1 or 0").c_str());
}

TEST_F(UiLua, TimersAndSensors)
{
  EXPECT_TRUE(isNil("model.setTimer(1, {value = 258})"));
  EXPECT_NE(timersStates[1].val, 258);  // the RT sets it
  EXPECT_TRUE(isNil("model.resetTimer(2)"));
  EXPECT_TRUE(isNil("model.resetTimer(3)"));
  EXPECT_TRUE(isNil("model.resetSensor(7)"));
  EXPECT_TRUE(isNil("model.resetSensor(99)"));
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_TIMER, TIMER_OP_SET, 1, 2, 1, 0, 0},
                                {CMD_TIMER, TIMER_OP_RESET, 2, 0, 0, 0, 0},
                                {CMD_TELEM, TELEM_OP_CLEAR, 7}}));
}

TEST_F(UiLua, GlobalTimers)
{
  g_eeGeneral.globalTimer = 1000;
  for (const char* option : {"'session'", "'throttle'", "'throttlepct'"})
    EXPECT_TRUE(isNil(std::string("resetGlobalTimer(") + option + ")"));
  EXPECT_EQ(g_eeGeneral.globalTimer, 1000u);
  EXPECT_TRUE(isNil("resetGlobalTimer()"));
  EXPECT_EQ(g_eeGeneral.globalTimer, 0u);
  EXPECT_TRUE(isNil("resetGlobalTimer('all')"));
  EXPECT_TRUE(isNil("resetGlobalTimer('other')"));
  std::vector<int> types;
  for (auto& cmd : commands()) {
    EXPECT_EQ(cmd[0], CMD_RESET_GLOBAL_TIMER);
    types.push_back(cmd[1]);
  }
  EXPECT_EQ(types,
            (std::vector<int>{GLOBAL_TIMER_SESSION, GLOBAL_TIMER_THROTTLE,
                              GLOBAL_TIMER_THROTTLE_PCT, GLOBAL_TIMER_TOTAL,
                              GLOBAL_TIMER_ALL}));
}

TEST_F(UiLua, TelemetryValue)
{
  // The first sensor of the model, whose instance a script cannot have
  g_model.ignoreSensorIds = true;
  EXPECT_TRUE(isFalse("setTelemetryValue(256, 0, 1, -5, 9, 1)"));  // not new
  EXPECT_EQ(commands(), (std::vector<Bytes>{{CMD_TELEM_VALUE, 0, 0, 1, 0, 1,
                                             0xFB, 0xFF, 0xFF, 0xFF, 9, 1}}));
  EXPECT_FALSE(telemetryItems[0].isAvailable());
  // Out of bounds: neither a command nor a new sensor
  allowNewSensors = true;
  const int free = availableTelemetryIndex();
  EXPECT_TRUE(isFalse("setTelemetryValue(256, 0, 1, 5, 9, 5)"));
  EXPECT_TRUE(isFalse("setTelemetryValue(999, 0, 1, 5, 9, 256)"));
  EXPECT_TRUE(isFalse("setTelemetryValue(999, 0, 1, 9 * 2^24, " +
                      std::to_string(UNIT_CELLS) + ")"));
  EXPECT_EQ(commands(), std::vector<Bytes>{});
  EXPECT_EQ(availableTelemetryIndex(), free);
  EXPECT_TRUE(isTrue("setTelemetryValue(999, 0, 1, 8 * 2^24, " +
                     std::to_string(UNIT_CELLS) + ")"));
  EXPECT_NE(availableTelemetryIndex(), free);
}

TEST_F(UiLua, StickySwitch)
{
  EXPECT_TRUE(isFalse("setStickySwitch(5, true)"));  // true means: no place
  EXPECT_TRUE(isFalse("setStickySwitch(64, false)"));
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_STICKY_LS, 5, 1}, {CMD_STICKY_LS, 0, 0}}));
}

TEST_F(UiLua, WithoutALink)
{
  reportCrossfire(true);
  rt.stop(ui);
  EXPECT_TRUE(isTrue("setStickySwitch(5, true)"));
  EXPECT_TRUE(isFalse("setTelemetryValue(256, 0, 1, 5)"));
  EXPECT_TRUE(isFalse("crossfireTelemetryPush()"));
  EXPECT_TRUE(isFalse("crossfireTelemetryPush(0x28, {0, 0xEA})"));
  ui.run(100);
  EXPECT_EQ(uiBanner(), "Link to the radio part lost");
  // Also if a script asks in each run
  for (int i = 0; i < 100; i++) {
    EXPECT_TRUE(isNil("model.resetTimer(0)"));
    ui.run(50);
    EXPECT_EQ(uiBanner(), "Link to the radio part lost");
  }
}

TEST_F(UiLua, WithoutAModelOnTheRt)
{
  rt.fast.flags = FAST_NO_MODEL;
  ui.run(100);
  for (int i = 0; i < 100; i++) {
    EXPECT_TRUE(isNil("model.resetTimer(0)"));
    ui.run(50);
    EXPECT_EQ(uiBanner(), "Radio part has no model");
  }
}

TEST_F(UiLua, AnRtOfAnotherBuildAndAScriptThatWritesASensor)
{
  rt.stop(ui);
  rt.end.cfg.buildId[0]++;
  rt.alive = true;
  rt.restart();
  ui.run(1000);
  for (int i = 0; i < 20; i++) {
    EXPECT_TRUE(isFalse("setTelemetryValue(256, 0, 1, 5)"));
    ui.run(50);
    EXPECT_EQ(uiBanner(), "Radio part firmware differs");
  }
}

TEST_F(UiLua, CrossfireFrames)
{
  EXPECT_TRUE(isNil("crossfireTelemetryPush()"));
  // One frame waits for the credit
  reportCrossfire(false);
  EXPECT_TRUE(isTrue("crossfireTelemetryPush()"));
  EXPECT_TRUE(isTrue("crossfireTelemetryPush(0x28, {0, 0xEA})"));
  EXPECT_TRUE(isFalse("crossfireTelemetryPush()"));
  EXPECT_TRUE(isFalse("crossfireTelemetryPush(0x28, {0, 0xEA})"));
  ui.run(100);
  EXPECT_EQ(countOf(MSG_TUN_TELEM_TX), 0);
  reportCrossfire(true);
  ui.run(10);
  EXPECT_TRUE(isTrue("crossfireTelemetryPush()"));
  Bytes frame;
  for (auto& msg : rt.end.msgs) {
    if (msg.first == MSG_TUN_TELEM_TX) frame = msg.second;
  }
  Bytes expected = {1, MODULE_ADDRESS, 4, 0x28, 0, 0xEA};
  expected.push_back(crc8(&expected[3], 3));
  EXPECT_EQ(frame, expected);
  // Too long for the message
  ui.run(100);
  EXPECT_TRUE(
      isFalse("crossfireTelemetryPush(0x28, {string.byte(string.rep("
              "'a', 61), 1, 61)})"));
  EXPECT_TRUE(
      isTrue("crossfireTelemetryPush(0x28, {string.byte(string.rep("
             "'a', 60), 1, 60)})"));
}

// The credit is not a counter: the RT reports it only twice per second
TEST_F(UiLua, AScriptThatAlwaysPushes)
{
  reportCrossfire(true);
  rt.end.msgs.clear();
  for (int i = 0; i < 2000; i++) {
    luaValue("crossfireTelemetryPush(0x28, {0, 0xEA})");
    ui.step();
  }
  EXPECT_GE(countOf(MSG_TUN_TELEM_TX), 2 * 15);
  EXPECT_LE(countOf(MSG_TUN_TELEM_TX), 2 * 20);
}

TEST_F(UiLua, OtherProtocolsHaveNoTunnel)
{
  EXPECT_TRUE(isNil("sportTelemetryPush()"));
  EXPECT_TRUE(isNil("accessTelemetryPush()"));
  EXPECT_TRUE(isNil("accessFramePush()"));
  EXPECT_TRUE(isNil("ghostTelemetryPush()"));
}

// ---- Activity of the user

TEST_F(UiLua, TouchAndKeysReportActivity)
{
  ui.run(2000);
  EXPECT_EQ(countOf(MSG_UI_ACTIVITY), 0);
  // One of the RT, pressed for a long time
  Inputs inputs;
  inputs.tail.keys = 1 << KEY_EXIT;
  for (int ms = 0; ms < 2000; ms += 100) {
    rt.send(MSG_ST_INPUTS, inputs.payload());
    ui.run(100);
  }
  EXPECT_GE(countOf(MSG_UI_ACTIVITY), 3);
  EXPECT_LE(countOf(MSG_UI_ACTIVITY), 5);
  inputs.tail.keys = 0;
  rt.send(MSG_ST_INPUTS, inputs.payload());
  ui.run(1000);
  rt.end.msgs.clear();
  simuTouchDown(300, 200);
  ui.run(100);
  simuTouchUp();
  ui.run(100);
  EXPECT_EQ(countOf(MSG_UI_ACTIVITY), 1);
}

// ---- With the RT program

struct UiRtLua : public testing::Test {
  UiProgram ui;

  void SetUp() override
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(1000, rtifUiMirrorOpen));
    ui.run(1500);
  }
};

TEST_F(UiRtLua, AValueReturnsWithTheMirror)
{
  g_model.ignoreSensorIds = true;
  ui.run(700);
  luaValue("setTelemetryValue(256, 0, 1, 1234, 9, 1)");
  ui.run(400);
  EXPECT_EQ(telemetryItems[0].value, 1234);
  luaValue("model.resetSensor(0)");
  ui.run(400);
  EXPECT_FALSE(telemetryItems[0].isAvailable());
}

struct UiRtActivity : public UiRtLua {
  void touch()
  {
    simuTouchDown(300, 200);
    ui.run(100);
    simuTouchUp();
    ui.run(200);
  }

  void hostKey()
  {
    uiHostKeys = 1 << KEY_EXIT;
    ui.run(100);
    uiHostKeys = 0;
    ui.run(200);
  }

  void keyOfTheRt()
  {
    simuSetKey(KEY_EXIT, true);
    ui.run(100);
    simuSetKey(KEY_EXIT, false);
    ui.run(200);
  }
};

TEST_F(UiRtActivity, EachInputEndsTheInactivity)
{
  const struct {
    const char* name;
    std::function<void()> use;
  } inputs[] = {
      {"touch", [this] { touch(); }},
      {"key of the UI", [this] { hostKey(); }},
      {"key of the RT", [this] { keyOfTheRt(); }},
#if defined(ROTARY_ENCODER_NAVIGATION)
      {"rotary encoder",
       [this] {
         simuRotaryEncoderEvent(1);
         ui.run(300);
       }},
#endif
  };
  for (auto& input : inputs) {
    ui.run(5000);
    ASSERT_GE(rtHostOut.inactivity, 5) << input.name;
    input.use();
    EXPECT_LE(rtHostOut.inactivity, 1) << input.name;
  }
}

TEST_F(UiRtActivity, TheAlarmComesOnlyWithoutAnyInput)
{
  auto alarms = [] {
    int count = 0;
    for (auto& sound : soundLog.events)
      count += sound.find("2250 80") != std::string::npos;
    return count;
  };
  g_eeGeneral.inactivityTimer = 1;  // in minutes
  soundLog.on = true;
  ui.run(40000);
  touch();
  ui.run(40000);
  hostKey();
  ui.run(40000);
  keyOfTheRt();
  ui.run(59000);
  EXPECT_EQ(alarms(), 0);
  ui.run(10000);
  EXPECT_GE(alarms(), 1);
}
