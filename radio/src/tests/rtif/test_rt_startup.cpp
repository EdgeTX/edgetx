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

// The startup warnings: what keeps the pulses off, and what ends a hold

#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

static constexpr uint8_t ALL_HOLDS = HOLD_THROTTLE | HOLD_SWITCHES | HOLD_POTS;

static void setThrottle(RtProcess& rt, bool up)
{
  rt.in.analogs[TEST_THROTTLE_INPUT] = up ? 2048 : 0;
}

static void setPot(RtProcess& rt, bool wrong)
{
  rt.in.analogs[TEST_CHECKED_POT] =
      wrong ? 0 : 2 * testCalib(TEST_CHECKED_POT).mid;
}

// The model wants switch 1 up
static void setSwitch(RtProcess& rt, bool wrong) { rt.in.switches[0] = wrong; }

static void call(RtProcess& rt, uint8_t type, uint8_t index, int32_t value)
{
  rt.calls.push_back({type, index, 0, value, {}});
}

// Sets the positions so that exactly these holds begin at the start
static void prepare(RtProcess& rt, uint8_t holds)
{
  call(rt, TestCall::WARN_SWITCH, 0, 1);
  setThrottle(rt, holds & HOLD_THROTTLE);
  setSwitch(rt, holds & HOLD_SWITCHES);
  setPot(rt, holds & HOLD_POTS);
}

static void expectOff(const RtProcess& rt, uint8_t holds)
{
  EXPECT_EQ(rt.out.startupHold, holds);
  EXPECT_FALSE(rt.out.pulses);
  EXPECT_FALSE(rt.out.modules[1].supply);
}

static void expectOn(const RtProcess& rt)
{
  EXPECT_EQ(rt.out.startupHold, 0);
  EXPECT_TRUE(rt.out.pulses);
}

// Of the holds. The others were for the time before the first push.
static int patternCount(const RtProcess& rt)
{
  return rt.out.patterns[1] + rt.out.patterns[2] + rt.out.patterns[3];
}

// The pulses start again, as after a model change, with these holds
static void restart(RtProcess& rt, uint8_t holds)
{
  prepare(rt, 0);
  rt.run(300);
  expectOn(rt);
  prepare(rt, holds);
  call(rt, TestCall::STOP_PULSES, 0, 0);
}

TEST(RtStartup, WithoutWarningsAfterTheTimeWithoutSupply)
{
  RtProcess rt("checks");
  restart(rt, 0);
  rt.step();
  uint32_t ms = 0;
  while (ms < 1000 && !rt.out.pulses) {
    rt.step();
    ms++;
  }
  EXPECT_GE(ms, 200u);
  EXPECT_LE(ms, 220u);
  EXPECT_EQ(patternCount(rt), 0);
}

TEST(RtStartup, EachWarningKeepsRfOffUntilItEnds)
{
  for (uint8_t hold : {HOLD_THROTTLE, HOLD_SWITCHES, HOLD_POTS}) {
    RtProcess rt("checks");
    prepare(rt, hold);
    rt.run(5000);
    expectOff(rt, hold);
    // Once, by the number of the bit
    EXPECT_EQ(patternCount(rt), 1);
    EXPECT_EQ(rt.out.patterns[hold == HOLD_THROTTLE   ? 1
                              : hold == HOLD_SWITCHES ? 2
                                                      : 3],
              1);
    prepare(rt, 0);
    rt.run(30);
    expectOn(rt);
    prepare(rt, ALL_HOLDS);
    rt.run(1000);
    expectOn(rt);
  }
}

TEST(RtStartup, PatternOfTheFirstHold)
{
  RtProcess rt("checks");
  prepare(rt, ALL_HOLDS);
  rt.run(1000);
  expectOff(rt, ALL_HOLDS);
  EXPECT_EQ(patternCount(rt), 1);
  setThrottle(rt, false);
  rt.run(1000);
  setSwitch(rt, false);
  rt.run(1000);
  EXPECT_EQ(rt.out.patterns[1], 1);
  EXPECT_EQ(rt.out.patterns[2], 1);
  EXPECT_EQ(rt.out.patterns[3], 1);
}

