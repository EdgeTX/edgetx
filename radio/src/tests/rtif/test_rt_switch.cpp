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

// The UI selects another model: the order of the steps, what stops and starts
// again, and a model that the RT refuses

#include "port_test.h"

constexpr uint32_t MODEL_A = 0xA0001, MODEL_B = 0xB0002;
constexpr int TYPE_NONE = 0;
constexpr int BAD_TRIM_MODE = 20;
constexpr int TRAINER_SBUS_IN_BAY = 3;

static void call(RtProcess& rt, uint8_t type, uint8_t index, int32_t value)
{
  rt.calls.push_back({type, index, 0, value, {}});
}

static void setThrottle(RtProcess& rt, bool up)
{
  rt.in.analogs[TEST_THROTTLE_INPUT] = up ? 2048 : 0;
}

// With two modules. The first model is known by its number.
struct SwitchTest : PortTest {
  explicit SwitchTest(const char* image = "basic", bool rfOn = true) :
      PortTest(image, rfOn)
  {
    if (!rfOn) return;
    EXPECT_EQ(push(TARGET_MODEL, MODEL_A), SYNC_OK);
    line.run(500);
    received.clear();
  }

  void setMixWeight(int value) { images.set(FIELD_MIX_WEIGHT, 3, value); }

  // The image is not valid with it. Returns its place in the image.
  size_t setBadTrim(int mode = BAD_TRIM_MODE)
  {
    const std::vector<uint8_t> before = images.readImages().model;
    images.set(FIELD_TRIM_MODE, 2, mode);
    const std::vector<uint8_t>& after = images.readImages().model;
    return std::mismatch(before.begin(), before.end(), after.begin()).first -
           before.begin();
  }

  uint32_t untilPulses(bool on, uint32_t limitMs = 1000)
  {
    return line.runUntil(limitMs, [&] { return !rt.out.pulses == !on; });
  }

  void expectActive(uint32_t modelId)
  {
    ui.cfg.bootId++;
    ui.start(line.now);
    line.run(1000);
    EXPECT_EQ(+ui.summary.modelId, modelId);
    EXPECT_EQ(ui.summary.flags, modelId ? 0 : SUMMARY_NO_MODEL);
  }
};

TEST(RtSwitch, OneInterruptionOfRf)
{
  SwitchTest l;
  l.setMixWeight(40);
  l.startPush(TARGET_MODEL, MODEL_B);
  l.untilPulses(false);
  ASSERT_FALSE(l.rt.out.pulses);
  EXPECT_TRUE(l.all(MSG_SYNC_ACK).empty());
  for (int i : {0, 1}) EXPECT_FALSE(l.module(i).supply);
  l.expectOneRestart(1);
  EXPECT_TRUE(l.module(0).supply);
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  EXPECT_EQ(+l.ack.crc, l.images.readImages().modelCrc);
  l.expectSameImages();
  l.expectActive(MODEL_B);
}

TEST(RtSwitch, AnswerAfterTheStart)
{
  SwitchTest l;
  l.startPush(TARGET_MODEL, MODEL_B);
  l.untilPulses(false);
  bool started = false;
  l.line.runUntil(1000, [&] {
    started |= l.rt.out.pulses;
    return !l.all(MSG_SYNC_ACK).empty();
  });
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  EXPECT_TRUE(started);
}

// The owned values of the pushed model are used, and patches do not matter
TEST(RtSwitch, NothingOfTheOldModelStays)
{
  SwitchTest l;
  call(l.rt, TestCall::SET_TRIM, 0, 42);
  l.ui.patchSeqSeen++;
  call(l.images, TestCall::SET_TRIM, 0, -17);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(l.rt.out.trim, -17);
}

// ---- Refused model

