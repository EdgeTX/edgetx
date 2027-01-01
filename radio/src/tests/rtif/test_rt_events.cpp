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

// The events of the RT: sounds, vibration, popups, trims

#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

static constexpr uint8_t SOUND = 5;  // any one before the special sounds
static constexpr uint8_t UP = 0, DOWN = 2;

// Connected to a running RT, after the silence at its start
struct RtEvents : testing::Test {
  RtLink l{"basic"};

  void SetUp() override
  {
    l.connectUi();
    l.line.run(500);
    l.received.clear();
  }

  std::vector<uint8_t>& payload(uint8_t type, size_t n = 0)
  {
    static std::vector<uint8_t> bytes;
    bytes.clear();
    const auto msgs = l.all(type);
    if (msgs.size() > n)
      bytes.assign(msgs[n].msg.payload, msgs[n].msg.payload + msgs[n].msg.len);
    else
      ADD_FAILURE() << "message " << n << " of type " << +type << " is missing";
    return bytes;
  }

  // The play requests of a kind
  std::vector<RtLink::Received> plays(uint8_t kind) const
  {
    std::vector<RtLink::Received> result;
    for (const RtLink::Received& r : l.all(MSG_EV_PLAY))
      if (r.msg.payload[0] == kind) result.push_back(r);
    return result;
  }

  void flip(TestSwitch sw, uint8_t pos) { l.rt.in.switches[sw] = pos; }

  void call(uint8_t type, uint8_t index, int32_t value = 1)
  {
    l.rt.calls.push_back({type, index, 0, value, {}});
  }
};

using RtVibrator = RtEvents;
using RtWithoutVibrator = RtEvents;

// ---- One message for each request

TEST_F(RtEvents, Sound)
{
  flip(TEST_SW_SOUND, DOWN);
  l.line.run(500);
  const auto sounds = l.all(MSG_EV_AUDIO);
  ASSERT_EQ(sounds.size(), 2u);
  EXPECT_EQ(sounds[0].msg.payload[0], TEST_SOUND_1);
  EXPECT_EQ(sounds[1].msg.payload[0], TEST_SOUND_1 + 1);
}

TEST_F(RtEvents, NoSoundIsNoMessage)
{
  call(TestCall::AUDIO_EVENT, 0xFF);  // AU_NONE
  l.line.run(100);
  EXPECT_TRUE(l.all(MSG_EV_AUDIO).empty());
  EXPECT_EQ(l.rt.out.eventsDropped, 0u);
}

// The function repeats every second, the request has its number
TEST_F(RtEvents, TrackIsRepeated)
{
  flip(TEST_SW_TRACK, DOWN);
  l.line.run(3500);
  const auto files = plays(PLAY_FILE);
  ASSERT_EQ(files.size(), 4u);
  for (size_t i = 0; i < files.size(); i++) {
    if (i > 0) {
      EXPECT_NEAR(files[i].ms - files[i - 1].ms, 1000, 25);
    }
    const EvPlayFile e = l.as<EvPlayFile>(files[i]);
    EXPECT_EQ(e.playId, 3);
    EXPECT_FALSE(e.background);
    EXPECT_EQ(std::string((const char*)files[i].msg.payload + sizeof(e),
                          files[i].msg.len - sizeof(e)),
              TEST_TRACK);
  }
}

TEST_F(RtEvents, Value)
{
  l.rt.in.analogs[0] = 3000;
  l.line.run(500);
  flip(TEST_SW_VALUE, DOWN);
  l.line.run(500);
  const auto values = plays(PLAY_VALUE);
  ASSERT_EQ(values.size(), 1u);
  const EvPlayValue e = l.as<EvPlayValue>(values[0]);
  EXPECT_EQ(e.playId, 4);
  EXPECT_EQ(+e.source, TEST_STICK_1);
  EXPECT_EQ(+e.value, +l.ui.inputs.values[0].calibrated);
}

TEST_F(RtEvents, BackgroundMusic)
{
  flip(TEST_SW_MUSIC, DOWN);
  l.line.run(2000);
  flip(TEST_SW_MUSIC, UP);
  l.line.run(500);
  const auto files = plays(PLAY_FILE);
  EXPECT_LE(files.size(), 21u);
  ASSERT_GE(files.size(), 18u);
  const EvPlayFile e = l.as<EvPlayFile>(files[0]);
  EXPECT_TRUE(e.background);
  EXPECT_EQ(std::string((const char*)files[0].msg.payload + sizeof(e),
                        files[0].msg.len - sizeof(e)),
            TEST_MUSIC);
}

TEST_F(RtEvents, ModelEvents)
{
  l.rt.in.switches[TEST_SW_RESET] = 1;  // no function in the middle
  l.line.run(500);
  const auto moved = plays(PLAY_MODEL_EVENT);
  ASSERT_EQ(moved.size(), 1u);
  EXPECT_EQ(l.as<EvPlayModelEvent>(moved[0]).category, 3);
  EXPECT_EQ(l.as<EvPlayModelEvent>(moved[0]).index, 3 * TEST_SW_RESET + 1);
}