TEST(RtStartup, PatternsFollowTheSoundSetting)
{
  RtProcess rt("checks");
  call(rt, TestCall::BEEP_MODE, 0, -2);  // quiet
  prepare(rt, ALL_HOLDS);
  rt.run(1000);
  expectOff(rt, ALL_HOLDS);
  EXPECT_EQ(patternCount(rt), 0);
}

TEST(RtStartup, NothingToCheckWithoutAModel)
{
  RtLink l;
  prepare(l.rt, ALL_HOLDS);
  l.connectUi();
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  l.line.run(1000);
  expectOff(l.rt, 0);
  EXPECT_EQ(patternCount(l.rt), 0);
  EXPECT_EQ(l.rt.out.patterns[6], 1);
  EXPECT_TRUE(l.ui.state.throttleOk);
}

TEST(RtStartup, ThrottleOk)
{
  RtLink l("checks");
  prepare(l.rt, HOLD_THROTTLE);
  l.connectUi();
  l.line.run(1000);
  EXPECT_FALSE(l.ui.state.throttleOk);
  EXPECT_EQ(l.ui.fast.startupHold, HOLD_THROTTLE);
  for (bool up : {false, true}) {  // also while the pulses run
    setThrottle(l.rt, up);
    l.line.run(1000);
    EXPECT_EQ(l.ui.state.throttleOk, !up);
    EXPECT_EQ(l.ui.fast.startupHold, 0);
    EXPECT_TRUE(l.rt.out.pulses);
  }
}

// The throttle does not count without a calibration, the switches do
TEST(RtStartup, NotCalibrated)
{
  RtLink l("uncalibrated");
  call(l.rt, TestCall::THROTTLE_WARNING, 0, 1);
  prepare(l.rt, HOLD_THROTTLE | HOLD_SWITCHES);
  l.connectUi();
  l.line.run(1000);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.ui.fast.startupHold, HOLD_SWITCHES);
  EXPECT_TRUE(l.ui.state.throttleOk);
  setSwitch(l.rt, false);
  l.line.run(1000);
  expectOff(l.rt, 0);
}

// ---- Commands

TEST(RtStartup, CommandReleasesSwitchesAndPots)
{
  RtLink l("checks");
  prepare(l.rt, ALL_HOLDS);
  l.connectUi();
  EXPECT_EQ(l.command(CMD_STARTUP_ACK, HOLD_SWITCHES), STATUS_OK);
  l.line.run(100);
  expectOff(l.rt, HOLD_THROTTLE | HOLD_POTS);
  EXPECT_EQ(l.command(CMD_STARTUP_ACK, HOLD_SWITCHES | HOLD_POTS), STATUS_OK);
  l.line.run(100);
  expectOff(l.rt, HOLD_THROTTLE);
  // A released hold does not come back
  setSwitch(l.rt, false);
  l.line.run(100);
  setSwitch(l.rt, true);
  l.line.run(100);
  expectOff(l.rt, HOLD_THROTTLE);
  setThrottle(l.rt, false);
  l.line.run(100);
  expectOn(l.rt);
}

TEST(RtStartup, CommandReleasesOnlyWhatIsHeld)
{
  RtLink l("checks");
  prepare(l.rt, HOLD_THROTTLE);
  l.connectUi();
  EXPECT_EQ(l.command(CMD_STARTUP_ACK, HOLD_SWITCHES), STATUS_OK);
  setSwitch(l.rt, true);
  l.line.run(100);
  expectOff(l.rt, HOLD_THROTTLE | HOLD_SWITCHES);

  // With pulses, also not for the next start
  prepare(l.rt, 0);
  l.line.run(100);
  expectOn(l.rt);
  prepare(l.rt, HOLD_SWITCHES);
  l.line.run(100);
  EXPECT_EQ(l.command(CMD_FLIGHT_RESET, 1), STATUS_OK);
  EXPECT_EQ(l.command(CMD_STARTUP_ACK, HOLD_SWITCHES), STATUS_OK);
  call(l.rt, TestCall::STOP_PULSES, 0, 0);
  l.line.run(100);
  expectOff(l.rt, HOLD_SWITCHES);
}

