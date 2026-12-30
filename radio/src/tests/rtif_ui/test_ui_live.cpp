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

// The UI beside a running RT: keys, positions, telemetry, throttle graph, and
// all mirrored values

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>

#include "edgetx.h"
#include "gui/colorlcd/libui/mainwindow.h"
#include "gui/colorlcd/model/preflight_checks.h"
#include "hal/adc_driver.h"
#include "os/sleep.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "storage/storage.h"
#include "switches.h"
#include "targets/simu/simulib.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

extern uint8_t potsPos[];
extern uint8_t trainerStatus;

// Reads the bytes of the RT program on their way to the UI
class RtTap
{
 public:
  std::map<uint8_t, Bytes> last;   // payload by type
  std::map<uint8_t, Bytes> items;  // of ST_TELEM by sensor
  int count[256] = {};             // messages by type
  std::function<bool(uint8_t)> lose = [](uint8_t) { return false; };

  RtTap()
  {
    rtHostStep = [this](const Bytes& rx, Bytes& tx) {
      Bytes in;
      rtHostProcessStep(rx, in);
      for (uint8_t byte : in) push(byte, tx);
    };
  }
  ~RtTap() { rtHostStep = rtHostProcessStep; }

  template <class T>
  T get(uint8_t type)
  {
    T value = {};
    EXPECT_GE(last[type].size(), sizeof(T)) << "type " << (int)type;
    if (last[type].size() >= sizeof(T))
      memcpy(&value, last[type].data(), sizeof(T));
    return value;
  }

 private:
  Assembler assembler_;

  void push(uint8_t byte, Bytes& tx)
  {
    size_t len;
    const uint8_t* msg = assembler_.push(byte, len);
    if (!msg) return;
    const uint8_t type = msg[3];
    if (lose(type)) return;
    const Bytes payload(msg + HEADER_LEN, msg + len);
    count[type]++;
    last[type] = payload;
    if (type == MSG_ST_TELEM) addItems(payload);
    uint8_t wire[MAX_WIRE];
    tx.insert(tx.end(), wire, wire + encodeFrame(msg, len, wire));
  }

  // The settings contain only sensors without an additional value
  void addItems(const Bytes& payload)
  {
    for (size_t i = 0; i < payload.size(); i += sizeof(TelemItem))
      items[payload[i]] = {payload.begin() + i,
                           payload.begin() + i + sizeof(TelemItem)};
  }
};

// Takes the keys in place of the main view
class KeyWindow : public Window
{
 public:
  std::vector<event_t> events;

  KeyWindow() : Window(MainWindow::instance(), {0, 0, 10, 10}) { pushLayer(); }
  void onEvent(event_t event) override { events.push_back(event); }
  int countOf(event_t event) const
  {
    return std::count(events.begin(), events.end(), event);
  }
};

static void setSensor(uint8_t index, int32_t value)
{
  TestCall call = {};
  call.type = TestCall::TELEM_VALUE;
  call.index = index;
  call.value = value;
  rtHostCalls.push_back(call);
}

static void setRssi(int32_t value)
{
  TestCall call = {};
  call.type = TestCall::TELEM_RSSI;
  call.value = value;
  rtHostCalls.push_back(call);
}

struct UiLive : public testing::Test {
  RtTap tap;
  UiProgram ui;

  void SetUp() override
  {
    const std::string dir = ui.dir() + "/SOUNDS/en/FIRST/";
    std::filesystem::create_directories(dir);
    std::ofstream(dir + "SA-down.wav").put('x');
    ASSERT_TRUE(ui.startToMainView());
    ui.run(1000);
  }
};

// ---- Keys and dialogs

TEST_F(UiLive, ShortPressDuringALongIteration)
{
  static KeyWindow* window;
  ui.call([] { window = new KeyWindow(); });
  for (int i = 0; i < 5; i++) {
    lv_async_call([](void*) { sleep_ms(100); }, nullptr);
    ui.run(20 + 10 * i);
    simuSetKey(KEY_MODEL, true);
    ui.run(60);
    simuSetKey(KEY_MODEL, false);
    ui.run(300);
    EXPECT_EQ(window->countOf(EVT_KEY_FIRST(KEY_MODEL)), i + 1);
    EXPECT_EQ(window->countOf(EVT_KEY_BREAK(KEY_MODEL)), i + 1);
  }
}

