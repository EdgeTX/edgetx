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

// Outputs of the Lua mixer scripts: their values in the mixer, what replaces
// them, and the start of RF with a script that controls the throttle

#include "store_test.h"

// Outputs of two scripts, each on the channel of the same number
constexpr int HOLD_CH = 4;   // output 1 of script 1, fallback HOLD
constexpr int VALUE_CH = 5;  // output 2 of script 1, fallback VALUE
constexpr int OTHER_CH = 6;  // output 1 of script 2, HOLD
constexpr int CONFIGURED = -512;

constexpr uint8_t RUNS = LUAMIX_OK;
constexpr uint8_t FAILED = 3;

struct RtLua : StoreTest {
  int16_t out[PROTO_SCRIPTS][PROTO_SCRIPT_OUTPUTS] = {};
  uint8_t state[PROTO_SCRIPTS] = {};
  uint16_t scripts = 3;  // that the table contains
  bool sending = false;
  uint32_t sentMs = 0;

  void send()
  {
    LuamixTable table;
    for (int i = 0; i < PROTO_SCRIPTS; i++)
      if (scripts & 1 << i)
        table.add(i, state[i], out[i], PROTO_SCRIPT_OUTPUTS);
    l->ui.luamixOut(table);
    sentMs = l->line.now;
  }

  // The UI sends the table now and every 50 ms
  void startSending()
  {
    sending = true;
    send();
  }

  // Values of output 1 and 2 of script 1
  void set(int first, int second)
  {
    out[0][0] = first;
    out[0][1] = second;
    startSending();
  }

  StoreLink& begin(int cause, const char* image = nullptr)
  {
    sending = false;
    start(cause, image);
    const auto afterStep = l->rt.afterStep;
    l->rt.afterStep = [this, afterStep] {
      afterStep();
      if (sending && l->line.now - sentMs >= 50) send();
    };
    return *l;
  }

  void setImages()
  {
    l->images.set(FIELD_MIX_SOURCE, HOLD_CH, TEST_LUA_1);
    l->images.set(FIELD_MIX_SOURCE, VALUE_CH, TEST_LUA_1 + 1);
    l->images.set(FIELD_MIX_SOURCE, OTHER_CH, TEST_LUA_1 + 6);
    l->images.set(FIELD_LUA_FALLBACK, 1, CONFIGURED);
  }

  // A throttle needs output 1 of script 1
  void mark(bool on = true) { l->images.set(FIELD_LUA_THROTTLE, 0, on); }

  // A new RT with these settings, connected
  void load(bool marked = false, const char* image = "basic")
  {
    begin(STEP_POWER_ON, image);
    setImages();
    mark(marked);
    l->connectUi();
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    if (!marked) {
      EXPECT_TRUE(l->untilRf(true));
    }
    l->line.run(20);
  }

  int channel(int ch) const { return l->rt.out.channels[ch]; }

  void expectChannels(int hold, int value, uint32_t ms = 1)
  {
    while (ms--) {
      l->line.step();
      ASSERT_EQ(channel(HOLD_CH), hold) << l->line.now;
      ASSERT_EQ(channel(VALUE_CH), value) << l->line.now;
    }
  }

  void expectOff(uint8_t holds, uint32_t ms = 1000)
  {
    while (ms--) {
      l->line.step();
      ASSERT_FALSE(l->rfOn()) << l->line.now;
    }
    EXPECT_EQ(l->rt.out.startupHold, holds);
  }

  // Nothing reaches the RT
  void unplug() { l->line.pipe[UI_TO_RT].cfg.drops = 1000000; }

  void pressSkipKeys()
  {
    l->rt.in.keys = TEST_SKIP_KEYS;
    l->line.run(100);
    l->rt.in.keys = 0;
  }
};

TEST_F(RtLua, FallbackBeforeTheFirstTable)
{
  load();
  expectChannels(0, CONFIGURED, 5000);
}

TEST_F(RtLua, ValuesReachTheMixer)
{
  load();
  set(614, -300);
  l->line.run(300);
  expectChannels(614, -300, 2000);
  // In one step: the UI has never been away
  set(-700, 1024);
  l->line.run(20);
  expectChannels(-700, 1024, 100);
}

