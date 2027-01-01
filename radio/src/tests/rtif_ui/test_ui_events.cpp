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

// Sounds, vibration and popups that the RT asks for

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "edgetx.h"
#include "gui/colorlcd/libui/dialog.h"
#include "os/sleep.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "switches.h"
#include "targets/simu/simulib.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

using Sounds = std::vector<std::string>;

extern uint32_t simuHapticValue;

struct UiEvents : public testing::Test {
  FakeRt rt;
  UiProgram ui;

  void SetUp() override
  {
    const std::string dir = ui.dir() + "/SOUNDS/en/FIRST/";
    std::filesystem::create_directories(dir);
    for (const char* name : {"SA-down.wav", "L1-on.wav", "L1-off.wav"})
      std::ofstream(dir + name).put('x');
    ASSERT_TRUE(ui.startToMainView());
    ui.run(1000);  // the silence after the load of a model
    uiSounds();
  }

  template <class T>
  void send(uint8_t type, const T& payload)
  {
    rt.send(type, payload);
    ui.run(100);
  }

  Bytes file(uint8_t playId, uint8_t background, const char* name)
  {
    const Bytes text(name, name + strlen(name));
    return bytesOf(EvPlayFile{PLAY_FILE, playId, background}) + text;
  }

  // Presses a key and releases it
  void press(uint8_t key)
  {
    Inputs inputs;
    inputs.tail.keys = 1 << key;
    send(MSG_ST_INPUTS, inputs.payload());
    inputs.tail.keys = 0;
    send(MSG_ST_INPUTS, inputs.payload());
    ui.run(200);
  }
};

TEST_F(UiEvents, Files)
{
  send(MSG_EV_PLAY, file(5, 0, "eight888"));
  EXPECT_EQ(uiSounds(), Sounds{"/SOUNDS/en/eight888.wav"});
  send(MSG_EV_PLAY, file(5, 0, "ab"));
  send(MSG_EV_PLAY, file(5, 0, "ab"));  // while the first one plays
  EXPECT_EQ(uiSounds(), Sounds{"/SOUNDS/en/ab.wav"});
  send(MSG_EV_PLAY, file(6, 1, "music"));
  EXPECT_TRUE(uiPlaysInBackground(6));
  EXPECT_EQ(uiSounds(), Sounds{});
}

TEST_F(UiEvents, Values)
{
  rt.fast.channels[0] = -512;
  ui.run(100);
  // The value of the message, not the present one
  send(MSG_EV_PLAY, EvPlayValue{PLAY_VALUE, 2, MIXSRC_FIRST_CH, 256});
  EXPECT_EQ(uiSounds(), Sounds{"/SOUNDS/en/SYSTEM/0025.wav"});
  // A sensor with one decimal: 12.3 is "12", "point 3", and its unit
  const EvPlayValue sensor = {PLAY_VALUE, 2, MIXSRC_FIRST_TELEM, 123};
  send(MSG_EV_PLAY, sensor);
  send(MSG_EV_PLAY, sensor);
  EXPECT_EQ(uiSounds().size(), 3u);

  for (int source : {MIXSRC_LAST_TELEM + 1, INT16_MAX, INT16_MIN, +MIXSRC_NONE})
    send(MSG_EV_PLAY, EvPlayValue{PLAY_VALUE, 2, (int16_t)source, 1});
  EXPECT_EQ(uiSounds(), Sounds{});
}

TEST_F(UiEvents, OtherSounds)
{
  send(MSG_EV_PLAY, EvPlayDuration{PLAY_DURATION, 60});
  EXPECT_EQ(uiSounds().size(), 2u);  // number and unit
  send(MSG_EV_PLAY,
       EvPlayModelEvent{PLAY_MODEL_EVENT, SWITCH_AUDIO_CATEGORY, 2, 0});
  EXPECT_EQ(uiSounds(), Sounds{"/SOUNDS/en/FIRST/SA-down.wav"});
  send(MSG_EV_PLAY,
       EvPlayModelEvent{PLAY_MODEL_EVENT, LOGICAL_SWITCH_AUDIO_CATEGORY, 0,
                        AUDIO_EVENT_ON});
  EXPECT_EQ(uiSounds(), Sounds{"/SOUNDS/en/FIRST/L1-on.wav"});
  send(MSG_EV_PLAY, EvPlayTrim{PLAY_TRIM, 50});
  EXPECT_EQ(uiSounds(), Sounds{"tone now"});
  g_model.timers[1].countdownBeep = COUNTDOWN_BEEPS;
  send(MSG_EV_PLAY, EvPlayCountdown{PLAY_COUNTDOWN, 1, 3});
  EXPECT_EQ(uiSounds(), Sounds{"tone now"});
  // The RT has moved the switch and sends its sound itself
  Inputs inputs;
  inputs.tail.switches = 2;
  send(MSG_ST_INPUTS, inputs.payload());
  EXPECT_EQ(uiSounds(), Sounds{});
}

