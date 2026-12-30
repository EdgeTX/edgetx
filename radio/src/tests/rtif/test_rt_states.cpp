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

// The states that a command starts and that end with the UI: module mode and
// calibration. The restart of a module, and the alarms while the UI is absent.

#include "crossfire_modules.h"
#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

enum ModuleType {
  TYPE_ISRM = 3,
  TYPE_MULTI = 6,
  TYPE_R9M_ACCESS = 8,
  TYPE_XJT_LITE = 14,
  TYPE_DSMP = 17,
};

enum ModuleMode {
  MODE_NORMAL = 0,
  MODE_REGISTER = 4,
  MODE_BIND = 5,
  MODE_RANGECHECK = 7,
  MODE_AUTHENTICATION = 9,
  MODE_LAST = 10,
};

static void call(RtProcess& rt, uint8_t type, uint8_t index, int32_t value,
                 uint8_t part = 0)
{
  rt.calls.push_back({type, index, part, value, {}});
}

static int setMode(RtLink& l, uint8_t module, uint8_t mode)
{
  return l.command(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, module, mode});
}

static int calibrate(RtLink& l, uint8_t step)
{
  return l.command(CMD_CALIB, step);
}

static uint8_t modeOf(RtLink& l, uint8_t module)
{
  l.line.run(200);  // the next ST_SLOW
  return l.ui.slow.modules[module].mode;
}

// Until the UI is lost, returns the time
static uint32_t untilLost(RtLink& l)
{
  return l.line.runUntil(10000, [&] { return !l.rt.out.uiLink; });
}

// ---- Module mode

TEST(RtStates, ModuleModes)
{
  static constexpr struct {
    uint8_t type;
    uint8_t subType;
    uint8_t mode;
    uint8_t status;
  } CASES[] = {
      {TEST_CROSSFIRE, 0, MODE_BIND, STATUS_OK},
      {TYPE_ISRM, 1, MODE_BIND, STATUS_OK},
      {TYPE_ISRM, 1, MODE_RANGECHECK, STATUS_OK},
      {TYPE_ISRM, 0, MODE_BIND, STATUS_UNSUPPORTED},
      {TYPE_ISRM, 0, MODE_RANGECHECK, STATUS_OK},
      {TYPE_R9M_ACCESS, 0, MODE_BIND, STATUS_UNSUPPORTED},
      {TYPE_XJT_LITE, 0, MODE_BIND, STATUS_OK},
  };
  for (const auto& c : CASES) {
    RtLink l("basic");
    call(l.rt, TestCall::MODULE_TYPE, 0, c.type, c.subType);
    l.connectUi();
    EXPECT_EQ(setMode(l, 0, c.mode), c.status) << (int)c.type;
    EXPECT_EQ(modeOf(l, 0), c.status ? 0 : c.mode) << (int)c.type;
    EXPECT_EQ(setMode(l, 0, MODE_NORMAL), STATUS_OK);
    EXPECT_EQ(modeOf(l, 0), MODE_NORMAL);
  }
}

TEST(RtStates, OtherModesChangeNothing)
{
  RtLink l("basic");
  call(l.rt, TestCall::MODULE_TYPE, 1, TYPE_R9M_ACCESS);
  l.connectUi();
  l.line.run(500);
  int frames = 0;
  l.rt.afterStep = [&] { frames += !l.rt.moduleTx[1].empty(); };
  for (uint8_t mode = 1; mode <= MODE_LAST; mode++) {
    if (mode == MODE_RANGECHECK) continue;
    frames = 0;
    EXPECT_EQ(setMode(l, 1, mode), STATUS_UNSUPPORTED) << (int)mode;
    EXPECT_EQ(modeOf(l, 1), MODE_NORMAL) << (int)mode;
    EXPECT_GT(frames, 20) << (int)mode;
  }
}