TEST_F(RtLua, LossAndReturn)
{
  load();
  set(800, 800);
  l->line.run(500);
  expectChannels(800, 800);

  // From the last table on
  send();
  sending = false;
  const uint32_t start = l->line.now;
  while (channel(VALUE_CH) == 800 && l->line.now - start < 1000) {
    l->line.step();
    ASSERT_EQ(channel(HOLD_CH), 800);
  }
  EXPECT_GE(l->line.now - start, 300u);
  EXPECT_LE(l->line.now - start, 312u);
  expectChannels(800, CONFIGURED, 5000);

  // Linearly in 250 ms
  set(-1024, 1024);
  int last[2] = {800, CONFIGURED};
  uint32_t first = 0, end = 0;
  while (!end && l->line.now - sentMs < 1000) {
    l->line.step();
    const int now[2] = {channel(HOLD_CH), channel(VALUE_CH)};
    if (!first && now[0] != 800) first = l->line.now;
    EXPECT_LE(now[0], last[0]);
    EXPECT_GE(now[1], last[1]);
    EXPECT_LE(last[0] - now[0], 45);  // 5 ms
    EXPECT_LE(now[1] - last[1], 45);
    if (first && l->line.now - first == 125) {
      EXPECT_NEAR(now[0], -112, 60);
      EXPECT_NEAR(now[1], 256, 60);
    }
    memcpy(last, now, sizeof(last));
    if (now[0] == -1024 && now[1] == 1024) end = l->line.now;
  }
  ASSERT_NE(end, 0u);
  EXPECT_NEAR(end - first, 250, 8);
  expectChannels(-1024, 1024, 500);
}

TEST_F(RtLua, TargetChangesDuringTheReturn)
{
  load();
  set(1000, 0);
  l->line.run(500);
  sending = false;
  l->line.run(500);
  set(-1000, 0);
  l->line.run(130);
  EXPECT_NEAR(channel(HOLD_CH), 0, 100);
  set(1000, 0);
  l->line.run(20);
  EXPECT_EQ(channel(HOLD_CH), 1000);
  l->line.run(100);
  set(-1000, 0);  // the return is over
  l->line.run(20);
  EXPECT_EQ(channel(HOLD_CH), -1000);
}

TEST_F(RtLua, Limits)
{
  load();
  set(32767, -32768);
  l->line.run(400);
  expectChannels(1024, -1024, 10);
  // The limits of the channel must not hide a larger value
  l->images.set(FIELD_MIX_WEIGHT, HOLD_CH, 50);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l->line.run(10);
  expectChannels(512, -1024, 100);
}

// A table replaces the last one completely
TEST_F(RtLua, TableWithoutAScriptOrOutput)
{
  load();
  set(700, 700);
  out[1][0] = 300;
  l->line.run(400);
  EXPECT_EQ(channel(OTHER_CH), 300);
  scripts = 2;
  send();
  l->line.run(20);
  expectChannels(0, 0, 500);
  EXPECT_EQ(channel(OTHER_CH), 300);

  sending = false;
  l->ui.luamixOut(0, RUNS, out[0], 1);
  l->line.run(20);
  expectChannels(700, 0, 100);
  EXPECT_EQ(channel(OTHER_CH), 0);
}

TEST_F(RtLua, LinesOfAFailedScriptStayOff)
{
  load();
  set(600, 600);
  l->line.run(400);
  state[0] = FAILED;
  send();
  l->line.run(20);
  expectChannels(0, 0, 100);
  sending = false;
  expectChannels(0, 0, 5000);
}

TEST_F(RtLua, NoReturnFromAValueBeforeAnError)
{
  load();
  set(800, 800);
  l->line.run(400);
  state[0] = FAILED;
  send();
  l->line.run(20);
  sending = false;
  expectChannels(0, 0, 1000);
  state[0] = RUNS;
  set(-1024, -1024);
  while (channel(HOLD_CH) == 0 && l->line.now - sentMs < 100) l->line.step();
  EXPECT_EQ(channel(HOLD_CH), -1024);
  EXPECT_EQ(channel(VALUE_CH), -1024);
  expectChannels(-1024, -1024, 300);
}

TEST_F(RtLua, NewFallbackDuringTheLoss)
{
  load();
  set(600, 600);
  l->line.run(400);
  sending = false;
  l->line.run(500);
  l->images.set(FIELD_LUA_FALLBACK, 0, 250);
  l->images.set(FIELD_LUA_FALLBACK, 1, TEST_LUA_HOLD);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l->line.run(10);
  expectChannels(250, 600, 500);
}

