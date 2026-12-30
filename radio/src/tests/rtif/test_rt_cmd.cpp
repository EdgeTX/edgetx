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

// The commands of the UI: effect, result, and the queue to housekeeping. A
// unary + copies a packed field.

#include "crossfire_modules.h"
#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

static constexpr uint32_t NEVER = UINT32_MAX;

static void call(RtLink& l, uint8_t type, uint8_t index, int32_t value)
{
  l.rt.calls.push_back({type, index, 0, value, {}});
}

// Its value stays as it is, the timer runs only while its switch is down
static int32_t timer2(const RtLink& l) { return l.ui.timers.timers[1].value; }

static CmdTimer setTimer2(int32_t value)
{
  return {CMD_TIMER, 0, TIMER_OP_SET, 1, value};
}

TEST(RtCmd, Timer)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(l.command(setTimer2(-77)), STATUS_OK);
  l.line.run(200);
  EXPECT_EQ(timer2(l), -77);
  EXPECT_EQ(l.command(CmdTimer{CMD_TIMER, 0, TIMER_OP_RESET, 1, 0}), STATUS_OK);
  l.line.run(200);
  EXPECT_EQ(timer2(l), TEST_COUNTDOWN_START);
}

TEST(RtCmd, GlobalTimers)
{
  static constexpr struct {
    uint8_t type;
    bool session, throttle, percent;  // are reset
  } CASES[] = {
      {GLOBAL_TIMER_TOTAL, true, false, false},
      {GLOBAL_TIMER_ALL, true, true, true},
      {GLOBAL_TIMER_SESSION, true, false, false},
      {GLOBAL_TIMER_THROTTLE, false, true, false},
      {GLOBAL_TIMER_THROTTLE_PCT, false, false, true},
  };
  for (const auto& c : CASES) {
    RtLink l("uncalibrated");  // the times do not run
    l.rt.calls.push_back({TestCall::TEST_STATE, 0, 0, 0, {}});
    l.connectUi();
    EXPECT_EQ(l.command(CMD_RESET_GLOBAL_TIMER, c.type), STATUS_OK);
    l.line.run(200);
    EXPECT_EQ(+l.ui.timers.sessionTimer, c.session ? 0 : TEST_SESSION_TIME);
    EXPECT_EQ(+l.ui.timers.timeCumThr, c.throttle ? 0 : TEST_THROTTLE_TIME);
    EXPECT_EQ(+l.ui.timers.timeCum16ThrP,
              c.percent ? 0 : TEST_THROTTLE_PERCENT_TIME);
  }
}

// ---- Telemetry

static CmdTelemValue telemValue(uint8_t idx, int32_t value)
{
  return {CMD_TELEM_VALUE, 0, idx, 0, 0, 0, value, 0, 0};
}

static bool hasValue(const RtLink& l, uint8_t sensor)
{
  return l.ui.telem[sensor].item.timeout != -2;  // unavailable
}

TEST(RtCmd, TelemetryValuesAndTheirReset)
{
  RtLink l("basic");
  l.connectUi();
  for (uint8_t i = 1; i <= 3; i++)
    EXPECT_EQ(l.command(telemValue(i, 100 + i)), STATUS_OK);
  l.line.run(300);
  for (uint8_t i = 1; i <= 3; i++) {
    EXPECT_TRUE(hasValue(l, i));
    EXPECT_EQ(+l.ui.telem[i].item.value, 100 + i);
  }
  EXPECT_FALSE(l.ui.fast.flags & FAST_TELEM_STREAMING);
  EXPECT_EQ(l.command(CmdTelem{CMD_TELEM, 0, TELEM_OP_CLEAR, 2}), STATUS_OK);
  l.line.run(300);
  EXPECT_TRUE(hasValue(l, 1));
  EXPECT_FALSE(hasValue(l, 2));
  EXPECT_TRUE(hasValue(l, 3));
  EXPECT_EQ(l.command(CmdTelem{CMD_TELEM, 0, TELEM_OP_RESET_ALL, 0}),
            STATUS_OK);
  l.line.run(300);
  EXPECT_FALSE(hasValue(l, 1));
  EXPECT_FALSE(hasValue(l, 3));
}

