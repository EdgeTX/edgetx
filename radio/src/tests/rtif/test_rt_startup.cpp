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

// RF starts by the command of the UI and by nothing else. test_rt_restart.cpp
// has the other start, after a reset with RF on.

#include <random>

#include "store_test.h"

static constexpr uint32_t DISCHARGE_MS = 200;

static void call(RtLink& l, uint8_t type, uint8_t index = 0, int32_t value = 0)
{
  l.rt.calls.push_back({type, index, 0, value, {}});
}

static uint32_t untilRf(RtLink& l, uint32_t limitMs)
{
  return l.line.runUntil(limitMs, [&] { return l.rt.out.pulses != 0; });
}

static void expectOff(RtLink& l, uint32_t ms = 1000)
{
  while (ms--) {
    l.line.step();
    ASSERT_FALSE(l.rt.out.pulses);
    ASSERT_FALSE(l.rt.out.modules[1].supply);
  }
}

// An RT with both images and RF off, connected
struct ReadyLink : RtLink {
  explicit ReadyLink(const char* image = "basic") : RtLink(image)
  {
    call(*this, TestCall::MODULE_TYPE, 1, TEST_CROSSFIRE);
    images.calls = rt.calls;
    rt.startsRf = false;
    connectUi();
  }

  // The supply goes off now, as at the end of the pulses
  void beginDischarge()
  {
    call(*this, TestCall::STOP_PULSES);
    line.step();
  }

  void newSession()
  {
    ui.cfg.bootId++;
    ui.start(line.now);
  }

  void sendTable(uint8_t firstState, uint8_t secondState)
  {
    static const int16_t outputs[1] = {};
    LuamixTable table;
    table.add(0, firstState, outputs, 1);
    table.add(1, secondState, outputs, 1);
    ui.luamixOut(table);
  }
};

TEST(RtStartup, ImagesAloneDoNotStartRf)
{
  ReadyLink l;
  expectOff(l, 5000);
  l.expectSameImages();
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_LE(untilRf(l, 1000), 20u);
  l.line.run(50);
  EXPECT_TRUE(l.rt.out.modules[1].supply);
}

TEST(RtStartup, RefusedWithoutAnImage)
{
  for (uint8_t target : {TARGET_RADIO, TARGET_MODEL}) {
    RtLink l;
    l.connectUi();
    for (uint32_t modelId : {0u, TEST_MODEL_ID})
      EXPECT_EQ(l.startRf(modelId), STATUS_PRECONDITION);
    EXPECT_EQ(l.push(target), SYNC_OK);
    for (uint32_t modelId : {0u, TEST_MODEL_ID})
      EXPECT_EQ(l.startRf(modelId), STATUS_PRECONDITION);
    expectOff(l);
    EXPECT_EQ(l.push(target == TARGET_RADIO ? TARGET_MODEL : TARGET_RADIO),
              SYNC_OK);
    expectOff(l);
    EXPECT_EQ(l.startRf(), STATUS_OK);
    EXPECT_LE(untilRf(l, 1000), 20u);
  }
}

TEST(RtStartup, RefusedForAnotherModel)
{
  ReadyLink l;
  EXPECT_EQ(l.startRf(MODEL_B), STATUS_PRECONDITION);
  expectOff(l);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(l.startRf(), STATUS_PRECONDITION);
  expectOff(l);
  EXPECT_EQ(l.startRf(MODEL_B), STATUS_OK);
  EXPECT_LE(untilRf(l, 1000), 20u);
}

TEST(RtStartup, RefusedWithoutACalibration)
{
  ReadyLink l("uncalibrated");
  EXPECT_EQ(l.startRf(), STATUS_PRECONDITION);
  expectOff(l);
}

TEST(RtStartup, RefusedDuringACalibration)
{
  ReadyLink l;
  for (uint8_t step : {CALIB_STEP_MIDPOINT, CALIB_STEP_MOVE_STICKS}) {
    EXPECT_EQ(l.command(CMD_CALIB, step), STATUS_OK);
    EXPECT_EQ(l.startRf(), STATUS_PRECONDITION);
    expectOff(l);
  }
  EXPECT_EQ(l.command(CMD_CALIB, CALIB_STEP_START), STATUS_OK);
  expectOff(l);
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_LE(untilRf(l, 1000), 20u);
}

// With RF on it has no effect
TEST(RtStartup, RepeatedCommand)
{
  ReadyLink l;
  EXPECT_EQ(l.startRf(), STATUS_OK);
  untilRf(l, 1000);
  l.rt.afterStep = [&] { EXPECT_TRUE(l.rt.out.pulses); };
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  l.line.run(500);
  l.rt.afterStep = nullptr;
  // Nothing of it is left for the time after the pulses
  call(l, TestCall::STOP_PULSES);
  l.line.step();
  l.sendTable(LUAMIX_OK, LUAMIX_OK);
  l.line.run(50);
  expectOff(l);
}

// ---- A command that waits