TEST_F(RtLua, PushOfTheSameModel)
{
  load();
  set(600, 700);
  l->line.run(400);
  l->rt.afterStep = [this, afterStep = l->rt.afterStep] {
    afterStep();
    EXPECT_EQ(channel(HOLD_CH), 600);
    EXPECT_EQ(channel(VALUE_CH), 700);
  };
  l->weight(50);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l->line.run(500);
}

TEST_F(RtLua, NothingOfTheOldModel)
{
  load();
  set(600, 700);
  l->line.run(400);
  sending = false;
  l->images.set(FIELD_LUA_FALLBACK, 1, 333);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_TRUE(l->untilRf(true));
  l->line.run(5);
  expectChannels(0, 333, 1000);
  // The first table of B
  set(-900, -900);
  l->line.run(60);
  EXPECT_LT(channel(HOLD_CH), -50);
  EXPECT_GT(channel(HOLD_CH), -400);
  l->line.run(300);
  expectChannels(-900, -900, 100);
}

TEST_F(RtLua, ColdStart)
{
  load();
  set(600, 700);
  waitForWrite();
  begin(STEP_POWER_ON);
  EXPECT_TRUE(l->untilRf(true));
  l->line.run(20);
  expectChannels(0, CONFIGURED, 1000);
}

// ---- RF waits for a script that controls the throttle

struct RtLuaHold : RtLua {
};

// The value of channel n in the frame of the external module
static int inFrame(const CrossfireModules& modules, int n)
{
  return modules.channel(1, n);
}

TEST_F(RtLuaHold, UntilTheScriptRuns)
{
  load(true);
  expectOff(HOLD_LUA);
  EXPECT_EQ(l->rt.out.patterns[1], 1);
  EXPECT_EQ(l->framesIn(1, 100), 0);

  set(-1024, 0);
  while (!l->framesIn(1, 1)) ASSERT_LT(l->line.now, 5000u);
  EXPECT_NEAR(inFrame(l->modules, HOLD_CH), 172, 2);  // no transition
  EXPECT_NEAR(inFrame(l->modules, VALUE_CH), 992, 2);
  EXPECT_TRUE(l->rfOn());
  EXPECT_EQ(l->rt.out.startupHold, 0);
  expectChannels(-1024, 0, 500);
}

TEST_F(RtLuaHold, EachStateExceptOk)
{
  load(true);
  for (uint8_t other : {1, 2, 3, 254, (int)LUAMIX_NOT_RUN}) {
    state[0] = other;
    startSending();
    expectOff(HOLD_LUA);
  }
  scripts = 2;  // the slot is empty
  startSending();
  expectOff(HOLD_LUA);
  scripts = 3;
  state[0] = RUNS;
  send();
  EXPECT_TRUE(l->untilRf(true, 100));
}

// A state of another script does not matter
TEST_F(RtLuaHold, OnlyTheMarkedScript)
{
  load(true);
  state[1] = FAILED;
  startSending();
  EXPECT_TRUE(l->untilRf(true, 100));
}

TEST_F(RtLuaHold, NoMark)
{
  load();
  EXPECT_TRUE(l->rfOn());
}

TEST_F(RtLuaHold, WithoutAUi)
{
  load(true);
  unplug();
  for (int second = 0; second < 60; second++) {
    l->line.run(1000);
    ASSERT_FALSE(l->rt.ended);
    ASSERT_FALSE(l->rfOn());
    ASSERT_EQ(l->rt.out.startupHold, HOLD_LUA);
  }
  EXPECT_EQ(l->rt.out.patterns[1], 1);
}

TEST_F(RtLuaHold, KeysButNoCommand)
{
  load(true);
  const CmdOneArg ack = {CMD_STARTUP_ACK, 0, HOLD_LUA};
  EXPECT_FALSE(l->ui.request(MSG_CMD, &ack, sizeof(ack)));  // not valid
  EXPECT_EQ(l->command(CMD_STARTUP_ACK, HOLD_SWITCHES | HOLD_POTS), STATUS_OK);
  expectOff(HOLD_LUA);
  pressSkipKeys();
  EXPECT_TRUE(l->rfOn());
  expectChannels(0, CONFIGURED, 1000);
  EXPECT_EQ(l->rt.out.startupHold, 0);
}

