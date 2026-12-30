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

// Start after a reset: the RT goes on with RF from the no-init block, or it
// starts cold

#include "store_test.h"

struct RtRestart : StoreTest {};

// ---- RF goes on

TEST_F(RtRestart, RfGoesOn)
{
  startNew();
  l->weight(40);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  uint32_t bootId = 0;
  for (int cause : {STEP_WATCHDOG, STEP_SOFTWARE, STEP_PIN}) {
    l->call(TestCall::SET_TRIM, 0, 0, 42 + cause);
    l->line.run(120);
    const int32_t timer = l->rt.out.timers[0];
    const auto images = l->readImages();
    restart(cause);
    expectFastPath();
    EXPECT_GT(l->framesIn(0, 100), 10);
    EXPECT_GE(l->rt.out.timers[0], timer - 1);
    EXPECT_LE(l->rt.out.timers[0], timer + 1);
    EXPECT_EQ(l->rt.out.trim, 42 + cause);
    EXPECT_EQ(l->readImages().modelCrc, images.modelCrc);
    EXPECT_EQ(l->readImages().radioCrc, images.radioCrc);
    EXPECT_EQ(model(), MODEL_A);
    EXPECT_EQ(l->ui.summary.flags, 0);
    EXPECT_NE(word(noInit(), NOINIT_BOOT_ID), bootId);
    bootId = word(noInit(), NOINIT_BOOT_ID);
  }
}

// The first frame needs the answer of the module to the ping
TEST_F(RtRestart, FirstFrameIsFast)
{
  startNew();
  restart(STEP_WATCHDOG);
  const uint32_t ms = l->line.runUntil(
      1000, [&] { return l->modules.channelFrames[0] > 0; });
  EXPECT_LE(ms, 100u);
}

TEST_F(RtRestart, AfterTheWatchdog)
{
  for (uint8_t task : {TestCall::TASK_TIMER, TestCall::TASK_HOUSEKEEPING}) {
    startNew();
    l->call(TestCall::BLOCK_TASK, task, 0, 1000);
    const uint32_t ms = l->line.runUntil(1000, [&] { return l->rt.ended; });
    EXPECT_TRUE(l->rt.out.watchdogReset);
    EXPECT_LE(ms, 710u);
    restart(STEP_WATCHDOG);
    expectFastPath();
  }
}

TEST_F(RtRestart, Curves)
{
  startNew();
  l->images.set(FIELD_CURVES, 0, 9);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  const auto outputs = [&] {
    std::vector<int> result;
    for (int raw = 400; raw < 3700; raw += 700) {
      for (int i = 0; i < 4; i++) l->rt.in.analogs[i] = raw;
      l->line.run(300);
      for (int ch = 0; ch < 4; ch++) result.push_back(+l->ui.fast.channels[ch]);
    }
    return result;
  };
  l->connectUi();
  const std::vector<int> before = outputs();
  l->line.run(2500);
  restart();
  l->connectUi();
  EXPECT_EQ(outputs(), before);
  // The same with the slots
  losePower();
  l->connectUi();
  EXPECT_TRUE(l->rfOn());
  EXPECT_EQ(outputs(), before);
}

TEST_F(RtRestart, TrimsAndOffsetsBelongTogether)
{
  for (int ms : {10, 1000}) {
    startNew();
    l->call(TestCall::SET_TRIM, 0, 0, 100);
    l->line.run(200);
    const int offset = l->read().limitOffset[0];
    EXPECT_EQ(l->command(CmdTrimOp{CMD_TRIM_OP, 0, TRIM_OP_TRIMS_TO_OFFSET, 0}),
              STATUS_OK);
    l->line.run(ms);
    const int trim = l->rt.out.trim;
    const int newOffset = l->read().limitOffset[0];
    EXPECT_NE(newOffset, offset);
    restart();
    l->line.run(100);
    EXPECT_TRUE(l->rfOn());
    EXPECT_EQ(l->rt.out.trim, trim);
    EXPECT_EQ(l->read().limitOffset[0], newOffset);
  }
}

TEST_F(RtRestart, StickySwitches)
{
  startNew();
  l->toggle(TEST_STICKY_SWITCH, true);
  restart();
  l->connectUi();
  EXPECT_TRUE(l->ui.fast.lsStates >> TEST_STICKY_SWITCH & 1);
  l->toggle(TEST_STICKY_SWITCH, false);
  restart();
  l->connectUi();
  EXPECT_FALSE(l->ui.fast.lsStates >> TEST_STICKY_SWITCH & 1);
}