TEST_F(RtEvents, Trim)
{
  l.rt.in.trims = 2;  // trim 1 up
  l.line.run(200);
  l.rt.in.trims = 0;
  l.line.run(200);
  const auto tones = plays(PLAY_TRIM);
  ASSERT_EQ(tones.size(), 1u);
  EXPECT_EQ(+l.as<EvPlayTrim>(tones[0]).value, l.rt.out.trim);
  EXPECT_GT(l.rt.out.trim, 0);
  ASSERT_EQ(l.all(MSG_EV_DISPLAY).size(), 1u);
  EXPECT_EQ(payload(MSG_EV_DISPLAY)[0], 1);
}

TEST_F(RtEvents, Timers)
{
  flip(TEST_SW_TIMERS, DOWN);
  l.line.run(12500);
  const auto counts = plays(PLAY_COUNTDOWN);
  ASSERT_EQ(counts.size(), 11u);  // the change to 0 ends the countdown
  for (size_t i = 0; i < counts.size(); i++) {
    EXPECT_EQ(l.as<EvPlayCountdown>(counts[i]).timer, 1);
    EXPECT_EQ(+l.as<EvPlayCountdown>(counts[i]).value, 11 - (int)i);
  }
  const auto durations = plays(PLAY_DURATION);
  ASSERT_EQ(durations.size(), 1u);
  EXPECT_EQ(+l.as<EvPlayDuration>(durations[0]).seconds, 60);
  EXPECT_EQ(l.all(MSG_EV_AUDIO).size(), 1u);  // timer 2 has elapsed
}

TEST_F(RtEvents, Popups)
{
  for (int id = 0; id < RTIF_POPUP_COUNT; id++) call(TestCall::POPUP, id);
  l.line.run(100);
  ASSERT_EQ(l.all(MSG_EV_POPUP).size(), (size_t)RTIF_POPUP_COUNT);
  for (int id = 0; id < RTIF_POPUP_COUNT; id++)
    EXPECT_EQ(payload(MSG_EV_POPUP, id)[0], id);
}

// ---- Vibration: either the vibrator or a message. run.sh runs the last test
// with an RT without a vibrator.

TEST_F(RtVibrator, SpecialFunctionAndSound)
{
  bool on = false;
  const auto vibrates = [&] { return on = on || l.rt.out.vibrator; };
  flip(TEST_SW_HAPTIC, DOWN);
  l.line.runUntil(500, vibrates);
  EXPECT_TRUE(on);

  l.line.run(2000);
  EXPECT_FALSE(l.rt.out.vibrator);
  on = false;
  call(TestCall::AUDIO_EVENT, SOUND);
  l.line.runUntil(500, vibrates);
  EXPECT_TRUE(on);
  EXPECT_TRUE(l.all(MSG_EV_HAPTIC).empty());
}

TEST_F(RtVibrator, Countdown)
{
  flip(TEST_SW_TIMERS, DOWN);
  l.line.run(2000);  // 2 seconds are left before the countdown
  EXPECT_FALSE(l.rt.out.vibrator);
  int pulses = 0;
  bool before = false;
  for (int ms = 0; ms < 5000; ms++) {
    l.line.step();
    pulses += l.rt.out.vibrator && !before;
    before = l.rt.out.vibrator;
  }
  EXPECT_EQ(pulses, 5);
  EXPECT_TRUE(l.all(MSG_EV_HAPTIC).empty());
}

TEST_F(RtWithoutVibrator, OnlyTheSpecialFunctionIsAMessage)
{
  flip(TEST_SW_HAPTIC, DOWN);
  l.line.run(500);
  ASSERT_EQ(l.all(MSG_EV_HAPTIC).size(), 1u);
  EXPECT_EQ(payload(MSG_EV_HAPTIC)[0], TEST_VIBRATION);
  // The UI adds the vibration to these itself
  call(TestCall::AUDIO_EVENT, SOUND);
  // On this board it is the second function switch, now down while pressed
  l.rt.set(FIELD_CFS_TYPE, 1, 1);  // SWITCH_TOGGLE
  flip(TEST_SW_TIMERS, DOWN);
  l.line.run(4000);
  EXPECT_FALSE(plays(PLAY_COUNTDOWN).empty());
  EXPECT_EQ(l.all(MSG_EV_HAPTIC).size(), 1u);
  EXPECT_FALSE(l.rt.out.vibrator);
}

// ---- Queue

TEST_F(RtEvents, FullQueueDropsTheNewest)
{
  for (int i = 0; i < 30; i++) call(TestCall::AUDIO_EVENT, i);
  l.line.run(100);
  const auto sounds = l.all(MSG_EV_AUDIO);
  ASSERT_EQ(sounds.size(), 16u);
  for (int i = 0; i < 16; i++) EXPECT_EQ(sounds[i].msg.payload[0], i);
  EXPECT_EQ(l.rt.out.eventsDropped, 14u);
}