TEST(RtSwitch, RefusedModelLeavesNone)
{
  SwitchTest l;
  const int patterns = l.rt.out.patterns[6];
  const size_t offset = l.setBadTrim();
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_INVALID);
  EXPECT_EQ(+l.ack.badOffset, offset);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_FALSE(l.module(1).supply);
  l.line.run(1000);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.rt.out.patterns[6], patterns + 1);
  EXPECT_TRUE(l.ui.fast.flags & FAST_NO_MODEL);
  const std::vector<uint8_t> model = l.readImages().model;
  EXPECT_EQ(model, Bytes(model.size(), 0));
  l.expectActive(0);

  // Again
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_INVALID);
  EXPECT_EQ(+l.ack.badOffset, offset);
  EXPECT_FALSE(l.rt.out.pulses);
  l.expectActive(0);

  // The one from before, now with a throttle that is up
  l.setBadTrim(0);
  call(l.images, TestCall::THROTTLE_WARNING, 0, 1);
  setThrottle(l.rt, true);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l.line.run(500);
  EXPECT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  EXPECT_FALSE(l.rt.out.pulses);
  setThrottle(l.rt, false);
  l.line.run(50);
  EXPECT_TRUE(l.rt.out.pulses);
  l.expectActive(MODEL_A);
}

TEST(RtSwitch, RefusedModelClosesThePort)
{
  SwitchTest l;
  l.open(OP_PASSTHROUGH, 1);
  l.setBadTrim();
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_INVALID);
  l.line.run(500);
  EXPECT_EQ(l.module(1).baudrate, 0u);
  EXPECT_FALSE(l.module(1).supply);
}

// The active model, and the radio settings
TEST(RtSwitch, RefusedChangeKeepsRf)
{
  SwitchTest l;
  l.rt.afterStep = [&] { EXPECT_TRUE(l.rt.out.pulses); };
  l.setBadTrim();
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_INVALID);
  l.images.set(FIELD_FLEX_INPUT, 0, 200);
  EXPECT_EQ(l.push(TARGET_RADIO, MODEL_B), SYNC_INVALID);
  l.line.run(500);
  l.rt.afterStep = nullptr;
  l.expectActive(MODEL_A);
}

// ---- Radio settings together with another model

TEST(RtSwitch, RadioSettingsFirst)
{
  for (bool stale : {false, true}) {
    SwitchTest l;
    call(l.rt, TestCall::SET_TRIM, 0, 42);
    l.ui.patchSeqSeen += stale;
    l.line.run(20);
    l.images.set(FIELD_BATTERY_WARNING, 0, 70);
    const uint32_t before = l.readImages().radioCrc;
    const auto afterStep = l.rt.afterStep;
    l.rt.afterStep = [&] { EXPECT_TRUE(l.rt.out.pulses); };
    EXPECT_EQ(l.push(TARGET_RADIO, MODEL_B), stale ? SYNC_STALE : SYNC_OK);
    EXPECT_EQ(l.readImages().radioCrc != before, !stale);
    EXPECT_EQ(l.rt.out.trim, 42);
    l.rt.afterStep = afterStep;
    EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
    EXPECT_EQ(l.rt.out.trim, 0);
    l.expectActive(MODEL_B);
  }
}

TEST(RtSwitch, WithoutAModelBefore)
{
  RtLink l;
  RtProcess& images = l.images;
  l.connectUi();
  images.set(FIELD_MIX_WEIGHT, 3, 40);
  EXPECT_EQ(l.push(TARGET_RADIO, MODEL_B), SYNC_OK);
  l.line.run(500);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_TRUE(l.rt.out.pulses);
  l.expectSameImages();
}

// Any number is another model than none
TEST(RtSwitch, ModelIdZeroWithoutAModel)
{
  RtLink l;
  l.connectUi();
  l.line.run(500);
  call(l.images, TestCall::SET_TRIM, 0, -17);
  EXPECT_EQ(l.push(TARGET_MODEL, 0), SYNC_OK);
  l.line.run(500);
  EXPECT_EQ(l.rt.out.trim, -17);
}

// ---- Modules, ports and trainer

// The supply of the module bay is off long enough
TEST(RtSwitch, TrainerInTheModuleBay)
{
  SwitchTest l;
  l.images.calls.push_back({TestCall::MODULE_TYPE, 1, 0, TYPE_NONE, {}});
  call(l.images, TestCall::TRAINER_MODE, 0, TRAINER_SBUS_IN_BAY);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l.line.run(300);
  EXPECT_EQ(l.module(1).baudrate, 100000u);
  EXPECT_TRUE(l.module(1).supply);

  l.images.calls.push_back({TestCall::MODULE_TYPE, 1, 0, TEST_CROSSFIRE, {}});
  call(l.images, TestCall::TRAINER_MODE, 0, 0);
  l.startPush(TARGET_MODEL, MODEL_A);
  l.line.runUntil(500, [&] { return !l.module(1).supply; });
  l.expectOneRestart(1);
}

