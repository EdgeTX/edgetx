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

// The RT program with the model of the UI, and changes of the model

#include <gtest/gtest.h>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "storage/sdcard_common.h"
#include "storage/storage.h"
#include "switches.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

static const char FIRST[] = "model1.yml";   // persistent timer from 1000 s
static const char SECOND[] = "model2.yml";  // from 5000 s

static void noRt(const Bytes&, Bytes&) {}

// As the menu does it
static void selectModel(const char* name)
{
  storageFlushCurrentModel();
  storageCheck(true);
  strncpy(g_eeGeneral.currModelFilename, name, LEN_MODEL_FILENAME);
  ASSERT_FALSE(loadModel(name, false));
}

// Value of the persistent timer in a file
static int savedTimer(const std::string& file)
{
  const size_t timers = file.find("timers:");
  const size_t value = file.find("value: ", timers);
  return value == std::string::npos ? -1 : atoi(file.c_str() + value + 7);
}

struct UiModel : public testing::Test {
  UiProgram ui;

  void startWithRt()
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(1000, rtifUiMirrorOpen));
    ui.run(300);
  }
};

TEST_F(UiModel, StickMovesTheChannel)
{
  startWithRt();
  EXPECT_NEAR(channelOutputs[0], 0, 5);
  uiAnalogs[0] = 3500;
  ui.run(200);
  EXPECT_NEAR(channelOutputs[0], (3500 - 2048) / 2, 20);
  EXPECT_NEAR(calibratedAnalogs[0], (3500 - 2048) / 2, 20);
  EXPECT_NEAR(luaValue("getValue('ch1')"), (3500 - 2048) / 2, 20);
  EXPECT_TRUE(getSwitch(SWSRC_FIRST_LOGICAL_SWITCH));
  EXPECT_EQ(rtHostStatus(), "connected");
}

TEST_F(UiModel, EachModelKeepsItsTimer)
{
  startWithRt();
  ui.run(3000);
  EXPECT_GT(timersStates[0].val, 1002);
  EXPECT_LT(timersStates[0].val, 1020);
  // Saves the second model before its RT can have reported anything
  ui.call([] {
    selectModel(SECOND);
    storageFlushCurrentModel();
    storageDirty(EE_MODEL);
    storageCheck(true);
  });
  const int first = savedTimer(ui.modelFile(FIRST));
  EXPECT_GT(first, 1002);
  EXPECT_LT(first, 1020);
  EXPECT_EQ(savedTimer(ui.modelFile(SECOND)), 5000);

  ui.run(3000);
  EXPECT_GT(timersStates[0].val, 5001);
  ui.call([] { selectModel(FIRST); });
  EXPECT_GT(savedTimer(ui.modelFile(SECOND)), 5001);
  EXPECT_LT(savedTimer(ui.modelFile(SECOND)), 5010);
  EXPECT_EQ(savedTimer(ui.modelFile(FIRST)), first);
}

TEST_F(UiModel, FileStaysWithoutAnRt)
{
  startWithRt();
  uiAnalogs[4] = 4000;  // a pot whose position the second model stores
  ui.run(200);
  ui.call([] {
    selectModel(SECOND);
    storageDirty(EE_MODEL);
    storageCheck(true);  // the complete file, as the UI writes it
  });
  const std::string before = ui.modelFile(SECOND);
  rtHostStep = noRt;
  ui.run(2000);
  ui.call([] { selectModel(FIRST); });
  EXPECT_EQ(ui.modelFile(SECOND), before);
}

TEST_F(UiModel, TheSameModelAgainChangesNothingForTheRt)
{
  startWithRt();
  ui.call([] { ASSERT_FALSE(loadModel(FIRST, false)); });
  for (int i = 0; i < 700; i++) {
    ui.step();
    ASSERT_TRUE(rtifUiMirrorOpen());
    ASSERT_TRUE(rtHostOut.pulses);
  }
}

TEST_F(UiModel, OnlyTheLastOfTwoModelsCounts)
{
  startWithRt();
  ui.call([] {
    selectModel(SECOND);
    selectModel(FIRST);
  });
  while (!rtifUiMirrorOpen()) ui.step();
  ui.run(300);
  EXPECT_NEAR(timersStates[0].val, 1005, 10);
  // Now the push of the second model has begun
  ui.call([] { selectModel(SECOND); });
  ui.run(60);
  ui.call([] { selectModel(FIRST); });
  while (!rtifUiMirrorOpen()) ui.step();
  ui.run(300);
  EXPECT_NEAR(timersStates[0].val, 1005, 10);
}

TEST_F(UiModel, PotPositionsOnlyFromTheRt)
{
  FakeRt rt;
  ASSERT_TRUE(ui.startToMainView());
  g_model.potsWarnMode = POTS_WARN_AUTO;
  g_model.potsWarnEnabled = 1;
  g_model.potsWarnPosition[0] = 33;
  ui.run(500);  // ST_FAST, but no ST_INPUTS yet
  storageFlushCurrentModel();
  EXPECT_EQ(g_model.potsWarnPosition[0], 33);

  Inputs inputs;
  inputs.values[adcGetInputOffset(ADC_INPUT_FLEX)].calibrated = 512;
  rt.send(MSG_ST_INPUTS, inputs.payload());
  ui.run(100);
  storageFlushCurrentModel();
  EXPECT_EQ(g_model.potsWarnPosition[0], 512 >> 4);
}