// The last value is old when the other hold ends
TEST_F(RtLuaHold, UiLostDuringAnotherHold)
{
  load(true, "checks");
  l->setThrottle(true);
  set(500, 0);
  l->line.run(500);
  expectOff(HOLD_THROTTLE);
  sending = false;
  l->line.run(400);
  expectOff(HOLD_THROTTLE | HOLD_LUA);
  l->setThrottle(false);
  expectOff(HOLD_LUA);
  startSending();
  EXPECT_TRUE(l->untilRf(true, 100));
}

TEST_F(RtLuaHold, WithTheHoldOfTheThrottle)
{
  begin(STEP_POWER_ON, "checks");
  setImages();
  mark();
  l->connectUi();
  l->setThrottle(true);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l->line.run(20);
  expectOff(HOLD_THROTTLE | HOLD_LUA);
  startSending();
  expectOff(HOLD_THROTTLE);
  l->setThrottle(false);
  EXPECT_TRUE(l->untilRf(true, 100));
}

TEST_F(RtLuaHold, FlightResetAndNewMarkWithRfOn)
{
  load();
  mark();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  EXPECT_EQ(l->command(CMD_FLIGHT_RESET, 1), STATUS_OK);
  for (int ms = 0; ms < 3000; ms++) {
    l->line.step();
    ASSERT_EQ(l->rt.out.startupHold, 0);
    ASSERT_TRUE(l->rfOn());
  }
}

// A menu does not start RF
TEST_F(RtLuaHold, ChangeOfTheModel)
{
  for (int change = 0; change < 3; change++) {
    SCOPED_TRACE(change);
    load(true);
    expectOff(HOLD_LUA, 100);
    mark(false);
    if (change == 0) l->images.set(FIELD_LUA_FALLBACK, 0, 0);
    if (change == 1) l->images.set(FIELD_MIX_SOURCE, HOLD_CH, 0);
    if (change == 2) {  // the script is deleted
      scripts = 2;
      startSending();
    }
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    expectOff(HOLD_LUA, 2000);
    if (change == 2) {
      // Selected again
      EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
      EXPECT_TRUE(l->untilRf(true));
      scripts = 3;
      continue;
    }
    pressSkipKeys();
    EXPECT_TRUE(l->rfOn());
    // The next start forgets it
    l->call(TestCall::STOP_PULSES);
    l->line.run(5);
    EXPECT_FALSE(l->rfOn());
    EXPECT_TRUE(l->untilRf(true));
  }
}

TEST_F(RtLuaHold, MarkAddedDuringAnotherHold)
{
  begin(STEP_POWER_ON, "checks");
  setImages();
  l->connectUi();
  l->setThrottle(true);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  expectOff(HOLD_THROTTLE);
  mark();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  expectOff(HOLD_THROTTLE | HOLD_LUA);
}

// Also before the radio settings are there
TEST_F(RtLuaHold, MarkGoneBeforeTheRadioSettings)
{
  begin(STEP_POWER_ON);
  setImages();
  mark();
  l->connectUi();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l->line.run(100);
  EXPECT_EQ(l->rt.out.startupHold, 0);  // nothing is evaluated
  mark(false);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
  expectOff(HOLD_LUA);
}

TEST_F(RtLuaHold, ModelSwitchWithRfOn)
{
  load();
  set(500, 500);
  l->line.run(300);
  sending = false;
  mark();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  expectOff(HOLD_LUA);
  set(-700, 0);
  EXPECT_TRUE(l->untilRf(true, 100));
  l->line.run(5);
  expectChannels(-700, 0, 300);
}

// ---- With the memory of the RT

struct RtLuaStore : RtLua {
};

