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

// What the UI shows without the RT, and without the right one

#include <gtest/gtest.h>

#include <filesystem>

#include "edgetx.h"
#include "gui/colorlcd/libui/dialog.h"
#include "os/sleep.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "switches.h"
#include "targets/simu/simulib.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

extern uint8_t potsPos[];

static void setMultipos(Inputs& inputs, int16_t value)
{
  inputs.values[adcGetInputOffset(ADC_INPUT_FLEX) + 1].calibrated = value;
}

struct UiLost : public testing::Test {
  FakeRt rt;
  UiProgram ui;
};

TEST_F(UiLost, ValuesOfALostLink)
{
  rt.fast.flags |= FAST_TELEM_STREAMING;
  rt.fast.rssi = 60;
  rt.fast.channels[0] = 500;
  rt.fast.lsStates = 1;
  ASSERT_TRUE(ui.startToMainView());
  ui.run(100);
  EXPECT_EQ(uiBanner(), "");
  // Calculated from global variables alone, so it needs no telemetry
  TelemetrySensor& sensor = g_model.telemetrySensors[2];
  sensor.formula = TELEM_FORMULA_ADD;
  memset(sensor.calc.sources, 0, sizeof(sensor.calc.sources));
  sensor.calc.sources[0] = MAX_TELEMETRY_SENSORS + 1;
  StTimers timers = {};
  timers.timers[0].value = 77;
  rt.send(MSG_ST_TIMERS, timers);
  Inputs inputs;
  inputs.values[0] = {3000, 400};
  setMultipos(inputs, 1024);
  inputs.tail.switches = 2;
  inputs.tail.keys = 1 << KEY_MODEL;
  inputs.tail.trims = 1;
  rt.send(MSG_ST_INPUTS, inputs.payload());
  rt.send(MSG_ST_TELEM, bytesOf(TelemItem{0, TELEM_NONE, 20, 5, 0, 9}) +
                            bytesOf(TelemItem{2, TELEM_NONE, 20, 6, 0, 9}));
  ui.run(100);
  ASSERT_EQ(luaValue("getRSSI()"), 60);
  ASSERT_EQ(readKeys(), 1u << KEY_MODEL);
  ASSERT_EQ(readTrims(), 1u);
  ASSERT_FALSE(telemetryItems[0].isOld());

  rt.alive = false;
  ui.run(1000);
  EXPECT_EQ(uiBanner(), "Link to the radio part lost");
  EXPECT_EQ(luaValue("getRSSI()"), 0);
  EXPECT_FALSE(TELEMETRY_STREAMING());
  EXPECT_TRUE(telemetryItems[0].isOld());
  EXPECT_FALSE(telemetryItems[2].isOld());
  EXPECT_EQ(telemetryItems[0].value, 5);
  EXPECT_EQ(readKeys(), 0u);
  EXPECT_EQ(readTrims(), 0u);
  EXPECT_EQ(channelOutputs[0], 500);
  EXPECT_EQ(calibratedAnalogs[0], 400);
  EXPECT_EQ(switchGetPosition(0), SWITCH_HW_DOWN);
  EXPECT_EQ(timersStates[0].val, 77);
  EXPECT_TRUE(getSwitch(SWSRC_FIRST_LOGICAL_SWITCH));
  EXPECT_EQ(potsPos[1], 0x55);

  rt.alive = true;
  ASSERT_TRUE(ui.runUntil(1000, [] { return uiBanner().empty(); }));
  EXPECT_EQ(luaValue("getRSSI()"), 60);
  // The key was not released: it is still the same press
  setMultipos(inputs, -1024);
  rt.send(MSG_ST_INPUTS, inputs.payload());
  ui.run(100);
  EXPECT_EQ(readKeys(), 0u);
  EXPECT_EQ(potsPos[1], 0);  // at once, so nobody has moved it
}

// A loss that is too short for a reset of the link
TEST_F(UiLost, FirstInputsAfterAShortLoss)
{
  ASSERT_TRUE(ui.startToMainView());
  Inputs inputs;
  setMultipos(inputs, 1024);
  rt.send(MSG_ST_INPUTS, inputs.payload());
  ui.run(100);
  ASSERT_EQ(potsPos[1], 0x55);
  rt.alive = false;
  ui.run(420);
  ASSERT_EQ(uiBanner(), "Link to the radio part lost");
  ASSERT_EQ(uiLink.peer(), UiLink::PEER_UP);
  setMultipos(inputs, -1024);
  rt.alive = true;
  rt.send(MSG_ST_INPUTS, inputs.payload());
  ui.run(100);
  ASSERT_EQ(uiBanner(), "");
  EXPECT_EQ(potsPos[1], 0);
}

TEST_F(UiLost, BannerAboveADialog)
{
  ASSERT_TRUE(ui.startToMainView());
  ui.call([] { new MessageDialog("Title", "Text"); });
  ui.run(200);
  rt.alive = false;
  ASSERT_TRUE(ui.runUntil(500, [] { return !uiBanner().empty(); }));
  rt.alive = true;
  EXPECT_TRUE(ui.runUntil(1000, [] { return uiBanner().empty(); }));
}

TEST_F(UiLost, BusyMainLoopIsNoLoss)
{
  static std::string during;
  ASSERT_TRUE(ui.startToMainView());
  auto busy = [](void*) {
    sleep_ms(1000);
    rtifUiPoll();
    during = uiBanner();
  };
  during = "not called";
  lv_async_call(busy, nullptr);
  ui.run(1500);
  EXPECT_EQ(during, "");
}

TEST_F(UiLost, OtherBuild)
{
  rt.end.cfg.buildId[0] ^= 1;
  rt.restart();
  ui.startToMainView();
  ui.run(500);
  EXPECT_EQ(uiBanner(), "Radio part firmware differs");
}

TEST_F(UiLost, RtWithoutAModel)
{
  rt.fast.flags |= FAST_NO_MODEL;
  ASSERT_TRUE(ui.startToMainView());
  ui.run(100);
  EXPECT_EQ(uiBanner(), "Radio part has no model");
  rt.fast.flags &= ~FAST_NO_MODEL;
  ui.run(100);
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiLost, NoBannerBeforeTheFirstModel)
{
  // The dialog about the missing settings waits before any model is loaded
  std::filesystem::remove(ui.dir() + "/RADIO/radio.yml");
  rt.fast.flags |= FAST_NO_MODEL;
  ui.start();
  ui.run(2000);
  ASSERT_FALSE(simuIsBootComplete());
  ASSERT_FALSE(uiLink.lost());
  EXPECT_EQ(uiBanner(), "");
}

TEST(UiLostRt, StoppedForASecond)
{
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  uiAnalogs[0] = 3500;
  ui.run(500);
  const int channel = channelOutputs[0];
  ASSERT_GT(channel, 500);
  ASSERT_EQ(uiBanner(), "");
  rtHostStep = [](const Bytes&, Bytes&) {};
  uiAnalogs[0] = 2048;
  ui.run(1000);
  EXPECT_EQ(uiBanner(), "Link to the radio part lost");
  EXPECT_EQ(channelOutputs[0], channel);

  rtHostStep = rtHostProcessStep;
  ASSERT_TRUE(ui.runUntil(1000, [] { return uiBanner().empty(); }));
  ui.run(300);
  EXPECT_NEAR(channelOutputs[0], 0, 5);
  anas[0] = 7;  // the subscription is valid again
  ui.run(100);
  EXPECT_NE(anas[0], 7);
}