TEST(RtStates, NothingStartsBeforeTheUiIsPresent)
{
  RtLink l("basic");
  l.connect();
  ASSERT_FALSE(l.rt.out.uiLink);
  EXPECT_EQ(setMode(l, 0, MODE_BIND), STATUS_PRECONDITION);
  EXPECT_EQ(setMode(l, 0, MODE_RANGECHECK), STATUS_PRECONDITION);
  EXPECT_EQ(setMode(l, 0, MODE_NORMAL), STATUS_OK);
  EXPECT_EQ(calibrate(l, CALIB_STEP_MIDPOINT), STATUS_PRECONDITION);
  EXPECT_EQ(calibrate(l, CALIB_STEP_START), STATUS_OK);
  EXPECT_FALSE(l.rt.out.uiLink);
  EXPECT_EQ(modeOf(l, 0), MODE_NORMAL);
}

TEST(RtStates, RangeCheckEndsAfterAMinute)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(setMode(l, 1, MODE_RANGECHECK), STATUS_OK);
  EXPECT_EQ(setMode(l, 0, MODE_BIND), STATUS_OK);
  l.line.run(59500);
  EXPECT_EQ(modeOf(l, 1), MODE_RANGECHECK);
  l.line.run(500);
  EXPECT_EQ(modeOf(l, 1), MODE_NORMAL);
  EXPECT_EQ(modeOf(l, 0), MODE_BIND);
}

TEST(RtStates, BindStatusOfAMultiModule)
{
  RtLink l("basic");
  call(l.rt, TestCall::MODULE_TYPE, 1, TYPE_MULTI);
  l.connectUi();
  l.line.run(3500);  // the scan for protocols, without an answer
  EXPECT_EQ(setMode(l, 1, MODE_BIND), STATUS_OK);
  EXPECT_EQ(l.read().bindStatus[1], 1);
  EXPECT_EQ(setMode(l, 1, MODE_NORMAL), STATUS_OK);
  EXPECT_EQ(l.read().bindStatus[1], 0);

  EXPECT_EQ(setMode(l, 1, MODE_BIND), STATUS_OK);
  call(l.rt, TestCall::BIND_STATUS, 1, 2);
  l.line.run(200);
  const auto events = l.all(MSG_EV_MODULE);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(RtLink::as<EvModule>(events[0]).module, 1);
  EXPECT_EQ(l.read().bindStatus[1], 0);
}

TEST(RtStates, BindStatusWithoutTheUi)
{
  RtLink l("basic");
  l.line.lose = [](Direction, uint8_t) { return true; };
  call(l.rt, TestCall::MODULE_TYPE, 1, TYPE_MULTI);
  call(l.rt, TestCall::BIND_STATUS, 1, 2);
  l.line.run(100);
  l.line.lose = nullptr;
  l.connectUi();
  EXPECT_EQ(l.read().bindStatus[1], 0);
  EXPECT_TRUE(l.all(MSG_EV_MODULE).empty());
}

// ---- End of the UI

TEST(RtStates, ShortHangOfTheUiEndsNothing)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(setMode(l, 1, MODE_BIND), STATUS_OK);
  l.ui.loopRuns = false;
  for (int ms = 0; ms < 2000; ms++) {
    l.line.run(1);
    ASSERT_TRUE(l.rt.out.uiLink);
  }
  EXPECT_EQ(modeOf(l, 1), MODE_BIND);
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}

TEST(RtStates, LongHangOfTheUi)
{
  constexpr int TELEMETRY_LOST = 11;
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(setMode(l, 1, MODE_BIND), STATUS_OK);
  l.ui.loopRuns = false;
  EXPECT_LE(untilLost(l), 5060u);
  EXPECT_EQ(modeOf(l, 1), MODE_NORMAL);
  call(l.rt, TestCall::AUDIO_EVENT, TELEMETRY_LOST, 1);
  l.line.run(4000);
  EXPECT_EQ(l.rt.out.patterns[14], 1);

  l.ui.loopRuns = true;
  l.line.run(200);
  l.ui.loopRuns = false;
  l.line.run(3000);
  EXPECT_FALSE(l.rt.out.uiLink);
  l.ui.loopRuns = true;
  EXPECT_LE(l.line.runUntil(2000, [&] { return l.rt.out.uiLink != 0; }), 1060u);
  EXPECT_EQ(modeOf(l, 1), MODE_NORMAL);
}

