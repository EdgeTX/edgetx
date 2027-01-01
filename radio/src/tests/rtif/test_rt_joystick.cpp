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

// USB joystick of the RT: its settings come with the model. tests/rtif_ui
// compares the reports with those of an EdgeTX without a split.

#include "store_test.h"

constexpr int CLASSIC_REPORT = 19;
constexpr int JOYSTICK_CHANNELS = 26;  // USBJ_MAX_JOYSTICK_CHANNELS

// Values of FIELD_JOYSTICK_CHANNEL, see USBJoystickChData
constexpr int AXIS_X = 2;
constexpr int AXIS_Y = 2 | 1 << 4;
constexpr int INVERTED = 1 << 3;
constexpr int SIM_AILERON = 3;
constexpr int SIM_HAT = 3 | 7 << 4;

// Report with axes, 32 buttons and the battery
constexpr int extendedReport(int axes) { return 2 * axes + 4 + 1; }

struct JoystickTest : RtLink {
  explicit JoystickTest() : RtLink("basic")
  {
    connectUi();
    EXPECT_LT(line.runUntil(1000, [&] { return joystick().reports > 0; }),
              1000u);
  }

  const StepJoystick& joystick() const { return rt.out.joystick; }

  // Number of usbJoystickSetup() calls for one push
  int setupsOf(uint8_t target, uint32_t modelId = TEST_MODEL_ID,
               int result = SYNC_OK)
  {
    const uint8_t before = joystick().setups;
    EXPECT_EQ(push(target, modelId), result);
    line.run(500);
    return joystick().setups - before;
  }
};

TEST(RtJoystick, ClassicReports)
{
  JoystickTest l;
  EXPECT_EQ(l.joystick().reportLen, CLASSIC_REPORT);
  const uint32_t reports = l.joystick().reports;
  const uint32_t polls = l.joystick().polls;
  l.line.run(400);
  EXPECT_NEAR(l.joystick().reports - reports, 100, 1);  // one per mixer run
  EXPECT_GT(l.joystick().polls, polls + 10);
  const int value = l.rt.out.channels[0] + 1024;
  EXPECT_EQ(l.joystick().report[3] | l.joystick().report[4] << 8, value);
}

// The classic format does not use the channels, so all values are possible
TEST(RtJoystick, AllSettingsArriveAndNoneIsRefused)
{
  JoystickTest l;
  for (int value : {0xFFFF, 0x1234, 0}) {
    l.images.set(FIELD_JOYSTICK_IF_MODE, 0, value & 7);
    l.images.set(FIELD_JOYSTICK_CIRCULAR_CUT, 0, value & 15);
    for (int i = 0; i < JOYSTICK_CHANNELS; i++)
      l.images.set(FIELD_JOYSTICK_CHANNEL, i, value ^ (i * 0x0B07 & value));
    EXPECT_EQ(l.setupsOf(TARGET_MODEL), 1);
    EXPECT_EQ(l.readImages().model, l.images.readImages().model);
  }
}

TEST(RtJoystick, SetupOnlyForItsSettingsAndForANewModel)
{
  JoystickTest l;
  l.images.set(FIELD_BATTERY_WARNING, 0, 70);
  EXPECT_EQ(l.setupsOf(TARGET_RADIO), 0);
  l.images.set(FIELD_MIX_WEIGHT, 3, 50);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL), 0);
  const uint8_t changes = l.joystick().changes;
  l.images.set(FIELD_JOYSTICK_IF_MODE, 0, 1);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL), 1);
  l.images.set(FIELD_JOYSTICK_CIRCULAR_CUT, 0, 2);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL), 1);
  l.images.set(FIELD_JOYSTICK_CHANNEL, JOYSTICK_CHANNELS - 1, AXIS_X);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL), 1);
  EXPECT_EQ(l.joystick().changes, changes);  // the format is the classic one
  l.images.set(FIELD_JOYSTICK_EXT_MODE, 0, 1);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL), 1);
  EXPECT_EQ(l.joystick().changes, changes + 1);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL), 0);  // the same image again

  EXPECT_EQ(l.setupsOf(TARGET_MODEL, 0xB0002), 1);
  EXPECT_EQ(l.joystick().changes, changes + 1);
  // A refused model leaves none
  l.images.set(FIELD_TRIM_MODE, 2, 20);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL, 0xC0003, SYNC_INVALID), 1);
  EXPECT_EQ(l.joystick().changes, changes + 2);
}