TEST_F(UiLive, KeyHeldWhileTheLinkIsLost)
{
  static KeyWindow* window;
  ui.call([] { window = new KeyWindow(); });
  simuSetKey(KEY_MODEL, true);
  ui.run(200);
  ASSERT_EQ(window->countOf(EVT_KEY_FIRST(KEY_MODEL)), 1);
  rtHostStep = [](const Bytes&, Bytes&) {};
  ui.run(350);
  EXPECT_EQ(readKeys(), 0u);
  ui.run(200);
  const size_t events = window->events.size();
  ui.run(2000);
  EXPECT_EQ(window->events.size(), events);  // no repetition

  rtHostStep = rtHostProcessStep;
  ASSERT_TRUE(ui.runUntil(1000, [] { return !uiLink.lost(); }));
  ui.run(1000);
  EXPECT_EQ(window->events.size(), events);
  simuSetKey(KEY_MODEL, false);
  ui.run(200);
  simuSetKey(KEY_MODEL, true);
  ui.run(100);
  EXPECT_EQ(window->countOf(EVT_KEY_FIRST(KEY_MODEL)), 2);
}

TEST_F(UiLive, ChecklistWaitsForTheUser)
{
  std::ofstream(ui.dir() + "/MODELS/FIRST.txt") << "Check this";
  ui.call([] {
    g_model.displayChecklist = 1;
    storageDirty(EE_MODEL);
    storageCheck(true);
  });
  static bool loaded;
  loaded = false;
  auto load = [](void*) {
    loadModel("model1.yml", true);
    loaded = true;
  };
  lv_async_call(load, nullptr);
  ui.run(2000);
  EXPECT_TRUE(uiShows("Check this"));
  for (int i = 0; i < 10; i++) {
    uiAnalogs[0] = 1000 + 200 * i;
    ui.run(1000);
    EXPECT_NEAR(channelOutputs[0], (uiAnalogs[0] - 2048) / 2, 20);
    EXPECT_NE(rtHostOut.uiLink, 0);
    EXPECT_TRUE(rtHostOut.pulses);
    EXPECT_EQ(uiBanner(), "");
  }
  EXPECT_FALSE(loaded);
  simuSetKey(KEY_EXIT, true);
  ui.run(100);
  simuSetKey(KEY_EXIT, false);
  ui.run(300);
  EXPECT_TRUE(loaded);
  EXPECT_FALSE(uiShows("Check this"));
}

// ---- Positions

TEST_F(UiLive, SoundOfAMovedSwitch)
{
  uiSounds();
  simuSetSwitch(0, 1);
  ui.run(900);
  const auto sounds = uiSounds();
  EXPECT_EQ(
      std::count(sounds.begin(), sounds.end(), "/SOUNDS/en/FIRST/SA-down.wav"),
      1);
  EXPECT_TRUE(getSwitch(SWSRC_FIRST_SWITCH + 2));
}

TEST_F(UiLive, MultiPositionPots)
{
  const int input = adcGetInputOffset(ADC_INPUT_FLEX) + 1;
  for (int positions : {3, 6}) {
    for (int deadZone = 0; deadZone < 8; deadZone++) {
      // The logical switches tell the position of the RT
      auto change = [&] {
        g_eeGeneral.stickDeadZone = deadZone;
        auto* calib = (StepsCalibData*)&g_eeGeneral.calib[input];
        calib->count = positions - 1;
        for (int i = 0; i < positions - 1; i++)
          calib->steps[i] = 128 * (i + 1) / positions;
        g_eeGeneral.chkSum = evalChkSum();
        for (int i = 0; i < positions; i++) {
          LogicalSwitchData& ls = g_model.logicalSw[10 + i];
          ls.func = LS_FUNC_AND;
          ls.v1 = SWSRC_FIRST_MULTIPOS_SWITCH + XPOTS_MULTIPOS_COUNT + i;
          ls.v2 = SWSRC_ON;
        }
        storageDirty(EE_GENERAL | EE_MODEL);
        storageCheck(true);
        loadModel("model1.yml", false);
      };
      ui.call(change);
      // The RT uses the new settings
      uiAnalogs[input] = 4095 / (2 * positions);
      ASSERT_TRUE(ui.runUntil(2000, [] {
        return rtifUiSynced() && getSwitch(SWSRC_FIRST_LOGICAL_SWITCH + 10);
      }));
      for (int i = 0; i < positions; i++) {
        uiAnalogs[input] = 4095 * (2 * i + 1) / (2 * positions);
        // As a menu asks while the user moves the pot
        swsrc_t moved = 0;
        for (int ms = 0; ms < 400; ms += 20) {
          ui.run(20);
          if (swsrc_t swtch = getMovedSwitch()) moved = swtch;
        }
        EXPECT_EQ(potsPos[1], i << 4 | i) << positions << " " << deadZone;
        EXPECT_EQ(anaIn(input),
                  std::min(i * (2 * RESX + 1) / (positions - 1), 2 * RESX));
        if (i > 0)
          EXPECT_EQ(moved,
                    SWSRC_FIRST_MULTIPOS_SWITCH + XPOTS_MULTIPOS_COUNT + i);
        for (int j = 0; j < positions; j++)
          EXPECT_EQ(getSwitch(SWSRC_FIRST_LOGICAL_SWITCH + 10 + j), i == j)
              << positions << " " << deadZone << " " << i;
      }
    }
  }
}