TEST(RtStartup, WaitsUntilTheModulesAreDischarged)
{
  ReadyLink l;
  const uint32_t from = l.line.now;
  l.beginDischarge();
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_LT(l.line.now - from, 100u);
  untilRf(l, 1000);
  EXPECT_GE(l.line.now - from, DISCHARGE_MS);
  EXPECT_LE(l.line.now - from, DISCHARGE_MS + 20);
}

TEST(RtStartup, ModelSwitchEndsTheWait)
{
  ReadyLink l;
  l.beginDischarge();
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  expectOff(l);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);  // back again
  expectOff(l);
}

TEST(RtStartup, CalibrationEndsTheWait)
{
  ReadyLink l;
  l.beginDischarge();
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_EQ(l.command(CMD_CALIB, CALIB_STEP_MIDPOINT), STATUS_OK);
  l.line.run(50);
  EXPECT_EQ(l.command(CMD_CALIB, CALIB_STEP_START), STATUS_OK);
  expectOff(l);
}

TEST(RtStartup, LinkResetEndsTheWait)
{
  ReadyLink l;
  l.beginDischarge();
  EXPECT_EQ(l.startRf(), STATUS_OK);
  l.newSession();
  expectOff(l);
}

// The loss is noticed later than the end of the discharge, so this command
// waits for the scripts
TEST(RtStartup, LossOfTheUiEndsTheWait)
{
  ReadyLink l;
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  l.ui.loopRuns = false;
  l.line.runUntil(10000, [&] { return !l.rt.out.uiLink; });
  ASSERT_FALSE(l.rt.out.uiLink);
  l.ui.loopRuns = true;
  l.line.runUntil(2000, [&] { return l.rt.out.uiLink != 0; });
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
  l.sendTable(LUAMIX_OK, LUAMIX_OK);
  expectOff(l);
}

TEST(RtStartup, RebootEndsTheWait)
{
  ReadyLink l;
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  l.sendCmd(CmdReboot{CMD_REBOOT, 0, 0});
  l.line.run(50);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  // Its result does not arrive, so the RT waits some time before the reset
  l.line.lose = [](Direction dir, uint8_t) { return dir == RT_TO_UI; };
  l.line.run(1020);
  ASSERT_FALSE(l.rt.ended);
  for (int ms = 0; ms < 400 && !l.rt.ended; ms++) {
    l.sendTable(LUAMIX_OK, LUAMIX_OK);
    l.line.step();
    ASSERT_FALSE(l.rt.out.pulses);
  }
  EXPECT_TRUE(l.rt.ended);
}

// ---- Mixer scripts

TEST(RtStartup, WaitsForAllScriptsOfTheTable)
{
  ReadyLink l;
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  expectOff(l, 5000);
  l.sendTable(LUAMIX_OK, LUAMIX_NOT_RUN);
  expectOff(l);
  l.sendTable(LUAMIX_NOT_RUN, LUAMIX_OK);
  expectOff(l);
  l.sendTable(LUAMIX_OK, LUAMIX_OK);
  EXPECT_LE(untilRf(l, 1000), 25u);
}

// A script with an error or without a file does not hold RF back
TEST(RtStartup, FailedScripts)
{
  for (uint8_t state : {1, 2, 3, 254}) {
    ReadyLink l;
    EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
    l.sendTable(state, LUAMIX_OK);
    EXPECT_LE(untilRf(l, 1000), 25u) << (int)state;
  }
}

TEST(RtStartup, TableBeforeTheCommand)
{
  ReadyLink l;
  l.sendTable(LUAMIX_OK, LUAMIX_OK);
  l.line.run(100);
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  EXPECT_LE(untilRf(l, 1000), 20u);
  // That of the old model does not count
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(l.startRf(MODEL_B, true), STATUS_OK);
  expectOff(l);
  l.sendTable(LUAMIX_OK, LUAMIX_OK);
  EXPECT_LE(untilRf(l, 1000), 25u);
}

// The app has started again, and its scripts have not run yet
TEST(RtStartup, TableOfTheAppBefore)
{
  ReadyLink l;
  l.sendTable(LUAMIX_OK, LUAMIX_OK);
  l.line.run(100);
  l.newSession();
  l.line.run(3000);
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  expectOff(l);
  l.sendTable(LUAMIX_OK, LUAMIX_OK);
  EXPECT_LE(untilRf(l, 1000), 25u);
}

TEST(RtStartup, LastCommandCounts)
{
  ReadyLink l;
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  expectOff(l);
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_LE(untilRf(l, 1000), 20u);

  l.beginDischarge();
  EXPECT_EQ(l.startRf(), STATUS_OK);
  EXPECT_EQ(l.startRf(TEST_MODEL_ID, true), STATUS_OK);
  expectOff(l);
}

// ---- Around the start of the pulses

TEST(RtStartup, NoInstantTrimAtTheStart)
{
  for (int start : {0, 1}) {
    RtLink l("checks");
    l.rt.startsRf = false;
    l.rt.in.analogs[0] = 1000;
    if (start) l.rt.in.switches[TEST_SW_TRIM] = 2;
    l.connectUi();
    l.line.run(5000);
    EXPECT_EQ(l.startRf(), STATUS_OK);
    l.line.run(1000);
    l.rt.in.switches[TEST_SW_TRIM] = 2;
    l.line.run(1000);
    if (start)
      EXPECT_EQ(l.rt.out.trim, 0);  // was active at the start
    else
      EXPECT_NE(l.rt.out.trim, 0);
  }
}

