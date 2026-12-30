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

// The state messages of the RT. The expectations take references, and a
// reference to a packed field can be misaligned: a unary + makes a copy.

#include <algorithm>
#include <map>

#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

static constexpr int INPUTS = 13;  // calibrated inputs of the board

// Large changes pass the filter of the inputs at once, small ones settle
static void settle(RtLink& l) { l.line.run(500); }

// The calibrated value of a stick or pot
static int calibrated(int input, int raw)
{
  const TestCalib calib = testCalib(input);
  int v = raw - 2 * calib.mid;
  v = v * 1024 / (v > 0 ? calib.spanPos : calib.spanNeg);
  return std::clamp(v, -2048, 2048) / 2;
}

TEST(RtState, InputsFollowWithoutAModel)
{
  RtLink l;
  l.connect();
  l.rt.in.switches[0] = 2;
  l.rt.in.switches[1] = 1;
  l.rt.in.keys = 0x5;
  l.rt.in.trims = 0x80;
  for (int raw : {0, 1000, 4095}) {
    for (int i = 0; i < INPUTS; i++) l.rt.in.analogs[i] = raw;
    settle(l);
    ASSERT_EQ(l.ui.inputs.n, INPUTS);
    for (int i = 0; i < INPUTS; i++) EXPECT_EQ(+l.ui.inputs.values[i].raw, raw);
    EXPECT_FALSE(l.rt.out.pulses);
  }
  EXPECT_EQ(l.ui.inputs.switches & 0xFFFF, 0x6u);  // without flex switches
  EXPECT_EQ(l.ui.inputs.keys, 0x5u);
  EXPECT_EQ(l.ui.inputs.trims, 0x80u);
  EXPECT_EQ(l.ui.fast.flags, FAST_NO_MODEL);
  EXPECT_FALSE(l.ui.state.rfActive);
}

// No channels from sticks without a valid calibration. The inputs move on, for
// the calibration in the UI.
TEST(RtState, NoPulsesWithoutACalibration)
{
  RtLink l("uncalibrated");
  l.connect();
  for (int raw : {600, 2048, 3300}) {
    for (int i = 0; i < 4; i++) l.rt.in.analogs[i] = raw + 50 * i;
    settle(l);
    for (int i = 0; i < 4; i++) {
      EXPECT_EQ(+l.ui.inputs.values[i].raw, raw + 50 * i);
      EXPECT_NEAR(+l.ui.inputs.values[i].calibrated,
                  calibrated(i, raw + 50 * i), 1);
    }
  }
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.ui.fast.flags, 0);
}

TEST(RtState, ModulesAndTimes)
{
  RtLink l("uncalibrated");
  l.rt.calls.push_back({TestCall::TEST_STATE, 0, 0, 0, {}});
  l.connect();
  l.line.run(1000);
  for (int i = 0; i < 2; i++) {
    const ModuleStatus& status = l.ui.slow.modules[i];
    const TestModule& module = TEST_MODULES[i];
    EXPECT_EQ(status.protocol, module.protocol);
    EXPECT_EQ(status.mode, module.mode);
    EXPECT_EQ(status.isELRS, module.isELRS);
    EXPECT_EQ(status.major, module.major);
    EXPECT_EQ(status.minor, module.minor);
    EXPECT_EQ(status.revision, module.revision);
    EXPECT_STREQ(status.name, module.name);
  }
  EXPECT_TRUE(l.ui.slow.allowNewSensors);
  EXPECT_EQ(l.ui.slow.trainerState, TEST_TRAINER_STATE);
  EXPECT_FALSE(l.ui.slow.telemCredit);
  EXPECT_EQ(+l.ui.timers.timeCumThr, TEST_THROTTLE_TIME);
  EXPECT_EQ(+l.ui.timers.timeCum16ThrP, TEST_THROTTLE_PERCENT_TIME);

  RtLink basic("basic");
  basic.connect();
  basic.line.run(1000);
  EXPECT_FALSE(basic.ui.slow.allowNewSensors);
  EXPECT_TRUE(basic.ui.slow.telemCredit);
}

TEST(RtState, FlightMode)
{
  RtLink l("basic");
  l.connect();
  settle(l);
  EXPECT_EQ(l.ui.fast.flightMode, 0);
  l.rt.in.switches[TEST_FLIGHT_MODE_SWITCH] = 1;
  settle(l);
  EXPECT_EQ(l.ui.fast.flightMode, 1);
}