TEST_F(UiLive, RadioActivity)
{
  ui.run(4000);
  EXPECT_FALSE(getSwitch(SWSRC_RADIO_ACTIVITY));
  uiAnalogs[0] = 3500;
  ui.run(300);
  EXPECT_TRUE(getSwitch(SWSRC_RADIO_ACTIVITY));
  ui.run(4000);
  EXPECT_FALSE(getSwitch(SWSRC_RADIO_ACTIVITY));
}

// ---- Telemetry

TEST_F(UiLive, LostTelemetryMessage)
{
  setSensor(0, 55);
  ui.run(1000);
  ASSERT_EQ(telemetryItems[0].value, 550);
  int lost = 0;
  tap.lose = [&](uint8_t type) {
    lost += type == MSG_ST_TELEM;
    return type == MSG_ST_TELEM;
  };
  setSensor(0, 66);
  ui.run(300);
  EXPECT_GT(lost, 0);
  EXPECT_EQ(telemetryItems[0].value, 550);
  tap.lose = [](uint8_t) { return false; };
  EXPECT_TRUE(ui.runUntil(2000, [] { return telemetryItems[0].value == 660; }));
}

TEST_F(UiLive, RestartedRt)
{
  setSensor(0, 55);
  setRssi(70);
  ui.run(500);
  ASSERT_EQ(telemetryItems[0].value, 550);
  ASSERT_TRUE(TELEMETRY_STREAMING());
  rtHostKill();
  ASSERT_TRUE(
      ui.runUntil(1500, [] { return uiLink.peer() != UiLink::PEER_UP; }));
  ASSERT_TRUE(
      ui.runUntil(1500, [] { return uiLink.peer() == UiLink::PEER_UP; }));
  ui.run(2000);
  EXPECT_FALSE(telemetryItems[0].isAvailable());
  EXPECT_FALSE(TELEMETRY_STREAMING());
}

// The model stores no old positions of the switches
TEST_F(UiLive, NoSwitchWarningWithoutInputs)
{
  tap.lose = [](uint8_t) { return true; };
  ASSERT_TRUE(ui.runUntil(1500, rtifUiLinkLost));
  auto expectNothing = [] {
    g_model.switchWarning = 3;  // the first switch is not down
    setAllPreflightSwitchStates();
    EXPECT_EQ(g_model.switchWarning, 3u);
  };
  expectNothing();
  tap.lose = [](uint8_t type) { return type == MSG_ST_INPUTS; };
  ASSERT_TRUE(ui.runUntil(
      3000, [] { return !rtifUiLinkLost() && rtifUiMirrorOpen(); }));
  expectNothing();
  ui.run(60);
  EXPECT_EQ(uiBanner(), STR_RT_NO_ANSWER);
  tap.lose = [](uint8_t) { return false; };
  ui.run(200);
  setAllPreflightSwitchStates();
  EXPECT_NE(g_model.switchWarning, 3u);
}

static lv_obj_t* lastButtonMatrix(lv_obj_t* obj)
{
  for (int i = lv_obj_get_child_cnt(obj) - 1; i >= 0; i--)
    if (lv_obj_t* found = lastButtonMatrix(lv_obj_get_child(obj, i)))
      return found;
  return lv_obj_has_class(obj, &lv_btnmatrix_class) ? obj : nullptr;
}