TEST_F(RtRestart, FlexSwitch)
{
  constexpr int POT_SWITCH = 7;
  constexpr int SW = 10;
  startNew();
  l->images.set(FIELD_POT_TYPE, 0, POT_SWITCH);
  l->images.set(FIELD_SWITCH_TYPE, SW, 3);
  l->images.set(FIELD_FLEX_INPUT, TEST_FLEX_SWITCH, 0);
  l->images.set(FIELD_MIX_SWITCH, 3, SW);
  EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  // The switch moves during the reset
  for (bool down : {true, false}) {
    l->line.run(120);
    restart(STEP_WATCHDOG);
    l->rt.in.analogs[TEST_POT_1] = down ? 4000 : 100;
    l->rt.in.analogs[3] = 4000;  // the stick of the mix
    EXPECT_LE(l->line.runUntil(
                  1000, [&] { return l->modules.channelFrames[0] > 0; }),
              100u);
    ASSERT_EQ(l->modules.channelFrames[0], 1);
    if (down)
      EXPECT_GT(l->modules.channel(0, 3), 1500);
    else
      EXPECT_EQ(l->modules.channel(0, 3), 992);
    l->connectUi();
    l->line.run(300);
    EXPECT_EQ(l->ui.inputs.switches >> 2 * SW & 3, down ? 2u : 0u);
  }
}

TEST_F(RtRestart, PersistentSensor)
{
  startNew();
  l->images.set(FIELD_SENSOR_CONSUMPTION, 3, 1234);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l->line.run(500);
  restart();
  l->line.run(20);
  l->connectUi();
  l->line.run(1500);
  EXPECT_EQ(+l->ui.telem[3].item.value, 1234);
}

// What the RT has changed itself is newer than the values of the UI, also after
// a reset
TEST_F(RtRestart, RtNewer)
{
  start(STEP_POWER_ON, "basic");
  l->rt.run(300);
  l->call(TestCall::SET_TRIM, 2, 0, 33);
  l->rt.run(150);
  restart();
  l->connectUi();
  ASSERT_TRUE(l->ui.request(MSG_OWNED_DUMP_REQ, nullptr, 0));
  l->line.run(300);
  ASSERT_TRUE(l->ui.dumpComplete);
  for (int i = 0; i < l->ui.dumpCount; i++) {
    const bool changed =
        (l->ui.dump[i].field & ~OWNED_RT_NEWER) == OWNED_TRIM &&
        l->ui.dump[i].idx == 2;
    EXPECT_EQ((l->ui.dump[i].field & OWNED_RT_NEWER) != 0, changed) << i;
  }
}

// ---- Changes while the images are stored

TEST_F(RtRestart, PatchDuringTheStore)
{
  for (uint8_t target : {TARGET_RADIO, TARGET_MODEL}) {
    startNew();
    const int place = 700;
    l->call(TestCall::AT_POINT, TestCall::POINT_STORE, 0, 1);
    l->call(TestCall::SET_BYTE, target, 5, place);
    l->call(TestCall::PATCH, target, 1, place);
    l->line.step();  // these calls wait
    l->call(TestCall::PATCH, target, 1, place);
    l->line.run(25);
    const auto images = l->readImages();
    end();
    const Bytes block = noInit();
    const Bytes& image = target == TARGET_MODEL ? images.model : images.radio;
    EXPECT_EQ(image[place], 5);
    EXPECT_EQ(block[(target == TARGET_MODEL ? NOINIT_MODEL : NOINIT_RADIO) +
                    place],
              5);
    start(STEP_SOFTWARE);
    expectFastPath();
  }
}

TEST_F(RtRestart, ResetDuringTheStore)
{
  startNew();
  l->call(TestCall::AT_POINT, TestCall::POINT_STORE, 0, 1);
  l->call(TestCall::RESET);
  l->line.step();
  l->call(TestCall::PATCH, TARGET_MODEL, 1, 0);
  l->line.run(20);
  ASSERT_TRUE(l->rt.ended);
  restart();
  expectColdPath();
}

// The images are stored, the state that belongs to them is not yet
TEST_F(RtRestart, ResetBeforeTheState)
{
  startNew();
  end();
  Bytes b = noInit();
  setWord(b, NOINIT_IMAGE, word(b, NOINIT_IMAGE) + 1);
  setNoInit(b);
  start(STEP_SOFTWARE);
  expectColdPath();
}

// ---- A damaged block