TEST_F(RtEvents, PopupsPassAFullQueue)
{
  call(TestCall::AUDIO_EVENT, SOUND, 30);
  call(TestCall::POPUP, 7);
  call(TestCall::POPUP, 3);
  l.line.run(100);
  ASSERT_EQ(l.all(MSG_EV_POPUP).size(), 2u);
  EXPECT_EQ(payload(MSG_EV_POPUP, 0)[0], 3);
  EXPECT_EQ(payload(MSG_EV_POPUP, 1)[0], 7);
}

// Nothing leaves the FIFO of the link for a moment
TEST_F(RtEvents, PopupWaitsForAFullLink)
{
  l.line.lose = [](Direction, uint8_t) { return true; };
  call(TestCall::AUDIO_EVENT, SOUND, 16);
  l.line.run(20);
  call(TestCall::POPUP, 4);
  l.line.run(20);
  l.line.lose = nullptr;
  l.line.run(1000);
  EXPECT_EQ(l.all(MSG_EV_AUDIO).size(), 16u);
  ASSERT_EQ(l.all(MSG_EV_POPUP).size(), 1u);
  EXPECT_EQ(payload(MSG_EV_POPUP)[0], 4);
}

// Many logical switches change in one mixer cycle, and one plays a sound
TEST_F(RtEvents, SoundAfterManyModelEvents)
{
  l.rt.in.analogs[0] = 600;
  l.line.run(500);
  l.received.clear();
  l.rt.in.analogs[0] = 3300;
  l.line.run(500);
  EXPECT_EQ(plays(PLAY_MODEL_EVENT).size(), (size_t)TEST_LOGICAL_SWITCHES);
  ASSERT_EQ(l.all(MSG_EV_AUDIO).size(), 1u);
  EXPECT_EQ(payload(MSG_EV_AUDIO)[0], TEST_SOUND_1 + 2);
  EXPECT_EQ(l.rt.out.eventsDropped, 0u);
}

// ---- Connection

TEST(RtEventsLink, OnlyPopupsWaitForTheUi)
{
  RtLink l;
  l.line.startMs[0] = 1000;
  l.line.run(500);
  l.rt.calls.push_back({TestCall::POPUP, 6, 0, 0, {}});
  l.rt.calls.push_back({TestCall::POPUP, 6, 0, 0, {}});
  l.rt.calls.push_back({TestCall::AUDIO_EVENT, SOUND, 0, 1, {}});
  l.line.runUntil(3000, [&] { return l.rt.out.uiLink != 0; });
  EXPECT_TRUE(l.rt.out.uiLink);
  EXPECT_TRUE(l.all(MSG_EV_POPUP).empty());
  l.line.run(100);
  EXPECT_EQ(l.all(MSG_EV_POPUP).size(), 1u);
  EXPECT_TRUE(l.all(MSG_EV_AUDIO).empty());
  EXPECT_EQ(l.rt.out.eventsDropped, 1u);
}

// The link of the RT is still up when the popup occurs
TEST_F(RtEvents, PopupWhileTheUiIsAway)
{
  l.line.lose = [](Direction, uint8_t) { return true; };
  l.line.run(500);
  EXPECT_FALSE(l.rt.out.uiLink);
  call(TestCall::POPUP, 7);
  l.line.run(3000);
  l.received.clear();
  l.line.lose = nullptr;
  l.line.run(3000);
  ASSERT_EQ(l.all(MSG_EV_POPUP).size(), 1u);
  EXPECT_EQ(payload(MSG_EV_POPUP)[0], 7);
}

TEST_F(RtEvents, NothingOldAfterAReconnection)
{
  // Events that nobody acknowledges reset the link
  l.line.lose = [](Direction, uint8_t) { return true; };
  call(TestCall::AUDIO_EVENT, SOUND, 30);
  l.line.run(5000);
  const uint32_t dropped = l.rt.out.eventsDropped;
  call(TestCall::AUDIO_EVENT, SOUND, 3);
  call(TestCall::POPUP, 2);
  l.rt.in.trims = 2;
  l.line.run(100);
  l.rt.in.trims = 0;
  l.line.run(100);
  EXPECT_EQ(l.rt.out.eventsDropped, dropped + 4);  // and the tone of the trim
  l.received.clear();
  l.line.lose = nullptr;
  l.line.run(3000);
  EXPECT_TRUE(l.ui.link.up());
  EXPECT_TRUE(l.all(MSG_EV_AUDIO).empty());
  EXPECT_TRUE(l.all(MSG_EV_PLAY).empty());
  EXPECT_TRUE(l.all(MSG_EV_DISPLAY).empty());
  EXPECT_EQ(l.all(MSG_EV_POPUP).size(), 1u);
}