TEST_F(UiEvents, VibrationAndTrims)
{
  const uint32_t before = simuHapticValue;
  send(MSG_EV_HAPTIC, EvHaptic{AU_SPECIAL_SOUND_LAST});
  EXPECT_EQ(simuHapticValue, before + 1);
  EXPECT_EQ(trimsDisplayMask, 0);
  send(MSG_EV_DISPLAY, EvDisplay{1 << 1});
  send(MSG_EV_DISPLAY, EvDisplay{1 << 3});
  EXPECT_EQ(trimsDisplayMask, 1 << 1 | 1 << 3);
  EXPECT_GT(trimsDisplayTimer, 170);
  ui.run(2200);
  EXPECT_EQ(trimsDisplayMask, 0);
}

TEST_F(UiEvents, AlarmWhileTheMainLoopIsBusy)
{
  lv_async_call([](void*) { sleep_ms(1000); }, nullptr);
  ui.run(100);
  rt.send(MSG_EV_AUDIO, EvAudio{AU_ERROR});
  rt.send(MSG_EV_PLAY, EvPlayTrim{PLAY_TRIM, 50});
  ui.run(20);
  EXPECT_EQ(uiSounds(), Sounds{"tone now"});
  ui.run(500);
  EXPECT_EQ(uiSounds(), Sounds{});
  ui.run(1000);
  EXPECT_EQ(uiSounds(), Sounds{"tone now"});  // the other one
}

static const char* popupText(int msgId)
{
  switch (msgId) {
    case RTIF_POPUP_BIND_OK:
      return STR_BIND_OK;
    case RTIF_POPUP_REGISTER_OK:
      return STR_REG_OK;
    case RTIF_POPUP_MODULE_INFO_UPGRADE:
    case RTIF_POPUP_MODULE_AUTH_UPGRADE:
      return STR_MODULE_UPGRADE_ALERT;
    case RTIF_POPUP_MODULE_AUTH_FAILURE:
      return STR_AUTH_FAILURE;
    case RTIF_POPUP_ANTENNA:
      return STR_ANTENNAPROBLEM;
    case RTIF_POPUP_TELEMETRY_FULL:
      return STR_TELEMETRYFULL;
    default:
      return STR_NO_FAILSAFE;
  }
}

TEST_F(UiEvents, EachPopup)
{
  for (int id = 0; id < RTIF_POPUP_COUNT; id++) {
    EXPECT_FALSE(uiShows(popupText(id))) << id;
    send(MSG_EV_POPUP, EvPopup{(uint8_t)id});
    EXPECT_TRUE(uiShows(popupText(id))) << id;
    press(KEY_EXIT);
    EXPECT_FALSE(uiShows(popupText(id))) << id;
  }
}

TEST_F(UiEvents, PopupsDuringAPopup)
{
  rt.send(MSG_EV_POPUP, EvPopup{RTIF_POPUP_BIND_OK});
  rt.send(MSG_EV_POPUP, EvPopup{RTIF_POPUP_TELEMETRY_FULL});
  rt.fast.channels[0] = 700;
  ui.run(300);
  EXPECT_TRUE(uiShows(STR_BIND_OK));
  EXPECT_TRUE(uiShows(STR_TELEMETRYFULL));
  EXPECT_EQ(channelOutputs[0], 700);
  press(KEY_EXIT);
  EXPECT_TRUE(uiShows(STR_BIND_OK));
  EXPECT_FALSE(uiShows(STR_TELEMETRYFULL));
  press(KEY_EXIT);
  EXPECT_FALSE(uiShows(STR_BIND_OK));
  send(MSG_EV_PLAY, file(5, 0, "after"));
  EXPECT_EQ(uiSounds().size(), 1u);
}