TEST(RtStates, RestartOfTheUi)
{
  for (bool newBootId : {true, false}) {
    RtLink l("basic");
    l.connectUi();
    EXPECT_EQ(setMode(l, 1, MODE_BIND), STATUS_OK);
    l.ui.uiState = UI_STARTING;
    l.ui.loopRuns = false;
    if (newBootId) {
      l.ui.cfg.bootId += 0x100;
      l.ui.start(l.line.now);
    }
    EXPECT_LE(untilLost(l), newBootId ? 60u : 5060u);
    EXPECT_EQ(modeOf(l, 1), MODE_NORMAL);
    l.line.run(3000);
    EXPECT_FALSE(l.rt.out.uiLink);
    l.ui.uiState = UI_RUNNING;
    l.ui.loopRuns = true;
    const uint32_t ms =
        l.line.runUntil(2000, [&] { return l.rt.out.uiLink != 0; });
    EXPECT_GE(ms, 950u);
    EXPECT_LE(ms, 1060u);
  }
}

// The RT itself has set it, so that no frame follows too early
TEST(RtStates, AuthenticationDoesNotEndWithTheUi)
{
  RtLink l("uncalibrated");  // the mixer would end it
  l.connectUi();
  call(l.rt, TestCall::MODULE_MODE, 1, MODE_AUTHENTICATION);
  l.ui.loopRuns = false;
  untilLost(l);
  ASSERT_FALSE(l.rt.out.uiLink);
  EXPECT_EQ(modeOf(l, 1), MODE_AUTHENTICATION);
}

// ---- Restart of a module

// Counts the time without pulses, and without supply of the external module
struct RestartWatch {
  int noPulsesMs = 0;
  int noSupplyMs = 0;
  explicit RestartWatch(RtLink& l)
  {
    l.rt.afterStep = [this, &l] {
      noPulsesMs += !l.rt.out.pulses;
      noSupplyMs += !l.rt.out.modules[1].supply;
    };
  }
};

TEST(RtStates, AbortedBindRestartsADsmpModule)
{
  static constexpr struct {
    uint8_t type;
    uint8_t mode;
    bool restart;
  } CASES[] = {{TYPE_DSMP, MODE_BIND, true},
               {TYPE_DSMP, MODE_RANGECHECK, false},
               {TEST_CROSSFIRE, MODE_BIND, false}};
  for (const auto& c : CASES) {
    RtLink l("basic");
    call(l.rt, TestCall::MODULE_TYPE, 1, c.type);
    l.connectUi();
    EXPECT_EQ(setMode(l, 1, c.mode), STATUS_OK);
    RestartWatch watch(l);
    l.ui.loopRuns = false;
    untilLost(l);
    EXPECT_EQ(modeOf(l, 1), MODE_NORMAL) << (int)c.type;
    l.line.run(1000);
    EXPECT_NEAR(watch.noPulsesMs, c.restart ? 201 : 0, c.restart ? 10 : 0)
        << (int)c.type;
    EXPECT_TRUE(l.rt.out.pulses);
  }
}

TEST(RtStates, RestartModule)
{
  RtLink l("basic");
  call(l.rt, TestCall::MODULE_TYPE, 1, TEST_CROSSFIRE);
  l.connectUi();
  l.line.run(500);
  RestartWatch watch(l);
  EXPECT_EQ(l.command(CMD_RESTART_MODULE, 1), STATUS_OK);
  l.line.run(500);
  EXPECT_GE(watch.noSupplyMs, 200);
  EXPECT_LE(watch.noSupplyMs, 230);
  EXPECT_TRUE(l.rt.out.modules[1].supply);
  l.line.run(1000);
  EXPECT_LE(watch.noSupplyMs, 230);  // once
}