TEST(RtCmd, TelemetryValueNeedsItsSlot)
{
  RtLink l("few-sensors");
  l.connectUi();
  EXPECT_EQ(l.command(telemValue(TEST_SENSOR_STEP, 1)), STATUS_OK);
  EXPECT_EQ(l.command(telemValue(TEST_SENSOR_STEP + 1, 1)),
            STATUS_PRECONDITION);
  CmdTelemValue wrong[3] = {telemValue(0, 5), telemValue(0, 5),
                            telemValue(0, 5)};
  wrong[0].id = 1;
  wrong[1].subId = 1;
  wrong[2].instance = 1;
  for (const CmdTelemValue& c : wrong)
    EXPECT_EQ(l.command(c), STATUS_PRECONDITION);
  l.line.run(300);
  EXPECT_FALSE(hasValue(l, 0));
}

// Without the check a precision reads behind a table
TEST(RtCmd, BadTelemetryValuesAreDropped)
{
  static constexpr uint8_t RAW = 0, CELLS = 38, TEXT = 42;
  RtLink l("basic");
  l.connectUi();
  CmdTelemValue good = telemValue(0, 5);
  good.unit = TEXT;
  good.prec = 4;
  EXPECT_EQ(l.command(good), STATUS_OK);
  good = telemValue(TEST_CELLS_SENSOR, 8 << 24);
  good.unit = CELLS;
  EXPECT_EQ(l.command(good), STATUS_OK);
  EXPECT_EQ(l.rt.out.messagesDropped, 0u);

  CmdTelemValue bad[] = {telemValue(1, 5), telemValue(1, 5),
                         telemValue(TEST_CELLS_SENSOR, 9 << 24),
                         telemValue(TEST_CELLS_SENSOR, -1)};
  bad[0].unit = TEXT + 1;
  bad[1].unit = RAW;
  bad[1].prec = 5;
  bad[2].unit = bad[3].unit = CELLS;
  for (const CmdTelemValue& c : bad) EXPECT_EQ(l.command(c), -1);
  EXPECT_EQ(l.rt.out.messagesDropped, 4u);
  EXPECT_FALSE(hasValue(l, 1));
}

TEST(RtCmd, DiscoverSensors)
{
  RtLink l("basic");
  l.connectUi();
  for (uint8_t on : {1, 0}) {
    EXPECT_EQ(l.command(CMD_DISCOVER_SENSORS, on), STATUS_OK);
    l.line.run(200);
    EXPECT_EQ(l.ui.slow.allowNewSensors, on);
  }
}

// ---- Switches

static CmdStickyLs sticky(uint8_t on)
{
  return {CMD_STICKY_LS, 0, TEST_STICKY_SWITCH, on};
}

TEST(RtCmd, StickySwitch)
{
  RtLink l("basic");
  l.rt.in.analogs[0] = 600;  // the other logical switches are off
  l.connectUi();
  for (uint8_t on : {1, 0}) {
    EXPECT_EQ(l.command(sticky(on)), STATUS_OK);
    l.line.run(200);
    EXPECT_EQ(+l.ui.fast.lsStates, (uint64_t)on << TEST_STICKY_SWITCH);
  }
}

TEST(RtCmd, StickySwitchBufferIsFull)
{
  RtLink l("basic");
  l.connectUi();
  // It is the reader of the 8 entries
  call(l, TestCall::BLOCK_TASK, TestCall::TASK_MIXER, 300);
  for (int i = 0; i < 8; i++) EXPECT_EQ(l.command(sticky(1)), STATUS_OK) << i;
  EXPECT_EQ(l.command(sticky(0)), STATUS_EBUSY);
}

// ---- Outputs. The trims and offsets are those of tests/mixer.cpp.

static int trimOp(RtLink& l, uint8_t op, uint8_t ch)
{
  return l.command(CmdTrimOp{CMD_TRIM_OP, 0, op, ch});
}

TEST(RtCmd, TrimsToOffset)
{
  RtLink l("basic");
  l.connectUi();
  call(l, TestCall::SET_TRIM, 0, -100);
  call(l, TestCall::SET_TRIM, 1, -100);
  l.line.run(100);
  EXPECT_EQ(trimOp(l, TRIM_OP_TRIMS_TO_OFFSET, 1), STATUS_OK);
  EXPECT_EQ(l.read().limitOffset[0], 0);
  EXPECT_EQ(l.read().limitOffset[1], -195);
  EXPECT_EQ(l.rt.out.trim, -100);  // unchanged
  EXPECT_TRUE(l.rt.out.pulses);
}