// Nor the position of a pot
TEST_F(UiLive, NoPotWarningWithoutInputs)
{
  g_model.potsWarnMode = POTS_WARN_MANUAL;
  g_model.potsWarnEnabled = 0;
  ui.call([] { new PreflightChecks(); });
  ui.run(100);
  auto pressPot = [this] {
    ui.call([] {
      lv_obj_t* pots = lastButtonMatrix(lv_scr_act());
      ASSERT_TRUE(pots);
      uint8_t button = 0;
      lv_obj_add_state(pots, LV_STATE_EDITED);
      lv_event_send(pots, LV_EVENT_VALUE_CHANGED, &button);
    });
  };
  tap.lose = [](uint8_t) { return true; };
  ASSERT_TRUE(ui.runUntil(1500, rtifUiLinkLost));
  pressPot();
  EXPECT_EQ(g_model.potsWarnEnabled, 0u);
  ui.run(60);
  EXPECT_EQ(uiBanner(), STR_RT_NO_ANSWER);
  tap.lose = [](uint8_t) { return false; };
  ASSERT_TRUE(ui.runUntil(
      3000, [] { return !rtifUiLinkLost() && rtifUiMirrorOpen(); }));
  ui.run(200);
  pressPot();
  EXPECT_NE(g_model.potsWarnEnabled, 0u);
}

// ---- Throttle graph

TEST_F(UiLive, ThrottleGraph)
{
  ASSERT_EQ(s_traceWr, 0);
  uiAnalogs[2] = 4095;
  ui.run(1000);
  uiAnalogs[2] = 2048;
  for (int i = 1; i <= 3; i++) {
    ASSERT_TRUE(ui.runUntil(11500, [i] { return s_traceWr == i; })) << i;
    if (i > 1) EXPECT_NEAR(s_traceBuf[i - 1], 16, 1);
  }
}

TEST(UiThrottleGraph, IntervalsOfTheRt)
{
  FakeRt rt;
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  auto send = [&](uint32_t session, uint32_t sum) {
    StTimers s = {};
    s.sessionTimer = session;
    s.timeCum16ThrP = sum;
    rt.send(MSG_ST_TIMERS, s);
    ui.run(100);
  };
  send(1000, 5000);  // the first one of a model starts an interval
  EXPECT_EQ(s_traceWr, 0);
  send(1009, 5144);
  EXPECT_EQ(s_traceWr, 0);
  send(1010, 5160);
  ASSERT_EQ(s_traceWr, 1);
  EXPECT_EQ(s_traceBuf[0], 32);
  send(1050, 5320);  // after a gap of the link
  ASSERT_EQ(s_traceWr, 2);
  EXPECT_EQ(s_traceBuf[1], 8);
  send(1061, 100);  // the statistics were reset
  EXPECT_EQ(s_traceWr, 2);
  send(1071, 110);
  ASSERT_EQ(s_traceWr, 3);
  EXPECT_EQ(s_traceBuf[2], 2);
  send(5, 110);  // the RT has started again
  send(14, 120);
  EXPECT_EQ(s_traceWr, 3);
  send(15, 190);
  ASSERT_EQ(s_traceWr, 4);
  EXPECT_EQ(s_traceBuf[3], 16);

  ui.call([] { loadModel("model1.yml", false); });
  ASSERT_EQ(s_traceWr, 0);
  ui.run(100);
  ASSERT_FALSE(rtifUiKnowsPots());
  rt.send(MSG_ST_INPUTS, Inputs().payload());
  ui.run(100);
  ASSERT_TRUE(rtifUiKnowsPots());
  send(500, 1000);
  EXPECT_EQ(s_traceWr, 0);
}

// ---- The whole mirror

TEST(UiAge, StateIsAtMost50MsOld)
{
  FakeRt rt;
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  Inputs inputs;
  int32_t oldest = 0;
  auto run = [&] {
    int16_t fast = 0;
    int16_t input = 0;
    for (int16_t ms = 1; ms < 3000; ms++) {
      rt.fast.channels[0] = ms;
      inputs.values[0].raw = ms;
      if (ms % 20 == 10) rt.send(MSG_ST_INPUTS, inputs.payload());
      ui.step();
      // The values change only in a poll. The first ones are from before.
      if (channelOutputs[0] != fast && ms > 100)
        oldest = std::max(oldest, ms - channelOutputs[0]);
      if (getAnalogValue(0) != input && ms > 100)
        oldest = std::max(oldest, ms - getAnalogValue(0));
      fast = channelOutputs[0];
      input = getAnalogValue(0);
      ASSERT_LT(ms - fast, 100) << ms;  // it does change
    }
  };
  run();
  rt.send(MSG_EV_POPUP, EvPopup{RTIF_POPUP_BIND_OK});
  ui.run(200);
  ASSERT_TRUE(uiShows(STR_BIND_OK));
  run();
  EXPECT_LE(oldest, 50);
  RecordProperty("oldest_ms", oldest);
}