TEST(RtSwitch, TwoWithTheTrainer)
{
  SwitchTest l;
  l.images.calls.push_back({TestCall::MODULE_TYPE, 1, 0, TYPE_NONE, {}});
  call(l.images, TestCall::TRAINER_MODE, 0, TRAINER_SBUS_IN_BAY);
  for (uint32_t id : {MODEL_B, MODEL_A}) {
    l.startPush(TARGET_MODEL, id);
    l.untilPulses(false);
    l.line.run(50);
    EXPECT_FALSE(l.module(1).supply);
    EXPECT_EQ(l.module(1).baudrate, 0u);
    l.line.run(500);
    EXPECT_TRUE(l.module(1).supply);
    EXPECT_EQ(l.module(1).baudrate, 100000u);
  }
}

TEST(RtSwitch, TwoAtOnce)
{
  SwitchTest l;
  for (uint32_t id : {MODEL_B, MODEL_A}) {
    l.setMixWeight(id & 0xFF);
    EXPECT_EQ(l.push(TARGET_MODEL, id), SYNC_OK);
    EXPECT_TRUE(l.rt.out.pulses);
    l.expectSameImages();
  }
  EXPECT_GT(l.framesIn(1, 500), 50);
}

TEST(RtSwitch, PendingRestarts)
{
  SwitchTest l;
  // Both commands and the commit in one burst
  uint8_t tokens[2];
  for (uint8_t i : {0, 1})
    tokens[i] = l.sendCmd(CmdOneArg{CMD_RESTART_MODULE, 0, i});
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(2000, [&] { return !l.ui.waiting(); });
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  for (uint8_t token : tokens) EXPECT_EQ(l.result(token), STATUS_OK);
  // Nothing is left of the restarts
  l.line.run(20);
  for (int ms = 0; ms < 1000; ms++) {
    l.line.step();
    ASSERT_TRUE(l.module(0).supply && l.module(1).supply) << ms;
  }
}

TEST(RtSwitch, ClosesThePortAndChecksBeforeRf)
{
  for (uint8_t op : {OP_PASSTHROUGH, OP_MODULE_BOOT}) {
    SwitchTest l;
    l.open(op, 0);
    call(l.images, TestCall::THROTTLE_WARNING, 0, 1);
    setThrottle(l.rt, true);
    EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
    EXPECT_FALSE(l.module(0).supply);
    EXPECT_FALSE(l.module(0).bootStrap);
    EXPECT_EQ(l.module(0).baudrate, 0u);
    l.line.run(500);
    EXPECT_FALSE(l.rt.out.pulses);
    setThrottle(l.rt, false);
    EXPECT_GT(l.framesIn(0, 500), 50);
  }
}

// While the port opens
TEST(RtSwitch, EndsTheOpeningOfAPort)
{
  SwitchTest l;
  const uint8_t token = l.request(OP_PASSTHROUGH, 1);
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.run(100);
  // The push has ended before the keys count, so a second one ends the port
  l.pressKeys();
  EXPECT_EQ(l.result(token), -1);
  EXPECT_FALSE(l.module(1).supply);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l.line.run(20);
  EXPECT_EQ(l.result(token), STATUS_CANCELLED);
  EXPECT_GT(l.framesIn(1, 500), 50);
}

TEST(RtSwitch, AfterAPortWithoutPulses)
{
  // During a hold
  SwitchTest l("checks", false);
  l.open(OP_PASSTHROUGH, 0);
  l.close();
  l.line.run(20);
  EXPECT_FALSE(l.module(0).supply);
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(2000, [&] { return !l.ui.waiting(); });
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  setThrottle(l.rt, false);
  EXPECT_GT(l.framesIn(0, 500), 50);

  // Without a model
  l.setBadTrim();
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_INVALID);
  l.open(OP_PASSTHROUGH, 1);
  l.close();
  l.line.run(20);
  l.setBadTrim(0);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  EXPECT_GT(l.framesIn(1, 500), 50);
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}

// ---- During the time without supply

struct RtSwitchPause : testing::Test, SwitchTest {
  // Until the pulses are off
  void begin()
  {
    startPush(TARGET_MODEL, MODEL_B);
    untilPulses(false);
  }
};