// Two in one period, and the watchdog is content
TEST(RtStates, RestartBothModules)
{
  RtLink l("basic");
  CrossfireModules modules(l.rt);
  l.connectUi();
  for (uint8_t module : {0, 1}) {
    const CmdOneArg cmd = {CMD_RESTART_MODULE, module, module};
    EXPECT_TRUE(l.ui.link.send(MSG_CMD, &cmd, sizeof(cmd)));
  }
  l.line.run(30);
  int frames = 0;
  for (int ms = 0; ms < 340; ms++) {
    l.line.run(1);
    frames += l.rt.out.modules[0].supply && l.rt.out.modules[1].supply;
    ASSERT_FALSE(l.rt.out.watchdogReset);
  }
  EXPECT_EQ(frames, 0);
  const int before = modules.channelFrames[0];
  l.line.run(500);
  EXPECT_GT(modules.channelFrames[0], before + 50);
  EXPECT_TRUE(l.rt.out.modules[1].supply);
}

// A push that starts then would have to wait until the end
TEST(RtStates, NoReliableMessageDuringARestart)
{
  RtLink l("basic");
  call(l.rt, TestCall::MODULE_TYPE, 1, TEST_CROSSFIRE);
  l.connectUi();
  l.line.run(500);
  EXPECT_EQ(l.command(CMD_RESTART_MODULE, 1), STATUS_OK);
  l.line.runUntil(100, [&] { return !l.rt.out.modules[1].supply; });
  const uint8_t token = l.sendCmd(CmdOneArg{CMD_SUBSCRIBE, 0, SUB_ANAS});
  while (!l.rt.out.modules[1].supply) {
    l.line.run(1);
    ASSERT_EQ(l.result(token), -1);
    ASSERT_TRUE(l.rt.out.uiLink);
  }
  l.line.run(300);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}

TEST(RtStates, NoRestartDuringAHold)
{
  RtLink l("checks");
  call(l.rt, TestCall::MODULE_TYPE, 1, TEST_CROSSFIRE);
  call(l.rt, TestCall::SET_FAILSAFE, 0, 123);
  l.rt.in.analogs[TEST_CHECKED_POT] = 2 * testCalib(TEST_CHECKED_POT).mid;
  l.connectUi();
  ASSERT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  EXPECT_EQ(l.command(CMD_RESTART_MODULE, 1), STATUS_PRECONDITION);
  EXPECT_EQ(l.command(CMD_FAILSAFE_CAPTURE, 1), STATUS_PRECONDITION);
  EXPECT_EQ(l.command(CmdTrimOp{CMD_TRIM_OP, 0, TRIM_OP_MOVE_TRIMS, 0}),
            STATUS_PRECONDITION);
  l.line.run(500);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_FALSE(l.rt.out.modules[1].supply);
  EXPECT_EQ(l.read().failsafe[0], 123);

  l.rt.in.analogs[TEST_THROTTLE_INPUT] = 0;
  l.line.runUntil(1000, [&] { return l.rt.out.modules[1].supply != 0; });
  RestartWatch watch(l);
  l.line.run(1000);
  EXPECT_EQ(watch.noSupplyMs, 0);
}

// ---- Calibration

struct CalibResult {
  int16_t mid, neg, pos;
};

static CalibResult calibOf(RtLink& l, int input)
{
  const int16_t* c = l.read().calib[input];
  return {c[0], c[1], c[2]};
}