struct RtRestartDamaged : StoreTest {
  void expectCold(const Bytes& block, const std::string& what)
  {
    SCOPED_TRACE(what);
    setNoInit(block);
    start(STEP_SOFTWARE);
    expectColdPath();
    // The slots have both images
    EXPECT_TRUE(l->untilRf(true));
    end();
  }
};

TEST_F(RtRestartDamaged, EachField)
{
  startWritten();
  end();
  const Bytes good = noInit();
  const int states[] = {NOINIT_STATE, NOINIT_STATE + NOINIT_STATE_SIZE};
  std::vector<std::vector<int>> places = {
      {NOINIT_CAUSE},     {NOINIT_CAUSE + 4},  {NOINIT_MAGIC},
      {NOINIT_BUILD_ID},  {NOINIT_BOOT_ID},    {NOINIT_HDR_CRC},
      {NOINIT_IMAGE},     {NOINIT_IMAGE + 4},  {NOINIT_IMAGE + 8},
      {NOINIT_MODEL + 9}, {NOINIT_RADIO + 900}};
  for (int offset : {0, 4, 8, STATE_PULSES_ON, STATE_OWNED + 5,
                     NOINIT_STATE_SIZE - 1})
    places.push_back({states[0] + offset, states[1] + offset});
  for (const std::vector<int>& place : places) {
    Bytes b = good;
    if (place[0] == NOINIT_CAUSE || place[0] == NOINIT_CAUSE + 4) {
      // The host program writes this pair, except for cause 0
      setPair(b, NOINIT_CAUSE, STEP_SOFTWARE);
      b[place[0]] ^= 4;
      setNoInit(b);
      start(0);
      expectColdPath();
      end();
      continue;
    }
    for (int p : place) b[p] ^= 1;
    expectCold(b, std::to_string(place[0]));
  }
  setNoInit(good);
  start(STEP_SOFTWARE);
  expectFastPath();
}

TEST_F(RtRestartDamaged, RandomContents)
{
  startWritten();
  end();
  std::mt19937 rng(1);
  Bytes b(NOINIT_SIZE);
  for (uint8_t& byte : b) byte = rng();
  expectCold(b, "random");
}

// Each CRC is right
TEST_F(RtRestartDamaged, BadValues)
{
  startWritten();
  l->breakModel();
  const Bytes bad = l->images.readImages().model;
  end();
  const Bytes good = noInit();
  Bytes b = good;
  std::copy(bad.begin(), bad.end(), &b[NOINIT_MODEL]);
  correctImageCrc(b);
  expectCold(b, "model");

  const auto withState = [&](int offset, uint8_t value) {
    b = good;
    for (int i : {0, 1}) {
      b[NOINIT_STATE + i * NOINIT_STATE_SIZE + offset] = value;
      correctStateCrc(b, i);
    }
    return b;
  };
  expectCold(withState(STATE_OWNED + 1, 0xF0), "trim mode");
  expectCold(withState(STATE_TIMER_STATE, 4), "timer state");
  expectCold(withState(STATE_PULSES_ON, 0), "pulses off");
  // Changes nothing
  setNoInit(withState(STATE_PULSES_ON, 1));
  start(STEP_SOFTWARE);
  expectFastPath();
}

// Only the newest state counts
TEST_F(RtRestartDamaged, OlderStateWithPulses)
{
  startWritten();
  end();
  Bytes b = noInit();
  const int s[] = {NOINIT_STATE, NOINIT_STATE + NOINIT_STATE_SIZE};
  const int newest = word(b, s[1]) > word(b, s[0]);
  b[s[newest] + STATE_PULSES_ON] = 0;
  correctStateCrc(b, newest);
  expectCold(b, "newest state");
}

TEST_F(RtRestart, IgnoresAllMemory)
{
  startWritten();
  end();
  Bytes b = noInit();
  setPair(b, NOINIT_IGNORE, 1);
  setPair(b, 0, 3);  // attempts
  setNoInit(b);
  start(STEP_WATCHDOG);
  EXPECT_EQ(flags(), SUMMARY_NO_RADIO | SUMMARY_NO_MODEL);
  end();
  b = noInit();
  EXPECT_EQ(word(b, NOINIT_IGNORE), 1u);
  EXPECT_EQ(word(b, 0), 3u);
  EXPECT_EQ(word(b, NOINIT_MAGIC), 0u);
  start(STEP_WATCHDOG);
  l->line.run(5100);
  EXPECT_FALSE(l->rfOn());
  end();
  b = noInit();
  for (int pair : {0, NOINIT_IGNORE}) {
    EXPECT_EQ(word(b, pair), 0u);
    EXPECT_EQ(word(b, pair + 4), ~0u);
  }
  // The slots are still there
  start(STEP_WATCHDOG);
  EXPECT_EQ(model(), MODEL_A);
}