// Index 0 is the model, 1 the radio
TEST(RtState, ActiveFunctions)
{
  RtLink l("basic");
  l.rt.in.analogs[0] = 600;  // logical switches off
  l.connect();
  settle(l);
  EXPECT_EQ(+l.ui.fast.functions[0], 0u);
  EXPECT_EQ(+l.ui.fast.functionSwitches[0], 0u);
  l.rt.in.switches[TEST_SW_MUSIC] = 2;
  settle(l);
  EXPECT_EQ(+l.ui.fast.functions[0], 1u << TEST_MUSIC_ACTIVE);
  EXPECT_EQ(+l.ui.fast.functionSwitches[0], 1u << TEST_MUSIC_INDEX);
  EXPECT_EQ(+l.ui.fast.functions[1], 0u);
  EXPECT_EQ(+l.ui.fast.functionSwitches[1], 0u);
}

TEST(RtState, ChannelsFollowTheInputs)
{
  RtLink l("basic");
  l.connect();
  for (int raw : {600, 2048, 3300}) {
    for (int i = 0; i < 4; i++) l.rt.in.analogs[i] = raw + 50 * i;
    settle(l);
    for (int i = 0; i < 4; i++) {
      EXPECT_NEAR(+l.ui.fast.channels[i], calibrated(i, raw + 50 * i), 1);
      EXPECT_EQ(+l.ui.fast.channels[i], +l.ui.inputs.values[i].calibrated);
    }
    const uint64_t on = (1 << TEST_LOGICAL_SWITCHES) - 1;
    EXPECT_EQ(+l.ui.fast.lsStates, calibrated(0, raw) > 0 ? on : 0);
  }
  EXPECT_EQ(l.ui.fast.flags, FAST_PULSES);
  EXPECT_TRUE(l.rt.out.pulses);
  EXPECT_TRUE(l.ui.state.rfActive);
}

// The calibrated value belongs to the raw value of the same message
TEST(RtState, CalibratedValueBelongsToTheRawValue)
{
  RtLink l("basic");
  l.connect();
  const int multiposRaw[] = {0, 600, 1200, 2000, 3000, 4095};
  for (int pos = 0; pos < 6; pos++) {
    for (int i = 0; i < INPUTS; i++) l.rt.in.analogs[i] = 100 + 750 * pos + i;
    l.rt.in.analogs[TEST_MULTIPOS_INPUT] = multiposRaw[pos];
    settle(l);
    for (int i = 0; i < INPUTS; i++) {
      const InputValue v = l.ui.inputs.values[i];
      const int expected = i == TEST_MULTIPOS_INPUT
                               ? -1024 + 2048 * pos / 5
                               : calibrated(i, v.raw);
      EXPECT_EQ(+v.raw, l.rt.in.analogs[i]);
      EXPECT_NEAR(+v.calibrated, expected, 1) << "input " << i << " pos " << pos;
    }
  }
}

TEST(RtState, TimersRun)
{
  RtLink l("basic");
  l.connect();
  l.line.run(5000);
  const int32_t before = l.ui.timers.timers[0].value;
  const int session = l.ui.timers.sessionTimer;
  l.line.run(10000);
  EXPECT_NEAR(l.ui.timers.timers[0].value - before, 10, 1);
  EXPECT_NEAR(l.ui.timers.sessionTimer - session, 10, 1);
  EXPECT_EQ(+l.ui.timers.timers[1].value, TEST_COUNTDOWN_START);
  EXPECT_EQ(l.ui.timers.flashLoaded, 0);
}

// The longest and the shortest time between two messages of a type
static std::pair<uint32_t, uint32_t> intervals(const RtLink& l, uint8_t type)
{
  const auto msgs = l.all(type);
  uint32_t longest = 0, shortest = UINT32_MAX;
  for (size_t i = 1; i < msgs.size(); i++) {
    longest = std::max(longest, msgs[i].ms - msgs[i - 1].ms);
    shortest = std::min(shortest, msgs[i].ms - msgs[i - 1].ms);
  }
  EXPECT_GE(msgs.size(), 2u) << (int)type;
  return {shortest, longest};
}

static const std::map<uint8_t, uint32_t> PERIODS = {
    {MSG_STATE_MIN, 500}, {MSG_ST_FAST, 20},  {MSG_ST_INPUTS, 20},
    {MSG_ST_TIMERS, 100}, {MSG_ST_SLOW, 500}, {MSG_ST_SUB, 40},
};

TEST(RtState, EachMessageHasItsRate)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_TRUE(l.ui.subscribe(1, SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER));
  l.line.run(200);
  l.received.clear();
  l.line.run(5000);
  for (const auto& [type, period] : PERIODS) {
    const auto [shortest, longest] = intervals(l, type);
    EXPECT_GE(shortest, period - 5) << (int)type;
    EXPECT_LE(longest, 2 * period) << (int)type;
    EXPECT_NEAR(l.all(type).size(), 5000 / period, 1 + 250 / period);
  }
}