static void expectOldCalib(RtLink& l, uint16_t chkSum)
{
  for (int i = 0; i < 4; i++) {
    const CalibResult c = calibOf(l, i);
    EXPECT_EQ(c.mid, testCalib(i).mid);
    EXPECT_EQ(c.neg, testCalib(i).spanNeg);
    EXPECT_EQ(c.pos, testCalib(i).spanPos);
  }
  EXPECT_EQ(l.rt.data.chkSum, chkSum);
}

// New middle and ends for stick 1; the last step stays to be done
static void measure(RtLink& l)
{
  l.rt.in.analogs[0] = 2100;
  l.line.run(500);
  EXPECT_EQ(calibrate(l, CALIB_STEP_MIDPOINT), STATUS_OK);
  l.line.run(100);
  EXPECT_EQ(calibrate(l, CALIB_STEP_MOVE_STICKS), STATUS_OK);
  l.rt.in.analogs[0] = 100;
  l.line.run(500);
  l.rt.in.analogs[0] = 3900;
  l.line.run(500);
  EXPECT_NEAR(calibOf(l, 0).mid, 1050, 5);
}

TEST(RtStates, NewCalibration)
{
  RtLink l("uncalibrated");
  l.connectUi();
  l.line.run(500);
  EXPECT_FALSE(l.rt.out.pulses);
  const uint16_t chkSum = l.read().chkSum;
  measure(l);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(calibrate(l, CALIB_STEP_STORE), STATUS_OK);
  l.line.run(100);
  EXPECT_NE(l.read().chkSum, chkSum);
  EXPECT_NEAR(calibOf(l, 0).pos, 900, 20);
  EXPECT_TRUE(l.rt.out.pulses);
  // It is over: no abort, and a new one can start
  EXPECT_EQ(calibrate(l, CALIB_STEP_START), STATUS_OK);
  EXPECT_NEAR(calibOf(l, 0).pos, 900, 20);
  EXPECT_EQ(calibrate(l, CALIB_STEP_MIDPOINT), STATUS_OK);
}

TEST(RtStates, CalibrationStepsInOrder)
{
  RtLink l("basic");
  l.connectUi();
  static constexpr struct {
    uint8_t step;
    uint8_t status;
  } STEPS[] = {
      {CALIB_STEP_MOVE_STICKS, STATUS_PRECONDITION},
      {CALIB_STEP_STORE, STATUS_PRECONDITION},
      {CALIB_STEP_START, STATUS_OK},
      {CALIB_STEP_MIDPOINT, STATUS_OK},
      {CALIB_STEP_MIDPOINT, STATUS_PRECONDITION},
      {CALIB_STEP_STORE, STATUS_PRECONDITION},
      {CALIB_STEP_MOVE_STICKS, STATUS_OK},
      {CALIB_STEP_MOVE_STICKS, STATUS_PRECONDITION},
      {CALIB_STEP_MIDPOINT, STATUS_PRECONDITION},
      {CALIB_STEP_START, STATUS_OK},
      {CALIB_STEP_STORE, STATUS_PRECONDITION},
      {CALIB_STEP_MIDPOINT, STATUS_OK},
  };
  for (const auto& s : STEPS) EXPECT_EQ(calibrate(l, s.step), s.status);
}

TEST(RtStates, AbortedCalibration)
{
  enum End { BY_COMMAND, BY_TIME, BY_UI_LOSS };
  for (End end : {BY_COMMAND, BY_TIME, BY_UI_LOSS}) {
    RtLink l("basic");
    l.connectUi();
    const uint16_t chkSum = l.read().chkSum;
    measure(l);
    switch (end) {
      case BY_COMMAND:
        EXPECT_EQ(calibrate(l, CALIB_STEP_START), STATUS_OK);
        break;
      case BY_TIME:
        l.line.run(118000);
        EXPECT_NEAR(calibOf(l, 0).mid, 1050, 5);
        l.line.run(2000);
        break;
      case BY_UI_LOSS:
        l.ui.cfg.bootId += 0x100;
        l.ui.start(l.line.now);
        l.line.run(3000);
        break;
    }
    EXPECT_EQ(calibrate(l, CALIB_STEP_STORE), STATUS_PRECONDITION);
    expectOldCalib(l, chkSum);
    EXPECT_TRUE(l.rt.out.pulses);
  }
}