TEST_F(RtLuaStore, ResetKeepsTheLastValue)
{
  for (bool ui : {false, true}) {
    SCOPED_TRACE(ui);
    load();
    mark();  // does not matter with RF on
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    set(614, 614);
    l->line.run(1000);
    end();
    begin(STEP_SOFTWARE);
    if (!ui) unplug();
    expectFastPath();
    EXPECT_EQ(l->rt.out.startupHold, 0);
    // 992 + 614 * 4 / 5
    ASSERT_GE(l->modules.channelFrames[1], 1);
    EXPECT_NEAR(inFrame(l->modules, HOLD_CH), 1483, 2);
    expectChannels(614, CONFIGURED, 1000);
    if (!ui) continue;
    l->connectUi();
    expectChannels(614, CONFIGURED, 1000);
    set(-614, CONFIGURED);
    l->line.run(130);
    EXPECT_NEAR(channel(HOLD_CH), 0, 100);  // on the way
    l->line.run(150);
    expectChannels(-614, CONFIGURED, 100);
  }
}

// From the first frame on
TEST_F(RtLuaStore, ResetAfterALongLoss)
{
  load();
  set(614, 614);
  l->line.run(1000);
  sending = false;
  l->line.run(10000);
  end();
  begin(STEP_SOFTWARE);
  while (!l->modules.channelFrames[1] && l->line.now < 1000) l->line.step();
  ASSERT_GE(l->modules.channelFrames[1], 1);
  EXPECT_NEAR(inFrame(l->modules, VALUE_CH), 992 - 410, 2);
  EXPECT_NEAR(inFrame(l->modules, HOLD_CH), 1483, 2);
  expectChannels(614, CONFIGURED, 1000);
}

TEST_F(RtLuaStore, ResetWithAFailedScript)
{
  load();
  set(614, 614);
  l->line.run(400);
  state[0] = FAILED;
  send();
  l->line.run(1000);
  end();
  begin(STEP_SOFTWARE);
  l->line.run(100);
  EXPECT_TRUE(l->rfOn());
  expectChannels(0, 0, 1000);
}

TEST_F(RtLuaStore, DamagedBlock)
{
  load(true);
  set(614, 614);
  EXPECT_TRUE(l->untilRf(true, 100));
  waitForWrite();
  end();
  Bytes block = noInit();
  for (int i = 0; i < 2; i++)  // the last state of a script
    block[NOINIT_STATE + (i + 1) * NOINIT_STATE_SIZE - 4] ^= 1;
  setNoInit(block);
  begin(STEP_SOFTWARE);
  expectColdPath();
  expectOff(HOLD_LUA);
  l->connectUi();
  startSending();
  EXPECT_TRUE(l->untilRf(true, 200));
}

TEST_F(RtLuaStore, PowerOnWithoutAUi)
{
  load(true);
  set(614, 614);
  EXPECT_TRUE(l->untilRf(true, 100));
  waitForWrite();
  begin(STEP_POWER_ON);
  unplug();
  expectOff(HOLD_LUA, 10000);
  pressSkipKeys();
  EXPECT_TRUE(l->rfOn());
  expectChannels(0, CONFIGURED, 500);
}

TEST_F(RtLuaStore, FirstPushWithoutTheMark)
{
  load(true);
  set(614, 614);
  EXPECT_TRUE(l->untilRf(true, 100));
  waitForWrite();
  begin(STEP_POWER_ON);
  l->connectUi();
  expectOff(HOLD_LUA, 100);
  l->images.set(FIELD_LUA_FALLBACK, 0, -1024);
  setImages();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  EXPECT_TRUE(l->untilRf(true));
}

// The UI comes after the keys have started RF
TEST_F(RtLuaStore, FirstPushAfterTheKeys)
{
  enum { SAME, MODEL, RADIO };
  for (int differs : {SAME, MODEL, RADIO}) {
    SCOPED_TRACE(differs);
    load(true);
    set(614, 614);
    EXPECT_TRUE(l->untilRf(true, 100));
    waitForWrite();
    begin(STEP_POWER_ON);
    l->line.run(500);
    pressSkipKeys();
    EXPECT_TRUE(l->rfOn());
    setImages();
    mark();
    if (differs == MODEL) l->weight(77);
    if (differs == RADIO) l->images.set(FIELD_BATTERY_WARNING, 0, 66);
    l->connectUi();
    int offMs = 0;
    const auto afterStep = l->rt.afterStep;
    l->rt.afterStep = [&, afterStep] {
      afterStep();
      offMs += !l->rfOn();
    };
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    l->line.run(1000);
    if (differs == SAME) {
      EXPECT_EQ(offMs, 0);
      continue;
    }
    expectOff(HOLD_LUA);
    startSending();
    EXPECT_TRUE(l->untilRf(true, 100));
  }
}