TEST_F(RtSwitchPause, ConfirmationEndsAtItsTime)
{
  const uint8_t token = request(OP_REBOOT);
  line.run(9850);
  begin();
  EXPECT_EQ(result(token), -1);
  line.runUntil(500, [&] { return result(token) >= 0; });
  EXPECT_EQ(result(token), STATUS_CANCELLED);
  EXPECT_FALSE(rt.out.pulses);
}

TEST_F(RtSwitchPause, KeyPressCountsAfterIt)
{
  for (bool shortPress : {false, true}) {
    const uint8_t token = request(OP_PASSTHROUGH, 1);
    line.run(50);
    rt.in.keys = TEST_CONFIRM_KEYS;
    line.run(shortPress ? 700 : 850);
    startPush(TARGET_MODEL, shortPress ? MODEL_A : MODEL_B);
    untilPulses(false);
    line.run(shortPress ? 50 : 180);
    rt.in.keys = 0;
    EXPECT_EQ(result(token), -1);
    line.run(1000);
    EXPECT_EQ(result(token), shortPress ? -1 : STATUS_OK);
    EXPECT_EQ(module(1).baudrate == BAUD, !shortPress);
    close();
    line.run(500);
  }
}

// The RT would end before the new model is active
TEST_F(RtSwitchPause, RebootAfterIt)
{
  const uint8_t token = request(OP_REBOOT);
  line.run(50);
  rt.in.keys = TEST_CONFIRM_KEYS;
  line.run(850);
  begin();
  line.runUntil(1000, [&] { return result(token) >= 0; });
  EXPECT_EQ(result(token), STATUS_OK);
  EXPECT_EQ(lastAck(0), SYNC_OK);
}

// The radio does nothing but change models
TEST_F(RtSwitchPause, BatteryIsMeasured)
{
  line.run(500);
  EXPECT_EQ(rt.out.vbat, 80);
  rt.in.battery = 70;
  for (int i = 0; i < 80; i++)
    EXPECT_EQ(push(TARGET_MODEL, i % 2 ? MODEL_A : MODEL_B), SYNC_OK);
  EXPECT_EQ(rt.out.vbat, 70);
}

// Commands wait, a reset of the old model does not reach the new one
TEST_F(RtSwitchPause, CommandsWait)
{
  images.set(FIELD_TIMER, 1, 77);
  begin();
  rt.in.switches[TEST_SW_RESET] = 2;
  const uint8_t token = sendCmd(
      CmdTimer{CMD_TIMER, 0, TIMER_OP_SET, 2, 55});
  line.run(150);
  EXPECT_EQ(result(token), -1);
  EXPECT_FALSE(rt.out.pulses);
  line.run(400);
  EXPECT_EQ(result(token), STATUS_OK);
  EXPECT_EQ(+ui.timers.timers[2].value, 55);
}

TEST_F(RtSwitchPause, LinkReset)
{
  setMixWeight(40);
  begin();
  received.clear();
  resetLink();
  line.run(1000);
  EXPECT_TRUE(all(MSG_SYNC_ACK).empty());
  ASSERT_EQ(all(MSG_STATE_SUMMARY).size(), 1u);
  EXPECT_EQ(+ui.summary.modelId, MODEL_B);
  EXPECT_EQ(+ui.summary.imageCrc, images.readImages().modelCrc);
  EXPECT_TRUE(rt.out.pulses);
  EXPECT_EQ(push(TARGET_MODEL, MODEL_A), SYNC_OK);
}

// ---- Activation of the model

TEST(RtSwitch, TimersAndSensors)
{
  SwitchTest l;
  l.images.set(FIELD_TIMER, 1, 77);
  l.images.set(FIELD_SENSOR_CONSUMPTION, 3, 1234);
  l.line.run(2000);
  call(l.rt, TestCall::TELEM_VALUE, 5, 50);
  l.line.run(300);
  EXPECT_GT(l.rt.out.timers[0], 1);
  EXPECT_NE(l.ui.telem[5].item.timeout, -2);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(l.rt.out.timers[0], 0);
  l.line.run(300);
  EXPECT_EQ(+l.ui.timers.timers[1].value, 77);
  EXPECT_EQ(+l.ui.telem[3].item.value, 1234);
  EXPECT_NE(l.ui.telem[3].item.timeout, -2);
  EXPECT_EQ(l.ui.telem[5].item.timeout, -2);
}