TEST(RtCmd, MoveTrims)
{
  RtLink l("basic");
  l.connectUi();
  call(l, TestCall::SET_TRIM, 0, 100);
  call(l, TestCall::SET_TRIM, 1, -100);
  l.line.run(100);
  EXPECT_EQ(trimOp(l, TRIM_OP_MOVE_TRIMS, 0), STATUS_OK);
  EXPECT_EQ(l.read().limitOffset[0], 195);
  EXPECT_EQ(l.read().limitOffset[1], -195);
  EXPECT_EQ(l.rt.out.trim, 0);
}

TEST(RtCmd, SticksToOffset)
{
  RtLink l("basic");
  l.connectUi();
  const TestCalib calib = testCalib(1);
  l.rt.in.analogs[1] = 2 * (calib.mid - calib.spanNeg * 100 / 1024);
  l.line.run(500);
  ASSERT_EQ(+l.ui.fast.channels[1], -100);
  EXPECT_EQ(trimOp(l, TRIM_OP_STICKS_TO_OFFSET, 1), STATUS_OK);
  EXPECT_EQ(l.read().limitOffset[1], -97);
  EXPECT_EQ(l.read().limitOffset[0], 0);
}

TEST(RtCmd, MinMaxToOutputs)
{
  RtLink l("basic");
  l.connectUi();
  call(l, TestCall::SET_LIMITS, 3, 50);
  l.line.run(100);
  ASSERT_EQ(l.read().limitMin[3], 50);
  ASSERT_EQ(l.read().limitMin[4], 0);
  EXPECT_EQ(trimOp(l, TRIM_OP_MIN_MAX_TO_OUTPUTS, 3), STATUS_OK);
  const TestData& data = l.read();
  for (int i = 0; i < STEP_CHANNELS; i++) {
    EXPECT_EQ(data.limitMin[i], 50);
    EXPECT_EQ(data.limitMax[i], -51);
    EXPECT_EQ(data.limitCenter[i], 52);
  }
}

TEST(RtCmd, FailsafeCapture)
{
  RtLink l("basic");
  CrossfireModules modules(l.rt);
  l.connectUi();
  l.line.run(500);
  EXPECT_EQ(l.command(CMD_FAILSAFE_CAPTURE, 1), STATUS_OK);
  const TestData& data = l.read();
  for (int i = 0; i < 4; i++) {
    EXPECT_NE(data.failsafe[i], 0);
    EXPECT_EQ(data.failsafe[i], +l.ui.fast.channels[i]);
  }
}

// These two would start the mixer or store channels that nobody calculated
TEST(RtCmd, RefusedWhilePulsesAreOff)
{
  RtLink l("uncalibrated");
  l.connectUi();
  for (uint8_t op = TRIM_OP_TRIMS_TO_OFFSET; op <= TRIM_OP_MIN_MAX_TO_OUTPUTS;
       op++)
    EXPECT_EQ(trimOp(l, op, 0), STATUS_PRECONDITION) << (int)op;
  call(l, TestCall::SET_FAILSAFE, 1, 123);
  EXPECT_EQ(l.command(CMD_FAILSAFE_CAPTURE, 1), STATUS_PRECONDITION);
  EXPECT_EQ(l.read().failsafe[1], 123);
  l.line.run(100);
  EXPECT_FALSE(l.rt.out.pulses);
}

// ---- Flight reset

// Lets time pass and sets a sensor, so that a reset changes something
static void prepareReset(RtLink& l)
{
  l.connectUi();
  l.line.run(3000);
  EXPECT_EQ(l.command(telemValue(1, 5)), STATUS_OK);
  l.line.run(300);
  EXPECT_GT(l.rt.out.timers[0], 2);
  EXPECT_TRUE(hasValue(l, 1));
}

static void expectReset(RtLink& l)
{
  l.line.run(300);
  EXPECT_EQ(l.rt.out.timers[0], 0);
  EXPECT_FALSE(hasValue(l, 1));
  EXPECT_TRUE(l.rt.out.pulses);
}

TEST(RtCmd, FlightReset)
{
  for (uint8_t check : {0, 1}) {
    RtLink l("basic");
    prepareReset(l);
    EXPECT_EQ(l.command(CMD_FLIGHT_RESET, check), STATUS_OK);
    expectReset(l);
  }
}