// No report of one format with the descriptor of the other one
TEST(RtJoystick, FirstReportAfterAChange)
{
  JoystickTest l;
  int expected = CLASSIC_REPORT, next = 0;
  uint32_t reports[2];  // before and after the change
  uint8_t setups = 0;
  l.rt.afterStep = [&] {
    static uint32_t last;
    const StepJoystick& j = l.rt.out.joystick;
    if (j.reports == last) return;
    last = j.reports;
    const bool isNew = j.setups != setups;
    reports[isNew]++;
    EXPECT_EQ(j.reportLen, isNew ? next : expected);
    // The model has not changed without a setup
    EXPECT_EQ(j.extMode, j.reportLen != CLASSIC_REPORT);
  };
  auto change = [&](int reportLen, uint32_t modelId) {
    next = reportLen;
    setups = l.joystick().setups;
    reports[0] = reports[1] = 0;
    EXPECT_EQ(l.setupsOf(TARGET_MODEL, modelId), 1);
    EXPECT_EQ(l.startRf(modelId), STATUS_OK);
    l.line.run(500);
    EXPECT_GT(reports[0], 0u);
    EXPECT_GT(reports[1], 0u);
    setups = l.joystick().setups;
    expected = reportLen;
  };
  l.images.set(FIELD_JOYSTICK_CHANNEL, 0, AXIS_X);
  l.images.set(FIELD_JOYSTICK_CHANNEL, 1, AXIS_Y);
  for (uint32_t modelId : {TEST_MODEL_ID, 0xB0002u}) {
    l.images.set(FIELD_JOYSTICK_EXT_MODE, 0, 1);
    change(extendedReport(2), modelId);
    l.images.set(FIELD_JOYSTICK_EXT_MODE, 0, 0);
    change(CLASSIC_REPORT, modelId == TEST_MODEL_ID ? modelId : 0xC0003u);
  }

  // The inversion changes only the value, already in the next report
  l.images.set(FIELD_JOYSTICK_EXT_MODE, 0, 1);
  l.rt.in.analogs[0] = 3000;
  change(extendedReport(2), 0xC0003);
  const uint8_t changes = l.joystick().changes;
  auto x = [&] { return l.joystick().report[0] | l.joystick().report[1] << 8; };
  const int before = x();
  EXPECT_NE(before, 1024);
  l.images.set(FIELD_JOYSTICK_CHANNEL, 0, AXIS_X | INVERTED);
  change(extendedReport(2), 0xC0003);
  EXPECT_EQ(x(), 2048 - before);
  EXPECT_EQ(l.joystick().changes, changes);
}

// A hat switch, and axes that change the usage page each time
TEST(RtJoystick, LongestDescriptor)
{
  JoystickTest l;
  constexpr int AXES = JOYSTICK_CHANNELS - 1;
  l.images.set(FIELD_JOYSTICK_EXT_MODE, 0, 1);
  for (int i = 0; i < AXES; i++)
    l.images.set(FIELD_JOYSTICK_CHANNEL, i, i % 2 ? AXIS_X : SIM_AILERON);
  l.images.set(FIELD_JOYSTICK_CHANNEL, AXES, SIM_HAT);
  EXPECT_EQ(l.setupsOf(TARGET_MODEL), 1);
  const StepJoystick& j = l.joystick();
  EXPECT_EQ(j.descriptorLen, 189);
  EXPECT_EQ(j.descriptor[j.descriptorLen - 1], 0xC0);  // END_COLLECTION
  EXPECT_EQ(j.reportLen, extendedReport(AXES) + 1);
}

// The model of the last run is there before the joystick starts
struct RtJoystickStore : StoreTest {};

TEST_F(RtJoystickStore, SettingsAtTheStart)
{
  startNew();
  l->images.set(FIELD_JOYSTICK_CHANNEL, 0, AXIS_X);
  l->images.set(FIELD_JOYSTICK_EXT_MODE, 0, 1);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l->line.run(120);
  restart(STEP_WATCHDOG);
  l->line.runUntil(1000, [&] { return l->rt.out.joystick.reports > 0; });
  EXPECT_EQ(l->rt.out.joystick.setups, 1);
  EXPECT_EQ(l->rt.out.joystick.reports, 1u);
  EXPECT_EQ(l->rt.out.joystick.reportLen, extendedReport(1));
}