TEST(RtSwitch, StickySwitchOfTheModel)
{
  SwitchTest l;
  for (int state : {1, 0, 1}) {
    l.images.set(FIELD_STICKY, 0, state);
    EXPECT_EQ(l.push(TARGET_MODEL, state ? MODEL_B : MODEL_A), SYNC_OK);
    l.line.run(100);
    EXPECT_EQ(l.ui.fast.lsStates >> TEST_STICKY_SWITCH & 1, (uint64_t)state);
  }
}

// The function is active in both models, so it runs once in each
TEST(RtSwitch, SpecialFunctionsBeginAgain)
{
  SwitchTest l;
  const auto count = [&] {
    int n = 0;
    for (const RtLink::Received& r : l.all(MSG_EV_AUDIO))
      n += r.msg.payload[0] == TEST_SOUND_1;
    return n;
  };
  l.rt.in.switches[TEST_SW_SOUND] = 2;
  l.line.run(1000);
  EXPECT_EQ(count(), 1);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l.line.run(1000);
  EXPECT_EQ(count(), 2);
}

// After the first 100 frames
TEST(RtSwitch, FailsafeValues)
{
  constexpr int TYPE_XJT_LITE = 14, HOLD = 1;
  SwitchTest l;
  l.images.calls.push_back({TestCall::MODULE_TYPE, 0, 0, TYPE_XJT_LITE, {}});
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  l.images.set(FIELD_FAILSAFE_MODE, 0, HOLD);
  l.startPush(TARGET_MODEL, MODEL_B);
  l.untilPulses(false);
  l.untilPulses(true);
  const uint32_t ms = l.line.runUntil(5000, [&] {
    const std::vector<uint8_t>& frame = l.rt.moduleTx[0];
    return frame.size() > 4 && frame[2] == 1 && frame[3] == 3 &&
           frame[4] & 0x40;
  });
  EXPECT_LT(ms, 1500u);
}

// The outputs are those of a radio that starts with this model
TEST(RtSwitch, CurvesOfDifferentLengths)
{
  RtLink fresh;
  RtLink l;
  for (RtLink* link : {&fresh, &l}) {
    link->connectUi();
    EXPECT_EQ(link->push(TARGET_RADIO), SYNC_OK);
    if (link == &l) {
      link->images.set(FIELD_CURVES, 0, 12);
      EXPECT_EQ(link->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    }
    link->images.set(FIELD_CURVES, 0, 5);
    EXPECT_EQ(link->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  }
  int different = 0;
  for (int raw = 400; raw < 3700; raw += 300) {
    for (RtLink* link : {&fresh, &l}) {
      for (int i = 0; i < 4; i++) link->rt.in.analogs[i] = raw;
      link->line.run(300);
    }
    for (int ch = 0; ch < 4; ch++)
      EXPECT_EQ(+l.ui.fast.channels[ch], +fresh.ui.fast.channels[ch])
          << raw << ", " << ch;
    different += l.ui.fast.channels[0] != l.ui.fast.channels[1];
  }
  EXPECT_GT(different, 5);
}

// ---- Checks before RF starts

TEST(RtSwitch, HoldOfTheNewModel)
{
  SwitchTest l;
  call(l.images, TestCall::THROTTLE_WARNING, 0, 1);
  setThrottle(l.rt, true);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l.line.run(1000);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.rt.out.patterns[1], 1);
  // The command does not release it
  EXPECT_EQ(l.command(CMD_STARTUP_ACK, HOLD_SWITCHES), STATUS_OK);
  l.line.run(100);
  EXPECT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  setThrottle(l.rt, false);
  l.line.run(50);
  EXPECT_TRUE(l.rt.out.pulses);
}

TEST(RtSwitch, ReleasedHoldBeginsAgain)
{
  SwitchTest l("checks", false);
  // The pot is wrong, too. The command releases only this hold.
  l.rt.in.analogs[TEST_CHECKED_POT] = 0;
  l.line.run(50);
  EXPECT_EQ(l.command(CMD_STARTUP_ACK, HOLD_POTS), STATUS_OK);
  l.line.run(50);
  EXPECT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(l.rt.out.startupHold, HOLD_THROTTLE | HOLD_POTS);
  setThrottle(l.rt, false);
  l.line.run(50);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.command(CMD_STARTUP_ACK, HOLD_POTS), STATUS_OK);
  l.line.run(50);
  EXPECT_TRUE(l.rt.out.pulses);
}