// They would start the mixer
TEST(RtStartup, HoldRefusesTrimCommands)
{
  RtLink l("checks");
  prepare(l.rt, HOLD_THROTTLE);
  l.connectUi();
  for (uint8_t op = 0; op <= TRIM_OP_MIN_MAX_TO_OUTPUTS; op++) {
    EXPECT_EQ(l.command(CmdTrimOp{CMD_TRIM_OP, 0, op, 0}), STATUS_PRECONDITION);
    expectOff(l.rt, HOLD_THROTTLE);
  }
  l.line.run(500);
  expectOff(l.rt, HOLD_THROTTLE);
}

// The switches are read again before each comparison
TEST(RtStartup, NewWarningPositionsDuringAHold)
{
  RtLink l("checks");
  prepare(l.rt, HOLD_THROTTLE | HOLD_SWITCHES);
  l.connectUi();
  EXPECT_EQ(l.command(Cmd{CMD_PREFLIGHT_CAPTURE, 0}), STATUS_OK);
  l.line.run(100);
  expectOff(l.rt, HOLD_THROTTLE);
  setSwitch(l.rt, false);
  l.line.run(100);
  expectOff(l.rt, HOLD_THROTTLE | HOLD_SWITCHES);
  setSwitch(l.rt, true);
  l.line.run(100);
  expectOff(l.rt, HOLD_THROTTLE);
}

// ---- Keys

TEST(RtStartup, KeysSkipAllHolds)
{
  RtProcess rt("checks");
  prepare(rt, ALL_HOLDS);
  rt.run(1000);
  for (uint32_t keys : {TEST_SKIP_KEYS & (TEST_SKIP_KEYS - 1),
                        TEST_SKIP_KEYS | 1, TEST_CONFIRM_KEYS}) {
    rt.in.keys = keys;
    rt.run(1000);
    rt.in.keys = 0;
    rt.run(100);
    expectOff(rt, ALL_HOLDS);
  }
  rt.in.keys = TEST_SKIP_KEYS;
  rt.run(9);  // one period
  rt.in.keys = 0;
  rt.run(100);
  expectOff(rt, ALL_HOLDS);
  rt.in.keys = TEST_SKIP_KEYS;
  rt.run(31);
  expectOn(rt);
}

TEST(RtStartup, KeysPressedBeforeTheHoldDoNothing)
{
  RtProcess rt("checks");
  prepare(rt, HOLD_THROTTLE);
  rt.in.keys = TEST_SKIP_KEYS;
  rt.run(3000);
  expectOff(rt, HOLD_THROTTLE);
  // One key was not released
  rt.in.keys = TEST_SKIP_KEYS & (TEST_SKIP_KEYS - 1);
  rt.run(100);
  rt.in.keys = TEST_SKIP_KEYS;
  rt.run(100);
  expectOff(rt, HOLD_THROTTLE);
  rt.in.keys = 0;
  rt.run(100);
  rt.in.keys = TEST_SKIP_KEYS;
  rt.run(100);
  expectOn(rt);
}

// Skips the switches while the time without supply still keeps RF off
TEST(RtStartup, KeysDoNotSkipALaterHold)
{
  for (bool released : {false, true}) {
    RtProcess rt("checks");
    restart(rt, HOLD_SWITCHES);
    rt.run(30);
    expectOff(rt, HOLD_SWITCHES);
    rt.in.keys = TEST_SKIP_KEYS;
    // The other hold begins in the very next period
    for (int ms = 0; ms < 40 && rt.out.startupHold; ms++) rt.step();
    expectOff(rt, 0);
    if (released) rt.in.keys = 0;
    setThrottle(rt, true);
    rt.run(1000);
    expectOff(rt, HOLD_THROTTLE);
    rt.in.keys = 0;
    rt.run(100);
    rt.in.keys = TEST_SKIP_KEYS;
    rt.run(100);
    expectOn(rt);
  }
}