TEST_F(UiLive, MirrorIsEqualToTheRt)
{
  setRssi(70);
  for (int i = 0; i < 100; i++) {
    for (int j = 0; j < 9; j++) uiAnalogs[j] = 1000 + 25 * i + 100 * j;
    simuSetSwitch(4, i / 30 - 1);
    if (i % 5 == 0) {
      setRssi(50 + i / 5);
      setSensor(0, i);
      setSensor(1, 50 - i);
    }
    ui.run(100);
  }
  ui.call([this] {
    rtifUiPoll();
    const auto fast = tap.get<StFast>(MSG_ST_FAST);
    EXPECT_EQ(memcmp(channelOutputs, fast.channels, sizeof(fast.channels)), 0);
    EXPECT_EQ(mixerCurrentFlightMode, fast.flightMode);
    EXPECT_EQ(TELEMETRY_STREAMING(), !!(fast.flags & FAST_TELEM_STREAMING));
    EXPECT_TRUE(TELEMETRY_STREAMING());
    EXPECT_EQ(TELEMETRY_RSSI(), fast.rssi);
    for (int i = 0; i < MAX_LOGICAL_SWITCHES; i++)
      EXPECT_EQ(getSwitch(SWSRC_FIRST_LOGICAL_SWITCH + i),
                (bool)(fast.lsStates >> i & 1));
    EXPECT_EQ(modelFunctionsContext.activeFunctions, +fast.functions[0]);
    EXPECT_EQ(globalFunctionsContext.activeFunctions, +fast.functions[1]);
    EXPECT_EQ(modelFunctionsContext.activeSwitches, +fast.functionSwitches[0]);
    EXPECT_EQ(globalFunctionsContext.activeSwitches, +fast.functionSwitches[1]);

    const Bytes& inputs = tap.last[MSG_ST_INPUTS];
    ASSERT_EQ(inputs.size(), 1 + 4 * inputs[0] + sizeof(StInputsTail));
    for (int i = 0; i < inputs[0]; i++) {
      InputValue v;
      memcpy(&v, &inputs[1 + 4 * i], sizeof(v));
      EXPECT_EQ(getAnalogValue(i), +v.raw) << i;
      EXPECT_EQ(calibratedAnalogs[i], +v.calibrated) << i;
    }
    StInputsTail tail;
    memcpy(&tail, &inputs[1 + 4 * inputs[0]], sizeof(tail));
    for (int i = 0; i < switchGetMaxSwitches(); i++)
      EXPECT_EQ(switchGetPosition(i), (int)(tail.switches >> (2 * i) & 3));

    const auto timers = tap.get<StTimers>(MSG_ST_TIMERS);
    for (int i = 0; i < MAX_TIMERS; i++) {
      EXPECT_EQ(timersStates[i].val, +timers.timers[i].value);
      EXPECT_EQ(timersStates[i].state, timers.timers[i].state);
    }
    EXPECT_GE(sessionTimer, 9);
    EXPECT_EQ(sessionTimer, +timers.sessionTimer);
    EXPECT_EQ(s_timeCumThr, +timers.timeCumThr);
    EXPECT_EQ(s_timeCum16ThrP, +timers.timeCum16ThrP);

    EXPECT_EQ(tap.items.size(), 3u);
    for (const auto& [index, bytes] : tap.items) {
      TelemItem item;
      memcpy(&item, bytes.data(), sizeof(item));
      EXPECT_EQ(telemetryItems[index].value, +item.value) << (int)index;
      EXPECT_EQ(telemetryItems[index].valueMin, +item.min) << (int)index;
      EXPECT_EQ(telemetryItems[index].valueMax, +item.max) << (int)index;
      EXPECT_EQ(telemetryItems[index].timeout, item.timeout) << (int)index;
    }

    const auto slow = tap.get<StSlow>(MSG_ST_SLOW);
    EXPECT_EQ(g_vbat100mV, slow.vbat);
    EXPECT_EQ(trainerStatus, slow.trainerState);

    const Bytes& sub = tap.last[MSG_ST_SUB];
    ASSERT_EQ(sub.size(),
              1 + sizeof(anas) + sizeof(ex_chans) + sizeof(trainerInput));
    EXPECT_EQ(memcmp(anas, &sub[1], sizeof(anas)), 0);
    EXPECT_EQ(memcmp(ex_chans, &sub[1 + sizeof(anas)], sizeof(ex_chans)), 0);
  });
  EXPECT_GT(tap.count[MSG_ST_FAST], 500);
}