// No type starves on a slow line, and no message waits in a queue
TEST(RtState, SlowLineDelaysEachTypeOnlyByTheOthers)
{
  RtLink l("basic");
  l.setBaudrate(115200);
  l.connectUi();
  EXPECT_TRUE(l.ui.subscribe(1, SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER));
  l.line.run(500);
  l.received.clear();
  l.line.run(10000);

  std::map<uint8_t, uint32_t> frameUs;
  const uint32_t overhead = HEADER_LEN + CRC_LEN + 3;
  for (const RtLink::Received& r : l.received)
    frameUs[r.msg.type] =
        std::max(frameUs[r.msg.type], (r.msg.len + overhead) * 1000 / 11);
  uint32_t allUs = 0;
  for (const auto& [type, us] : frameUs) allUs += us + 1000;  // 1 ms per poll
  for (const auto& [type, period] : PERIODS) {
    // The RT looks at the slow state only every 100 ms
    const uint32_t check = type == MSG_ST_SLOW ? 100 : 0;
    EXPECT_LE(intervals(l, type).second, period + check + allUs / 1000 + 1)
        << (int)type;
  }

  // The inputs in a message are the present ones
  l.rt.in.analogs[0] = 3000;
  const uint32_t ms = l.line.runUntil(
      1000, [&] { return l.ui.inputs.values[0].raw == 3000; });
  EXPECT_LE(ms, 20 + allUs / 1000 + 1);

  // An event waits only for the message that is being sent, not for the state
  uint32_t maxUs = 0;
  for (const auto& [type, us] : frameUs) maxUs = std::max(maxUs, us);
  for (int i = 0; i < 20; i++) {
    l.received.clear();
    l.rt.calls.push_back({TestCall::AUDIO_EVENT, 5, 0, 1, {}});
    EXPECT_LE(l.line.runUntil(1000, [&] { return !l.all(MSG_EV_AUDIO).empty(); }),
              2 * maxUs / 1000 + 2);
    l.line.run(37);
  }
}

TEST(RtState, SlowStateComesSoonAfterAChange)
{
  RtLink l;
  l.connect();
  l.line.run(3000);
  EXPECT_EQ(l.ui.slow.vbat, 80);
  EXPECT_TRUE(l.ui.state.vbatOk);
  l.rt.in.battery = 60;
  l.line.runUntil(20000, [&] { return l.rt.out.vbat != 80; });
  const uint8_t vbat = l.rt.out.vbat;
  ASSERT_NE(vbat, 80);
  const uint32_t ms =
      l.line.runUntil(1000, [&] { return l.ui.slow.vbat == vbat; });
  EXPECT_LE(ms, 200u);
}

TEST(RtState, BatteryNeedsMoreThanTheWarning)
{
  RtLink l("basic");
  l.rt.in.battery = 66;  // warning at 6.5 V
  l.connectUi();
  l.line.run(1000);
  EXPECT_FALSE(l.ui.state.vbatOk);
}

TEST(RtState, SubscriptionSelectsTheContent)
{
  RtLink l("basic");
  l.connectUi();
  l.line.run(200);
  EXPECT_EQ(l.all(MSG_ST_SUB).size(), 0u);

  l.rt.in.analogs[0] = 3300;
  l.ui.subscribe(1, SUB_ANAS | SUB_EX_CHANS);
  settle(l);
  EXPECT_EQ(l.ui.answer.payload[1], STATUS_OK);
  ASSERT_EQ(l.ui.sub.len, 1 + 2 * (PROTO_SUB_ANAS + PROTO_SUB_EX_CHANS));
  EXPECT_EQ(l.ui.sub.payload[0], SUB_ANAS | SUB_EX_CHANS);
  int16_t ch1;  // before the limits
  memcpy(&ch1, l.ui.sub.payload + 1 + 2 * PROTO_SUB_ANAS, sizeof(ch1));
  EXPECT_NEAR(ch1, calibrated(0, 3300), 1);

  l.ui.subscribe(2, SUB_TRAINER);
  l.line.run(100);
  EXPECT_EQ(l.ui.sub.payload[0], SUB_TRAINER);
  EXPECT_EQ(l.ui.sub.len, 1 + 2 * PROTO_SUB_TRAINER);

  // A new session starts without a subscription
  l.ui.cfg.bootId += 0x100;
  l.ui.start(l.line.now);
  l.line.run(500);
  ASSERT_TRUE(l.ui.link.up());
  l.received.clear();
  l.line.run(500);
  EXPECT_EQ(l.all(MSG_ST_SUB).size(), 0u);
}