TEST_F(UiModel, NoValueOfThePreviousModel)
{
  startWithRt();
  TestCall call = {};
  call.type = TestCall::TELEM_VALUE;
  call.value = 55;
  rtHostCalls = {call};
  ui.run(1500);
  ASSERT_EQ(telemetryItems[0].value, 550);
  ASSERT_LT(timersStates[1].val, 299);
  ASSERT_GT(sessionTimer, 0);

  rtHostStep = noRt;
  ui.call([] { selectModel(SECOND); });
  for (int i = 0; i < 2; i++) {
    EXPECT_FALSE(telemetryItems[0].isAvailable());
    EXPECT_EQ(telemetryItems[2].value, 200);  // persistent
    EXPECT_EQ(timersStates[0].val, 5000);
    EXPECT_EQ(timersStates[1].val, 300);
    ui.run(1000);
  }
}

TEST_F(UiModel, SwitchOneIsOnOnlyOnce)
{
  startWithRt();
  auto& cfn = g_model.customFn[10];
  cfn.swtch = SWSRC_ONE;
  cfn.func = FUNC_VOLUME;
  cfn.active = 1;
  ui.run(200);
  EXPECT_FALSE(modelFunctionsContext.activeUISwitches & 1ull << 10);
  EXPECT_FALSE(getSwitch(SWSRC_ONE));
}

TEST_F(UiModel, ExitSavesTheTimer)
{
  startWithRt();
  ui.run(3000);
  ui.call([] { edgeTxClose(true); });
  EXPECT_GT(savedTimer(ui.modelFile(FIRST)), 1002);
}

TEST_F(UiModel, ExitWithoutALinkSavesTheTimer)
{
  startWithRt();
  ui.run(3000);
  rtHostStep = noRt;
  ui.run(1500);
  const int last = timersStates[0].val;
  EXPECT_GT(last, 1002);
  ui.call([] { edgeTxClose(true); });
  EXPECT_EQ(savedTimer(ui.modelFile(FIRST)), last);
}

// The RT has lost them. The UI gives them back.
TEST_F(UiModel, TheTimerContinuesOnARestartedRt)
{
  startWithRt();
  ui.run(4000);
  const int last = timersStates[0].val;
  EXPECT_GT(last, 1003);
  rtHostKill();
  ASSERT_TRUE(ui.runUntil(1000, [] { return !rtifUiMirrorOpen(); }));
  EXPECT_FALSE(TELEMETRY_STREAMING());
  EXPECT_EQ(luaValue("getRSSI()"), 0);
  ASSERT_TRUE(ui.runUntil(4000, rtifUiMirrorOpen));
  ui.run(300);
  EXPECT_GE(timersStates[0].val, last);
  EXPECT_LE(timersStates[0].val, last + 3);
}

// The user has moved a pot while the RT was off. RF was on, so it starts again
// without the checks. The settings keep their position for the next ones.
TEST_F(UiModel, ARestartedRtAndAMovedPot)
{
  startWithRt();
  g_model.potsWarnMode = POTS_WARN_AUTO;
  g_model.potsWarnEnabled = 1;
  storageFlushCurrentModel();
  ui.run(700);
  ASSERT_TRUE(rtHostOut.pulses);
  const int position = g_model.potsWarnPosition[0];
  rtHostKill();
  uiAnalogs[adcGetInputOffset(ADC_INPUT_FLEX)] = 4000;
  ASSERT_TRUE(ui.runUntil(1000, [] { return !rtifUiMirrorOpen(); }));
  ASSERT_TRUE(ui.runUntil(4000, rtifUiMirrorOpen));
  ui.run(1000);
  EXPECT_TRUE(rtHostOut.pulses);
  EXPECT_FALSE(uiWarns(STR_SWITCHWARN));
  EXPECT_EQ(+g_model.potsWarnPosition[0], position);
}

TEST(UiOtherBuild, ExitKeepsTheFile)
{
  FakeRt rt;
  UiProgram ui;
  rt.end.cfg.buildId[0] ^= 1;
  rt.restart();
  ui.startToMainView();
  ui.call([] {
    selectModel(SECOND);
    storageDirty(EE_MODEL);
    storageCheck(true);
  });
  ui.run(1000);
  EXPECT_EQ(rtHostStatus(), "different firmware");
  EXPECT_FALSE(rtifUiMirrorOpen());
  const std::string before = ui.modelFile(SECOND);
  uiAnalogs[4] = 4000;
  ui.run(100);
  ui.call([] { edgeTxClose(true); });
  EXPECT_EQ(ui.modelFile(SECOND), before);
}