TEST_F(UiEvents, EventsOfAnOldModel)
{
  ui.call([this] {
    rt.send(MSG_EV_PLAY, file(5, 0, "old"));
    sleep_ms(20);
    strcpy(g_eeGeneral.currModelFilename, "model2.yml");
    ASSERT_FALSE(loadModel("model2.yml", false));
  });
  ui.run(1000);
  EXPECT_EQ(uiSounds(), Sounds{});
}

TEST(UiSplash, PopupIsVisible)
{
  FakeRt rt;
  UiProgram ui;
  ui.start();
  ui.run(1500);
  ASSERT_GT(lv_obj_get_child_cnt(lv_layer_top()), 0u);  // the splash screen
  rt.send(MSG_EV_POPUP, EvPopup{RTIF_POPUP_BIND_OK});
  ui.run(200);
  EXPECT_EQ(lv_obj_get_child_cnt(lv_layer_top()), 0u);
  EXPECT_TRUE(uiShows(STR_BIND_OK));
}

TEST_F(UiEvents, Vario)
{
  auto vario = [this] {
    uiSounds();
    ui.run(100);
    return uiSounds() == Sounds{"vario"};
  };
  rt.send(MSG_ST_TELEM, TelemItem{1, TELEM_NONE, 100, 500, 0, 500});
  rt.fast.functions[0] = 1u << FUNCTION_VARIO;
  EXPECT_FALSE(vario());  // no telemetry
  rt.fast.flags |= FAST_TELEM_STREAMING;
  ui.run(100);
  EXPECT_TRUE(vario());
  g_eeGeneral.fai = 1;
  EXPECT_FALSE(vario());
  g_eeGeneral.fai = 0;
  EXPECT_TRUE(vario());
  rt.alive = false;
  ui.run(400);
  EXPECT_FALSE(vario());
}

// ---- With the real RT

static int countOf(const Sounds& sounds, const std::string& name)
{
  return std::count(sounds.begin(), sounds.end(), "/SOUNDS/en/" + name);
}

struct UiRtEvents : public testing::Test {
  UiProgram ui;
};

TEST_F(UiRtEvents, FunctionThatIsActiveAtTheStart)
{
  ASSERT_TRUE(ui.startToMainView());
  Sounds all = uiSounds();
  for (int i = 0; i < 40; i++) {
    ui.run(100);
    for (auto& sound : uiSounds()) all.push_back(sound);
  }
  EXPECT_EQ(countOf(all, "start.wav"), 1);
  EXPECT_EQ(countOf(all, "again.wav"), 0);
}

TEST_F(UiRtEvents, RepeatedFunction)
{
  ASSERT_TRUE(ui.startToMainView());
  ui.run(1000);
  uiSounds();
  // The file is longer than the time between two repetitions
  simuSetSwitch(0, 1);
  ui.run(3500);
  EXPECT_EQ(countOf(uiSounds(), "again.wav"), 1);
  // Now it ends at once
  int count = 0;
  for (int i = 0; i < 30; i++) {
    ui.run(100);
    count += countOf(uiSounds(), "again.wav");
  }
  EXPECT_EQ(count, 3);
}

TEST_F(UiRtEvents, ValueAndSound)
{
  ASSERT_TRUE(ui.startToMainView());
  uiAnalogs[0] = 3500;
  ui.run(1000);
  uiSounds();
  simuSetSwitch(1, 1);
  simuSetSwitch(3, 1);
  ui.run(1000);
  const Sounds sounds = uiSounds();
  char file[20];
  snprintf(file, sizeof(file), "SYSTEM/%04d.wav",
           calcRESXto100(channelOutputs[0]));
  EXPECT_EQ(countOf(sounds, file), 1);
  EXPECT_EQ(std::count(sounds.begin(), sounds.end(), "tone"), 1);
}

TEST_F(UiRtEvents, PopupOfTheRt)
{
  ASSERT_TRUE(ui.startToMainView());
  ui.run(500);
  TestCall call = {};
  call.type = TestCall::POPUP;
  call.index = RTIF_POPUP_REGISTER_OK;
  rtHostCalls = {call};
  EXPECT_TRUE(ui.runUntil(2000, [] { return uiShows(STR_REG_OK); }));
  simuSetKey(KEY_EXIT, true);
  ui.run(200);
  simuSetKey(KEY_EXIT, false);
  ui.run(300);
  EXPECT_FALSE(uiShows(STR_REG_OK));
}