// ---- Resets while RF is off or about to be

// In each period of the switch: never the old model
TEST_F(RtRestart, DuringAModelSwitch)
{
  bool started = false;
  for (int ms = 0; ms < 300 && !started; ms += 10) {
    SCOPED_TRACE(ms);
    startWritten();
    l->weight(40);
    l->startPush(TARGET_MODEL, MODEL_B);
    ASSERT_TRUE(l->untilRf(false));
    l->line.run(ms);
    started = l->rfOn();
    restart();
    if (started) {
      // The mixer had not switched the modules on yet
      EXPECT_TRUE(l->untilRf(true, 20));
      EXPECT_EQ(model(), MODEL_B);
    } else {
      expectColdPath();
      // Before the first operation of the flash the old model is still there
      const uint32_t active = model();
      if (ms) {
        EXPECT_EQ(active, 0u);
      }
    }
  }
  EXPECT_TRUE(started);
}

TEST_F(RtRestart, WithAnOpenModule)
{
  startWritten();
  l->sendCmd(CmdOneArg{CMD_MODULE_BOOT, 0, 1});
  l->line.run(50);
  l->rt.in.keys = TEST_CONFIRM_KEYS;
  l->line.run(1025);
  l->rt.in.keys = 0;
  l->line.run(20);  // the module is off now
  EXPECT_TRUE(l->rfOn());
  restart(STEP_WATCHDOG);
  expectColdPath();
  EXPECT_TRUE(l->untilRf(true));
  EXPECT_FALSE(l->rt.out.modules[0].bootStrap);
}

TEST_F(RtRestart, WhileAModuleRestarts)
{
  startWritten();
  EXPECT_EQ(l->command(CmdOneArg{CMD_RESTART_MODULE, 0, 1}), STATUS_OK);
  l->line.runUntil(100, [&] { return !l->rt.out.modules[1].supply; });
  restart(STEP_WATCHDOG);
  expectColdPath();
}

// The block has the calibration to go back to
TEST_F(RtRestart, DuringACalibration)
{
  startWritten();
  const auto calib = l->read();
  EXPECT_EQ(l->command(CMD_CALIB, 1), STATUS_OK);
  EXPECT_EQ(l->command(CMD_CALIB, 2), STATUS_OK);
  l->rt.in.analogs[TEST_POT_1] = 100;
  l->call(TestCall::PATCH, TARGET_RADIO, 1, 0);
  l->line.run(200);
  restart(STEP_WATCHDOG);
  l->line.run(50);
  const auto after = l->read();
  for (int i = 0; i < 9; i++)
    for (int j = 0; j < 3; j++) EXPECT_EQ(after.calib[i][j], calib.calib[i][j]);
  EXPECT_EQ(after.chkSum, calib.chkSum);
}

// ---- Reboot by command

struct RtReboot : StoreTest {
  // Returns the time from the confirmation to the reset
  uint32_t reboot()
  {
    l->sendCmd(CmdReboot{CMD_REBOOT, 0, 0});
    l->line.run(50);
    l->rt.in.keys = TEST_CONFIRM_KEYS;
    l->line.run(1000);
    const uint32_t ms = l->line.runUntil(1200, [&] { return l->rt.ended; });
    EXPECT_TRUE(l->rt.out.resetRequested);
    return ms;
  }
};

TEST_F(RtReboot, StartsCold)
{
  startWritten();
  const Bytes before = flash();
  EXPECT_LE(reboot(), 330u);
  const Bytes b = noInit();
  EXPECT_EQ(word(b, NOINIT_MAGIC), 0u);
  EXPECT_EQ(word(b, 8), 0u);  // rfPins
  EXPECT_EQ(flash(), before);
  start(STEP_SOFTWARE);
  expectColdPath();
  EXPECT_EQ(model(), MODEL_A);
}