// The keys count only if they are pressed during the hold that they skip
TEST(RtStartup, KeysPressedBetweenTwoHolds)
{
  RtProcess rt("checks");
  restart(rt, HOLD_THROTTLE);
  rt.run(30);
  setThrottle(rt, false);
  rt.run(30);
  expectOff(rt, 0);
  rt.in.keys = TEST_SKIP_KEYS;
  rt.run(10);  // one of the two periods
  setThrottle(rt, true);
  rt.run(1000);
  expectOff(rt, HOLD_THROTTLE);
}

TEST(RtStartup, NewChecksAfterEachStop)
{
  RtProcess rt("checks");
  prepare(rt, ALL_HOLDS);
  rt.run(100);
  rt.in.keys = TEST_SKIP_KEYS;
  rt.run(500);
  expectOn(rt);
  call(rt, TestCall::STOP_PULSES, 0, 0);
  rt.run(1000);
  expectOff(rt, ALL_HOLDS);
}

// ---- Around the start of the pulses

TEST(RtStartup, NoInstantTrimAtTheEndOfAHold)
{
  for (int start : {0, 1}) {
    RtProcess rt("checks");
    prepare(rt, HOLD_THROTTLE);
    rt.in.analogs[0] = 1000;
    if (start) rt.in.switches[TEST_SW_TRIM] = 2;
    rt.run(5000);
    setThrottle(rt, false);
    rt.run(1000);
    expectOn(rt);
    rt.in.switches[TEST_SW_TRIM] = 2;
    rt.run(1000);
    if (start)
      EXPECT_EQ(rt.out.trim, 0);  // was active at the start
    else
      EXPECT_NE(rt.out.trim, 0);
  }
}

TEST(RtStartup, FlightResetOnlyReports)
{
  RtLink l("checks");
  prepare(l.rt, 0);
  l.connectUi();
  expectOn(l.rt);
  call(l.rt, TestCall::TRAINER, 0, 700);
  setThrottle(l.rt, true);
  l.line.run(300);
  l.received.clear();
  EXPECT_EQ(l.command(CMD_FLIGHT_RESET, 1), STATUS_OK);
  l.line.run(400);
  for (int ms = 400; ms < 900; ms++) {
    if (ms % 400 == 0) call(l.rt, TestCall::TRAINER, 0, 700);
    l.line.run(1);
    ASSERT_EQ(l.rt.out.startupHold, HOLD_THROTTLE) << ms;
  }
  EXPECT_EQ(l.ui.fast.startupHold, HOLD_THROTTLE);
  l.line.run(200);
  expectOn(l.rt);
  EXPECT_EQ(patternCount(l.rt), 0);
  for (const RtLink::Received& r : l.all(MSG_ST_INPUTS)) {
    InputValue v;
    memcpy(&v, r.msg.payload + 1, sizeof(v));
    EXPECT_EQ(+v.calibrated, 700);
  }
  for (const RtLink::Received& r : l.all(MSG_ST_FAST))
    EXPECT_TRUE(RtLink::as<StFast>(r).flags & FAST_PULSES);

  // Not even until the next run of the mixer
  l.rt.afterStep = [&] { EXPECT_EQ(l.rt.out.input, 700); };
  for (int i = 0; i < 10; i++) {
    call(l.rt, TestCall::TRAINER, 0, 700);
    EXPECT_EQ(l.command(CMD_FLIGHT_RESET, 1), STATUS_OK);
  }
  l.rt.afterStep = nullptr;
  l.line.run(1050);

  EXPECT_EQ(l.command(CMD_FLIGHT_RESET, 0), STATUS_OK);  // without checks
  l.line.run(50);
  EXPECT_EQ(l.rt.out.startupHold, 0);
}