// The throttle passes the position of its warning while the sticks move
TEST(RtStates, NoStartDuringACalibration)
{
  RtLink l("checks");
  l.rt.in.analogs[TEST_CHECKED_POT] = 2 * testCalib(TEST_CHECKED_POT).mid;
  l.connectUi();
  ASSERT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  EXPECT_EQ(calibrate(l, CALIB_STEP_MIDPOINT), STATUS_OK);
  l.rt.in.analogs[TEST_THROTTLE_INPUT] = 0;
  l.line.run(1000);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(calibrate(l, CALIB_STEP_START), STATUS_OK);
  l.line.run(100);
  EXPECT_TRUE(l.rt.out.pulses);
}

// ---- Alarms

static int alarmsHeard(RtLink& l)
{
  const int before = l.rt.out.patterns[14];
  for (int alarm : TEST_ALARMS) call(l.rt, TestCall::AUDIO_EVENT, alarm, 1);
  l.line.run(1);
  return l.rt.out.patterns[14] - before;
}

static constexpr int ALL_ALARMS = sizeof(TEST_ALARMS) / sizeof(TEST_ALARMS[0]);

TEST(RtStates, AlarmsWhileTheUiCannotShowThem)
{
  {
    RtLink l("basic");
    l.connect();  // not yet present
    EXPECT_EQ(alarmsHeard(l), ALL_ALARMS);
    l.connectUi();
    EXPECT_EQ(alarmsHeard(l), 0);
    l.line.lose = [](Direction, uint8_t) { return true; };
    untilLost(l);
    EXPECT_EQ(alarmsHeard(l), ALL_ALARMS);
  }
  {
    RtLink l("basic");
    l.ui.cfg.buildId[0] ^= 1;
    l.connectUi(false);
    EXPECT_EQ(alarmsHeard(l), ALL_ALARMS);
  }
  {
    // Only the direction to the RT works: the RT resets the link in the end
    RtLink l("basic");
    l.connectUi();
    l.line.lose = [](Direction dir, uint8_t) { return dir == RT_TO_UI; };
    call(l.rt, TestCall::AUDIO_EVENT, TEST_ALARMS[0], 1);
    l.line.run(3000);
    EXPECT_TRUE(l.rt.out.uiLink);
    EXPECT_EQ(alarmsHeard(l), ALL_ALARMS);
  }
}

TEST(RtStates, OnlyAlarmsAndOnlyWithSound)
{
  RtLink l("basic");
  for (int sound = 1; sound < TEST_ALARMS[ALL_ALARMS - 1]; sound++) {
    if (std::count(std::begin(TEST_ALARMS), std::end(TEST_ALARMS), sound))
      continue;
    call(l.rt, TestCall::AUDIO_EVENT, sound, 1);
  }
  l.line.run(10);
  EXPECT_EQ(l.rt.out.patterns[14], 0);
  call(l.rt, TestCall::BEEP_MODE, 0, -2);  // quiet
  EXPECT_EQ(alarmsHeard(l), 0);
  call(l.rt, TestCall::BEEP_MODE, 0, -1);  // alarms: not the timers
  EXPECT_EQ(alarmsHeard(l), ALL_ALARMS - 3);
}

// By the alarms themselves
TEST(RtStates, AlarmsWithoutAUi)
{
  RtProcess rt("basic");
  rt.in.switches[TEST_SW_TIMERS] = 2;
  rt.run((TEST_COUNTDOWN_START + 3) * 1000);
  EXPECT_EQ(rt.out.patterns[14], 1);
  rt.in.battery = 60;
  rt.run(60000);
  EXPECT_GE(rt.out.patterns[14], 2);
}
