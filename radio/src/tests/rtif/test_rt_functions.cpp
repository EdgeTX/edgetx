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

// Special functions of the RT while the UI starts

#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

static constexpr uint8_t RUNNING = 1, RELOADING = 3;  // UI_HEARTBEAT.luaState
static constexpr uint8_t DOWN = 2;
static constexpr uint32_t NEVER = UINT32_MAX;

static void flipDown(RtLink& l, TestSwitch sw) { l.rt.in.switches[sw] = DOWN; }

static bool vibrates(RtLink& l, uint32_t ms)
{
  l.line.runUntil(ms, [&] { return l.rt.out.vibrator != 0; });
  return l.rt.out.vibrator;
}

// Sound 2 of the switch is not played at a start
static void expectOnlySound1(RtLink& l)
{
  const auto sounds = l.all(MSG_EV_AUDIO);
  ASSERT_EQ(sounds.size(), 1u);
  EXPECT_EQ(sounds[0].msg.payload[0], TEST_SOUND_1);
}

// These control the model and never wait for the UI
static void expectTrimAndReset(RtLink& l)
{
  EXPECT_GT(l.rt.out.timers[0], 0);
  EXPECT_EQ(l.rt.out.trim, 0);
  l.rt.in.analogs[0] = 2300;
  l.line.run(500);
  flipDown(l, TEST_SW_TRIM);
  flipDown(l, TEST_SW_RESET);
  l.line.run(100);
  EXPECT_EQ(l.rt.out.timers[0], 0);
  EXPECT_GT(l.rt.out.trim, 0);
}

TEST(RtFunctions, WaitWhileScriptsLoad)
{
  RtLink l("basic");
  l.rt.in.analogs[0] = 600;  // logical switches off, they play a sound
  l.ui.luaState = RELOADING;
  l.connectUi();
  l.line.run(500);
  l.received.clear();
  flipDown(l, TEST_SW_SOUND);
  flipDown(l, TEST_SW_HAPTIC);
  EXPECT_FALSE(vibrates(l, 1000));
  EXPECT_TRUE(l.all(MSG_EV_AUDIO).empty());

  l.ui.luaState = RUNNING;
  EXPECT_TRUE(vibrates(l, 200));
  l.line.run(1000);
  expectOnlySound1(l);
}

TEST(RtFunctions, RunAgainWhenTheUiEndsWhileScriptsLoad)
{
  RtLink l("basic");
  l.ui.luaState = RELOADING;
  l.connectUi();
  flipDown(l, TEST_SW_HAPTIC);
  EXPECT_FALSE(vibrates(l, 1000));
  l.line.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  EXPECT_TRUE(vibrates(l, 500));
  EXPECT_FALSE(l.rt.out.uiLink);
}

TEST(RtFunctions, TrimAndResetDoNotWaitForScripts)
{
  RtLink l("basic");
  l.ui.luaState = RELOADING;
  l.connectUi();
  expectTrimAndReset(l);
}

TEST(RtFunctions, TrimAndResetWorkWithoutAUi)
{
  RtLink l("basic");
  l.line.startMs[0] = NEVER;
  l.line.run(1000);
  expectTrimAndReset(l);
}

// The switches are down when the radio starts, long before the UI
TEST(RtFunctions, ActiveAtTheStartWaitForTheUi)
{
  RtLink l("basic");
  l.line.startMs[0] = 3000;
  l.rt.in.analogs[0] = 600;  // logical switches off, they play a sound
  flipDown(l, TEST_SW_SOUND);
  flipDown(l, TEST_SW_HAPTIC);
  l.line.run(500);  // the start itself vibrates
  EXPECT_FALSE(vibrates(l, 2500));
  l.line.runUntil(3000, [&] { return l.ui.link.up(); });
  EXPECT_TRUE(vibrates(l, 2000));
  EXPECT_TRUE(l.rt.out.uiLink);
  l.line.run(1000);
  expectOnlySound1(l);

  // Not again after a new start of the UI
  l.received.clear();
  l.ui.cfg.bootId += 0x100;
  l.ui.start(l.line.now);
  l.line.runUntil(100, [&] { return !l.rt.out.uiLink; });
  EXPECT_FALSE(l.rt.out.uiLink);
  EXPECT_FALSE(vibrates(l, 3000));
  EXPECT_TRUE(l.rt.out.uiLink);
  EXPECT_TRUE(l.all(MSG_EV_AUDIO).empty());
}