TEST(RtStartup, FlightResetWithTheThrottleUp)
{
  RtLink l("checks");
  l.connectUi();
  l.rt.in.analogs[TEST_THROTTLE_INPUT] = 2048;
  l.line.run(300);
  l.rt.afterStep = [&] { EXPECT_TRUE(l.rt.out.pulses); };
  EXPECT_EQ(l.command(Cmd{CMD_FLIGHT_RESET, 0}), STATUS_OK);
  l.rt.in.switches[TEST_SW_RESET] = 2;
  l.line.run(1000);
  l.rt.afterStep = nullptr;
}

// ---- Nothing else starts RF

struct RandomStarts : StoreTest {
  std::mt19937 rng{(uint32_t)GTEST_FLAG_GET(random_seed)};
  // What the RT must have
  uint32_t activeModel = 0;
  bool hasRadio = false;
  bool calibrating = false;
  bool mayStart = false;  // since a command for the active model
  bool wasOn = false;

  int random(int n) { return rng() % n; }
  bool isReady() const { return hasRadio && activeModel && !calibrating; }

  void check()
  {
    if (l->rfOn()) {
      EXPECT_TRUE(isReady());
      EXPECT_TRUE(wasOn || mayStart);
      mayStart = false;
    }
    wasOn = l->rfOn();
  }

  void run(uint32_t ms)
  {
    while (ms--) {
      l->line.step();
      check();
    }
  }

  void begin(int cause)
  {
    start(cause);
    l->rt.in.analogs[TEST_THROTTLE_INPUT] = random(4096);
    mayStart = calibrating = false;
    if (cause == STEP_POWER_ON || !wasOn) {
      activeModel = 0;
      hasRadio = wasOn = false;
    }
    runUntilConnected();
  }

  void runUntilConnected()
  {
    for (int ms = 0; ms < 2500 && !(l->ui.link.up() && l->rt.out.uiLink); ms++)
      run(1);
    ASSERT_TRUE(l->rt.out.uiLink);
  }

  void push(uint8_t target)
  {
    const uint32_t modelId = random(3) ? MODEL_A : MODEL_B;
    const bool valid = random(10);
    const bool isSwitch = target == TARGET_MODEL && modelId != activeModel;
    if (target == TARGET_MODEL)
      l->breakModel(!valid);
    else
      l->images.set(FIELD_FLEX_INPUT, 0, valid ? 255 : 200);
    l->startPush(target, modelId);
    if (isSwitch) mayStart = false;
    for (int ms = 0; ms < 2100 && l->ui.waiting(); ms++) run(1);
    ASSERT_FALSE(l->ui.waiting());
    if (isSwitch) activeModel = valid ? modelId : 0;
    if (target == TARGET_RADIO && valid) hasRadio = true;
    run(250);  // not more than 5 in a second
  }

  void command()
  {
    const uint32_t modelId = random(3) ? activeModel : MODEL_C;
    const bool expected = isReady() && modelId == activeModel;
    if (expected) mayStart = true;
    EXPECT_EQ(l->startRf(modelId), expected ? STATUS_OK : STATUS_PRECONDITION);
    check();
    run(random(2) ? 10 : 300);
  }

  void calibrate()
  {
    const bool begins = !calibrating;
    // The pulses go on: the menu is only a menu
    EXPECT_EQ(
        l->command(CMD_CALIB, begins ? CALIB_STEP_MIDPOINT : CALIB_STEP_START),
        STATUS_OK);
    calibrating = begins && !l->rfOn();
    if (begins && l->rfOn()) {
      EXPECT_EQ(l->command(CMD_CALIB, CALIB_STEP_START), STATUS_OK);
    }
    if (begins) mayStart = false;
    run(20);
  }
};

TEST_F(RandomStarts, OnlyByTheCommandOrAfterAReset)
{
  int starts = 0;
  begin(STEP_POWER_ON);
  for (int i = 0; i < 400 && !HasFatalFailure() && !HasFailure(); i++) {
    SCOPED_TRACE(i);
    const bool before = wasOn;
    switch (random(9)) {
      case 0:
        push(TARGET_RADIO);
        break;
      case 1:
      case 2:
        push(TARGET_MODEL);
        break;
      case 3:
      case 4:
      case 5:
        command();
        break;
      case 6:
        calibrate();
        break;
      case 7:
        l->ui.cfg.bootId++;
        l->ui.start(l->line.now);
        mayStart = false;
        runUntilConnected();
        // Only a loss of the UI ends a calibration
        if (calibrating) calibrate();
        break;
      case 8: {
        const int cause = random(3) ? STEP_WATCHDOG : STEP_POWER_ON;
        end();
        begin(cause);
        break;
      }
    }
    starts += !before && wasOn;
  }
  EXPECT_GT(starts, 5);
}