// Pressed during the hold of the old model, in the period of the switch
TEST(RtSwitch, KeysDoNotSkipTheHoldOfTheNewModel)
{
  SwitchTest l("checks", false);
  l.line.run(100);
  EXPECT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(500, [&] {
    l.rt.calls.push_back(
        {TestCall::BLOCK_TASK, TestCall::TASK_HOUSEKEEPING, 0, 2, {}});
    return l.ui.link.idle();
  });
  EXPECT_TRUE(l.all(MSG_SYNC_ACK).empty());
  l.rt.in.keys = TEST_SKIP_KEYS;
  l.line.run(500);
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  EXPECT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  EXPECT_FALSE(l.rt.out.pulses);
  l.rt.in.keys = 0;
  l.line.run(100);
  l.rt.in.keys = TEST_SKIP_KEYS;
  l.line.run(100);
  EXPECT_TRUE(l.rt.out.pulses);
}

// RF was on before, so a lost calibration does not keep it off, but a hold
// does. Then the calibration counts again.
TEST(RtSwitch, WithoutACalibration)
{
  for (bool hold : {false, true}) {
    SwitchTest l;
    call(l.rt, TestCall::SET_CHECKSUM, 0, 0);
    l.line.run(100);
    EXPECT_TRUE(l.rt.out.pulses);
    call(l.images, TestCall::WARN_SWITCH, 0, 1);
    l.rt.in.switches[0] = hold ? 2 : 0;
    EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
    EXPECT_EQ(l.rt.out.startupHold, hold ? HOLD_SWITCHES : 0);
    EXPECT_EQ(l.rt.out.pulses, !hold);
    l.rt.in.switches[0] = 0;
    l.line.run(100);
    EXPECT_EQ(l.rt.out.startupHold, 0);
    EXPECT_EQ(l.rt.out.pulses, !hold);
    EXPECT_EQ(l.rt.out.patterns[7], hold);
    EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
    l.line.run(50);
    EXPECT_TRUE(l.rt.out.pulses);
  }
}

// The first calibration, with the throttle up
TEST(RtSwitch, ThrottleAfterTheCalibration)
{
  RtLink l("uncalibrated");
  l.connectUi();
  call(l.images, TestCall::THROTTLE_WARNING, 0, 1);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(l.rt.out.startupHold, 0);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.command(CMD_CALIB, CALIB_STEP_MIDPOINT), STATUS_OK);
  l.line.run(100);
  EXPECT_EQ(l.command(CMD_CALIB, CALIB_STEP_MOVE_STICKS), STATUS_OK);
  for (int raw : {100, 3900, 2048}) {
    for (int i = 0; i < 4; i++) l.rt.in.analogs[i] = raw;
    l.line.run(300);
  }
  EXPECT_EQ(l.command(CMD_CALIB, CALIB_STEP_STORE), STATUS_OK);
  l.line.run(500);
  EXPECT_EQ(l.rt.out.startupHold, HOLD_THROTTLE);
  EXPECT_FALSE(l.rt.out.pulses);
  l.rt.in.analogs[TEST_THROTTLE_INPUT] = 100;
  l.line.run(500);
  EXPECT_TRUE(l.rt.out.pulses);
}

// Without a UI
TEST(RtSwitch, PatternsOfTheStates)
{
  RtProcess empty;
  empty.run(1000);
  EXPECT_EQ(empty.out.patterns[5], 1);
  EXPECT_EQ(empty.out.patterns[6], 0);
  call(empty, TestCall::STATE, 0, SUMMARY_NO_MODEL);
  empty.run(3000);
  EXPECT_EQ(empty.out.patterns[5], 1);
  EXPECT_EQ(empty.out.patterns[6], 1);
  call(empty, TestCall::BEEP_MODE, 0, -2);  // quiet
  call(empty, TestCall::STATE, 0, SUMMARY_NO_RADIO);
  empty.run(100);
  EXPECT_EQ(empty.out.patterns[5], 1);

  RtProcess uncalibrated("uncalibrated");
  uncalibrated.run(5000);
  EXPECT_EQ(uncalibrated.out.patterns[7], 1);
}