// The write has begun when the reboot is confirmed: it completes
TEST_F(RtReboot, CompletesAWrite)
{
  startWritten();
  l->line.run(STEP_INTERVAL_S * 1000);
  l->call(TestCall::MIXER_PERIOD, 0, 0, 40);
  l->call(TestCall::FLASH, 20, 2);
  l->weight(40);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l->line.run(1000);
  l->call(TestCall::FLASH_FAULT);  // counts from now on
  EXPECT_LE(reboot(), 1000u);
  EXPECT_EQ(l->rt.out.flashOps, MODEL_OPS);
  start(STEP_SOFTWARE);
  EXPECT_EQ(model(), MODEL_B);
}

// A write becomes due while the RT waits for the acknowledgement of its answer
TEST_F(RtReboot, StartsNoWrite)
{
  startWritten();
  l->line.run(STEP_INTERVAL_S * 1000);
  l->weight(40);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  const uint32_t pushed = l->line.now;
  l->line.run(850);
  l->call(TestCall::FLASH_FAULT);  // counts from now on
  l->line.lose = [](Direction dir, uint8_t type) {
    return dir == RT_TO_UI &&
           (type == MSG_CMD_RESULT || type == MSG_EV_CONFIRM_DONE);
  };
  reboot();
  EXPECT_GT(l->line.now - pushed, 2100u);
  EXPECT_LT(l->line.now - pushed, 2300u);
  EXPECT_EQ(l->rt.out.flashOps, 0u);
  start(STEP_SOFTWARE);
  EXPECT_EQ(model(), 0u);
}

// A flash that hangs does not hold it up for longer than 1 s
TEST_F(RtReboot, FlashHangs)
{
  startNew();
  l->line.run(1000);
  l->call(TestCall::FLASH_FAULT, 4, 3, 30000);
  EXPECT_LE(reboot(), 1000u);
  EXPECT_LE(l->rt.out.flashOps, 4u);
  start(STEP_SOFTWARE);
  expectColdPath();
  EXPECT_EQ(model(), 0u);
}

// ---- Function switches, with the second board

struct RtFunctionSwitchesRestart : StoreTest {
  static constexpr int FIRST = 6;

  void begin(int start = 2)
  {
    startNew();
    for (int i = 0; i < 6; i++) {
      l->images.set(FIELD_CFS_TYPE, i, 2);
      l->images.set(FIELD_CFS_START, i, start);
    }
  }
  int states() { return l->read().functionSwitches; }
  void press(int sw)
  {
    l->rt.in.switches[FIRST + sw] = 2;
    l->line.run(50);
    l->rt.in.switches[FIRST + sw] = 0;
    l->line.run(50);
  }
};

TEST_F(RtFunctionSwitchesRestart, KeepTheirState)
{
  begin(0);  // off at a start
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  press(0);
  press(2);
  l->line.run(120);
  EXPECT_EQ(states(), 0b101);
  restart();
  l->line.run(20);
  EXPECT_EQ(states(), 0b101);
}

// Number 1 is momentary, number 3 is not. Both are held during the reset.
TEST_F(RtFunctionSwitchesRestart, PressedDuringTheReset)
{
  for (bool released : {false, true}) {
    begin();
    l->images.set(FIELD_CFS_TYPE, 1, 1);  // SWITCH_TOGGLE
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    for (int sw : {1, 3}) l->rt.in.switches[FIRST + sw] = 2;
    l->line.run(250);
    EXPECT_EQ(states(), 0b1010);
    restart();
    for (int sw : {1, 3}) l->rt.in.switches[FIRST + sw] = released ? 0 : 2;
    l->line.run(100);
    EXPECT_EQ(states(), released ? 0b1000 : 0b1010);
    for (int sw : {1, 3}) l->rt.in.switches[FIRST + sw] = 0;
    l->line.run(100);
    EXPECT_EQ(states(), 0b1000);
  }
}

// A special function pushes a switch for 10 s, which is on meanwhile. After the
// reset the push begins again, or ends if the function is off now.
TEST_F(RtFunctionSwitchesRestart, PushedByAFunction)
{
  for (bool active : {true, false}) {
    begin();
    l->images.set(FIELD_CFS_TYPE, 1, 1);  // SWITCH_TOGGLE
    l->images.set(FIELD_CFS_PUSH, 1, 100);
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    l->line.run(200);
    l->rt.in.switches[TEST_SW_SOUND] = 3;
    l->line.run(500);
    EXPECT_EQ(states(), 0b10);
    restart();
    l->rt.in.switches[TEST_SW_SOUND] = active ? 3 : 1;
    l->line.run(500);
    EXPECT_EQ(states(), active ? 0b10 : 0);
    l->line.run(10000);
    EXPECT_EQ(states(), 0);
  }
}