// By the special function, without the UI and with an active trainer: the
// inputs and channels do not move
TEST(RtCmd, FlightResetBySwitchKeepsTheTrainer)
{
  RtLink l("basic");
  prepareReset(l);
  // The state messages still arrive, but the RT treats the UI as absent
  l.line.lose = [](Direction, uint8_t type) {
    return type == MSG_UI_HEARTBEAT;
  };
  call(l, TestCall::TRAINER, 0, 700);
  l.line.run(400);
  ASSERT_FALSE(l.rt.out.uiLink);
  ASSERT_EQ(+l.ui.fast.channels[0], 700);
  ASSERT_EQ(+l.ui.inputs.values[0].calibrated, 700);
  l.rt.in.switches[TEST_SW_RESET] = 2;
  l.received.clear();
  expectReset(l);
  for (const RtLink::Received& r : l.all(MSG_ST_FAST))
    EXPECT_EQ(+RtLink::as<StFast>(r).channels[0], 700);
  for (const RtLink::Received& r : l.all(MSG_ST_INPUTS)) {
    InputValue v;
    memcpy(&v, r.msg.payload + 1, sizeof(v));
    EXPECT_EQ(+v.calibrated, 700);
  }
}

// ---- Queue

TEST(RtCmd, KeepsTheOrderOfOpenRequests)
{
  RtLink l("basic");
  l.connectUi();
  uint8_t tokens[UiStub::MAX_REQUESTS];
  for (int i = 0; i < UiStub::MAX_REQUESTS; i++)
    tokens[i] = l.sendCmd(setTimer2(1000 + i));
  l.line.runUntil(500, [&] { return l.ui.waiting() == 0; });
  const auto results = l.all(MSG_CMD_RESULT);
  ASSERT_EQ(results.size(), sizeof(tokens));
  for (size_t i = 0; i < results.size(); i++) {
    const CmdResult r = RtLink::as<CmdResult>(results[i]);
    EXPECT_EQ(r.token, tokens[i]);
    EXPECT_EQ(r.status, STATUS_OK);
  }
  l.line.run(200);
  EXPECT_EQ(timer2(l), 1003);
}

static constexpr CmdTrimOp TRIM_TO_OFFSET = {CMD_TRIM_OP, 0,
                                             TRIM_OP_TRIMS_TO_OFFSET, 1};

// The queue takes 5, the UI repeats the sixth. Each adds the trim to the
// offset, so every execution shows.
TEST(RtCmd, WaitWhileHousekeepingIsBlocked)
{
  int offsets[2];
  for (bool blocked : {false, true}) {
    RtLink l("basic");
    l.connectUi();
    call(l, TestCall::SET_TRIM, 1, 10);
    if (blocked)
      call(l, TestCall::BLOCK_TASK, TestCall::TASK_HOUSEKEEPING, 100);
    l.line.run(2);
    for (uint8_t i = 0; i < 6; i++) {
      if (!blocked) {
        EXPECT_EQ(l.command(TRIM_TO_OFFSET), STATUS_OK);
        continue;
      }
      CmdTrimOp cmd = TRIM_TO_OFFSET;
      cmd.token = i;
      EXPECT_TRUE(l.ui.link.send(MSG_CMD, &cmd, sizeof(cmd)));
    }
    if (blocked) {
      l.line.run(90);
      EXPECT_TRUE(l.all(MSG_CMD_RESULT).empty());
      l.line.run(300);
      EXPECT_GT(l.ui.link.counters().retransmits, 0u);
      for (uint8_t i = 0; i < 6; i++) EXPECT_EQ(l.result(i), STATUS_OK);
    }
    offsets[blocked] = l.read().limitOffset[1];
  }
  EXPECT_EQ(offsets[1], offsets[0]);
  EXPECT_GT(offsets[0], 100);  // of 6 commands
}

TEST(RtCmd, NoResultAfterALinkReset)
{
  RtLink l("basic");
  l.connectUi();
  call(l, TestCall::BLOCK_TASK, TestCall::TASK_HOUSEKEEPING, 280);
  l.sendCmd(setTimer2(500));
  l.line.run(10);
  l.ui.cfg.bootId += 0x100;
  l.ui.start(l.line.now);
  l.line.run(1000);
  EXPECT_TRUE(l.ui.link.up());
  EXPECT_TRUE(l.all(MSG_CMD_RESULT).empty());
  EXPECT_EQ(timer2(l), 500);
  EXPECT_EQ(l.command(setTimer2(501)), STATUS_OK);
}

TEST(RtCmd, ActivityInTheUi)
{
  RtLink l("basic");
  l.connectUi();
  l.line.run(5000);
  EXPECT_GE(l.rt.out.inactivity, 4);
  l.ui.activity = true;
  l.line.run(100);
  EXPECT_LE(l.rt.out.inactivity, 1);
}
