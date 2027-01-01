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

// Each state message with chosen values, and the variables of the UI

#include <gtest/gtest.h>

#include "edgetx.h"
#include "gui/colorlcd/mainview/layout.h"
#include "gui/colorlcd/mainview/widget.h"
#include "hal/adc_driver.h"
#include "hal/switch_driver.h"
#include "lua/lua_api.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "switches.h"
#include "targets/simu/simulib.h"
#include "tasks/mixer_task.h"
#include "telemetry/crossfire.h"
#include "telemetry/telemetry.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"
#include "trainer.h"

using namespace rtif;

extern uint8_t trainerStatus;
extern uint8_t potsPos[];

struct UiMirror : public testing::Test {
  FakeRt rt;
  UiProgram ui;

  void SetUp() override
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_EQ(uiLink.peer(), UiLink::PEER_UP);
    ASSERT_TRUE(mixerTaskRunning());
  }

  void restartRt()
  {
    rt.restart();
    auto up = [] { return uiLink.peer() == UiLink::PEER_UP; };
    ASSERT_TRUE(ui.runUntil(1000, [&] { return !up(); }));
    ASSERT_TRUE(ui.runUntil(1000, [&] { return up() && rt.end.link.up(); }));
  }

  // Sends one message and waits until the main loop has taken it
  template <class T>
  void send(uint8_t type, const T& payload)
  {
    rt.send(type, payload);
    ui.run(100);
  }

  uint8_t subscription()
  {
    const Bytes cmd = rt.command(CMD_SUBSCRIBE);
    return cmd.empty() ? 0 : cmd[2];
  }
};

TEST_F(UiMirror, FastState)
{
  EXPECT_FALSE(TELEMETRY_STREAMING());
  StFast& s = rt.fast;
  s.flags |= FAST_TELEM_STREAMING;
  s.flightMode = 3;
  s.rssi = 71;
  s.lsStates = 1ull << 0 | 1ull << 63;
  s.functions[0] = 1u << FUNCTION_VARIO;
  s.functions[1] = 1u << FUNCTION_BACKGND_MUSIC;
  s.functionSwitches[0] = 1ull << 0;
  s.functionSwitches[1] = 1ull << 63;
  // A function of the UI keeps its state
  g_model.customFn[9].swtch = SWSRC_ON;
  g_model.customFn[9].func = FUNC_VOLUME;
  g_model.customFn[9].active = 1;
  for (int i = 0; i < MAX_OUTPUT_CHANNELS; i++) s.channels[i] = 1000 - 65 * i;
  ui.run(100);

  EXPECT_TRUE(TELEMETRY_STREAMING());
  EXPECT_EQ(TELEMETRY_RSSI(), 71);
  EXPECT_EQ(mixerCurrentFlightMode, 3);
  for (int i = 0; i < MAX_OUTPUT_CHANNELS; i++)
    EXPECT_EQ(channelOutputs[i], 1000 - 65 * i);
  for (int i = 0; i < MAX_LOGICAL_SWITCHES; i++)
    EXPECT_EQ(getSwitch(SWSRC_FIRST_LOGICAL_SWITCH + i), i == 0 || i == 63);
  for (int i = 0; i < 32; i++)
    EXPECT_EQ(isFunctionActive(i), i == FUNCTION_VARIO ||
                                       i == FUNCTION_BACKGND_MUSIC ||
                                       i == FUNCTION_VOLUME)
        << i;
  for (int i = 0; i < MAX_SPECIAL_FUNCTIONS; i++) {
    EXPECT_EQ(modelFunctionsContext.isFunctionSwitchActive(i),
              i == 0 || i == 9);
    EXPECT_EQ(globalFunctionsContext.isFunctionSwitchActive(i), i == 63);
  }

  s.rssi = 20;  // not an average with the previous value
  s.lsStates = 0;
  s.flags = FAST_PULSES;
  ASSERT_TRUE(ui.runUntil(100, [] { return TELEMETRY_RSSI() != 71; }));
  EXPECT_EQ(TELEMETRY_RSSI(), 20);
  EXPECT_FALSE(getSwitch(SWSRC_FIRST_LOGICAL_SWITCH));
  EXPECT_FALSE(TELEMETRY_STREAMING());
}

TEST_F(UiMirror, Inputs)
{
  Inputs inputs;
  const int n = inputs.values.size();
  const int multipos = adcGetInputOffset(ADC_INPUT_FLEX) + 1;
  for (int i = 0; i < n; i++)
    inputs.values[i] = {(uint16_t)(100 * i), (int16_t)(1024 - 150 * i)};
  inputs.values[0].calibrated = 1200;  // of a trainer
  const int flexSwitch = switchGetMaxSwitches() + 1;
  inputs.tail.switches = 2 | 1 << 2 | 1ull << (2 * flexSwitch);
  send(MSG_ST_INPUTS, inputs.payload());

  for (int i = 0; i < n; i++) {
    EXPECT_EQ(getAnalogValue(i), 100 * i);
    EXPECT_EQ(calibratedAnalogs[i], i ? 1024 - 150 * i : 1200);
    if (i != multipos) EXPECT_EQ(anaIn(i), i ? 2048 - 150 * i : 2048);
  }
  EXPECT_EQ(switchGetPosition(0), SWITCH_HW_DOWN);
  EXPECT_EQ(switchGetPosition(1), SWITCH_HW_MID);
  EXPECT_EQ(switchGetPosition(2), SWITCH_HW_UP);
  EXPECT_EQ(switchGetPosition(flexSwitch), SWITCH_HW_MID);
  EXPECT_TRUE(getSwitch(SWSRC_FIRST_SWITCH + 2));
  EXPECT_TRUE(getSwitch(SWSRC_FIRST_SWITCH + 4));
}

TEST_F(UiMirror, PositionsOfAMultiPositionPot)
{
  const int input = adcGetInputOffset(ADC_INPUT_FLEX) + 1;
  auto* calib = (StepsCalibData*)&g_eeGeneral.calib[input];
  for (int count : {5, 2}) {
    calib->count = count;
    for (int step = 0; step <= count; step++) {
      // The dead zone moves a value by at most half of the largest one
      for (int error : {-32, 0, 32}) {
        Inputs inputs;
        inputs.values[input].calibrated =
            limit(-1024, step * 2048 / count - 1024 + error, 1024);
        send(MSG_ST_INPUTS, inputs.payload());
        EXPECT_EQ(potsPos[1] >> 4, step) << count << " " << error;
        EXPECT_LE(anaIn(input), 2048);
      }
    }
  }
}

TEST_F(UiMirror, FirstInputsMoveNoSwitch)
{
  Inputs inputs;
  inputs.values[adcGetInputOffset(ADC_INPUT_FLEX) + 1].calibrated = 1024;
  send(MSG_ST_INPUTS, inputs.payload());
  // The position counts at once, without the delay of a moved pot
  EXPECT_EQ(potsPos[1], 0x55);

  restartRt();
  inputs.values[adcGetInputOffset(ADC_INPUT_FLEX) + 1].calibrated = -1024;
  send(MSG_ST_INPUTS, inputs.payload());
  EXPECT_EQ(potsPos[1], 0);
}

TEST_F(UiMirror, Timers)
{
  StTimers s = {};
  for (int i = 0; i < 3; i++) s.timers[i] = {i - 100, (uint8_t)(i + 1)};
  s.sessionTimer = 1234;
  s.timeCumThr = 567;
  s.timeCum16ThrP = 8901;
  send(MSG_ST_TIMERS, s);
  for (int i = 0; i < 3; i++) {
    EXPECT_EQ(timersStates[i].val, i - 100);
    EXPECT_EQ(timersStates[i].state, i + 1);
  }
  EXPECT_EQ(sessionTimer, 1234);
  EXPECT_EQ(s_timeCumThr, 567);
  EXPECT_EQ(s_timeCum16ThrP, 8901);
}

TEST_F(UiMirror, SlowState)
{
  StSlow s = {};
  s.vbat = 74;
  s.allowNewSensors = 1;
  s.trainerState = 2;
  s.modules[0] = {
      PROTOCOL_CHANNELS_CROSSFIRE, MODULE_MODE_NORMAL, 1, 3, 4, 5, "first"};
  s.modules[1] = {PROTOCOL_CHANNELS_MULTIMODULE,
                  MODULE_MODE_BIND,
                  0,
                  6,
                  7,
                  8,
                  "second name 456"};
  send(MSG_ST_SLOW, s);
  EXPECT_EQ(g_vbat100mV, 74);
  EXPECT_EQ(getBatteryVoltage(), 740);
  EXPECT_TRUE(allowNewSensors);
  EXPECT_EQ(trainerStatus, 2);
  for (int i = 0; i < 2; i++) {
    EXPECT_EQ(moduleState[i].protocol, +s.modules[i].protocol);
    EXPECT_EQ(moduleState[i].mode, +s.modules[i].mode);
    EXPECT_EQ(crossfireModuleStatus[i].isELRS, +s.modules[i].isELRS);
    EXPECT_EQ(crossfireModuleStatus[i].major, 3 + 3 * i);
    EXPECT_EQ(crossfireModuleStatus[i].minor, 4 + 3 * i);
    EXPECT_EQ(crossfireModuleStatus[i].revision, 5 + 3 * i);
    EXPECT_STREQ(crossfireModuleStatus[i].name, s.modules[i].name);
  }
}

template <size_t N>
static Bytes numbers(int16_t first)
{
  std::array<int16_t, N> values;
  for (auto& value : values) value = first++;
  return bytesOf(values);
}

TEST_F(UiMirror, SubscribedValues)
{
  EXPECT_EQ(subscription(), SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER);
  const Bytes all = {SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER};
  send(MSG_ST_SUB,
       all + numbers<32>(100) + numbers<32>(200) + numbers<16>(300));
  for (int i = 0; i < 32; i++) {
    EXPECT_EQ(anas[i], 100 + i);
    EXPECT_EQ(ex_chans[i], 200 + i);
  }
  for (int i = 0; i < 16; i++) EXPECT_EQ(trainerInput[i], 300 + i);

  send(MSG_ST_SUB, Bytes{SUB_EX_CHANS} + numbers<32>(-50));
  EXPECT_EQ(anas[0], 100);
  EXPECT_EQ(ex_chans[31], -19);
  EXPECT_EQ(trainerInput[0], 300);
}

TEST_F(UiMirror, TelemetryItemsOfEveryKind)
{
  auto item = [](uint8_t idx, uint8_t kind) {
    return bytesOf(TelemItem{idx, kind, (int8_t)(20 + idx), 1000 + idx,
                             -1000 - idx, 2000 + idx});
  };
  telemetryItems[3].cells.count = 7;
  memset(telemetryItems[98].text, 'x', sizeof(telemetryItems[98].text));
  const Bytes cells = {2, 0x34, 0x92, 0x78, 0x16};
  const Bytes gps = bytesOf<int32_t>(48123456) + bytesOf<int32_t>(-11654321);
  const Bytes date = {0xEA, 0x07, 12, 26, 23, 58, 59};
  const Bytes text = {5, 'h', 'e', 'l', 'l', 'o'};
  send(MSG_ST_TELEM, item(0, TELEM_NONE) + item(3, TELEM_CELLS) + cells +
                         item(4, TELEM_GPS) + gps + item(5, TELEM_DATETIME) +
                         date + item(98, TELEM_TEXT) + text);

  for (int idx : {0, 3, 4, 5, 98}) {
    EXPECT_EQ(telemetryItems[idx].timeout, 20 + idx);
    EXPECT_EQ(telemetryItems[idx].value, 1000 + idx);
    EXPECT_EQ(telemetryItems[idx].valueMin, -1000 - idx);
    EXPECT_EQ(telemetryItems[idx].valueMax, 2000 + idx);
  }
  EXPECT_FALSE(telemetryItems[1].isAvailable());
  const auto& c = telemetryItems[3].cells;
  EXPECT_EQ(c.count, 2);
  EXPECT_EQ(c.values[0].value, 0x1234);
  EXPECT_EQ(c.values[0].state, 1);
  EXPECT_EQ(c.values[1].value, 0x1678);
  EXPECT_EQ(c.values[1].state, 0);
  EXPECT_EQ(telemetryItems[4].gps.latitude, 48123456);
  EXPECT_EQ(telemetryItems[4].gps.longitude, -11654321);
  const auto& d = telemetryItems[5].datetime;
  EXPECT_EQ(d.year, 2026);
  EXPECT_EQ(d.month, 12);
  EXPECT_EQ(d.day, 26);
  EXPECT_EQ(d.hour, 23);
  EXPECT_EQ(d.min, 58);
  EXPECT_EQ(d.sec, 59);
  EXPECT_EQ(std::string(telemetryItems[98].text,
                        strnlen(telemetryItems[98].text, 16)),
            "hello");
}

TEST_F(UiMirror, WithoutAModelOnlyTheStateOfTheRadio)
{
  rt.fast.flags |= FAST_TELEM_STREAMING;
  rt.fast.rssi = 60;
  rt.fast.channels[0] = 500;
  rt.send(MSG_ST_TELEM, TelemItem{0, TELEM_NONE, 20, 5, 0, 9});
  ui.run(100);
  ASSERT_TRUE(TELEMETRY_STREAMING());
  ASSERT_FALSE(telemetryItems[0].isOld());

  rt.fast.flags |= FAST_NO_MODEL;
  rt.fast.channels[0] = 0;
  ui.run(100);
  EXPECT_FALSE(TELEMETRY_STREAMING());
  EXPECT_EQ(TELEMETRY_RSSI(), 0);
  EXPECT_EQ(luaValue("getRSSI()"), 0);
  EXPECT_TRUE(telemetryItems[0].isOld());
  EXPECT_EQ(telemetryItems[0].value, 5);
  EXPECT_EQ(channelOutputs[0], 500);

  StSlow slow = {};
  slow.vbat = 81;
  slow.trainerState = 1;
  slow.allowNewSensors = 1;
  rt.send(MSG_ST_SLOW, slow);
  StTimers timers = {};
  timers.timers[0].value = 77;
  rt.send(MSG_ST_TIMERS, timers);
  Inputs inputs;
  inputs.tail.switches = 2;
  send(MSG_ST_INPUTS, inputs.payload());
  EXPECT_EQ(g_vbat100mV, 81);
  EXPECT_EQ(trainerStatus, 1);
  EXPECT_EQ(switchGetPosition(0), SWITCH_HW_DOWN);
  EXPECT_FALSE(allowNewSensors);
  EXPECT_NE(timersStates[0].val, 77);
}

static std::string widgetText()
{
  std::string text;
  lv_obj_t* obj = customScreens[0]->getWidget(0)->getLvObj();
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); i++) {
    lv_obj_t* child = lv_obj_get_child(obj, i);
    if (lv_obj_check_type(child, &lv_label_class) ||
        lv_obj_get_class(child)->base_class == &lv_label_class)
      text = lv_label_get_text(child);
  }
  return text;
}

TEST_F(UiMirror, WidgetsAndScriptsShowTheChannels)
{
  std::array<int16_t, 32> channels = {512};
  send(MSG_ST_SUB, Bytes{SUB_EX_CHANS} + bytesOf(channels));
  EXPECT_EQ(widgetText(), "50");
  EXPECT_EQ(luaValue("getValue('ch1')"), 512);

  // The new RT gets the subscription again
  rt.end.msgs.clear();
  restartRt();
  ASSERT_TRUE(ui.runUntil(1000, [this] { return subscription() != 0; }));
  ui.run(60);
  channels[0] = -256;
  send(MSG_ST_SUB, Bytes{SUB_EX_CHANS} + bytesOf(channels));
  EXPECT_EQ(widgetText(), "-25");
  EXPECT_EQ(luaValue("getValue('ch1')"), -256);
}

TEST_F(UiMirror, FirstPopOfAScriptSubscribesToTheTunnel)
{
  EXPECT_FALSE(subscription() & SUB_TUN_TELEM_RX);
  luaValue("crossfireTelemetryPop()");
  ui.run(100);
  EXPECT_EQ(subscription(),
            SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER | SUB_TUN_TELEM_RX);
}

TEST_F(UiMirror, FramesOfTheModuleReachTheScript)
{
  luaValue("crossfireTelemetryPop()");
  ui.run(100);
  // Module, length with type and CRC, type, data
  send(MSG_TUN_TELEM_RX, Bytes{INTERNAL_MODULE, 5, 0x29, 0xEA, 0xEE, 7});
  EXPECT_EQ(luaValue("(function() local c, d = crossfireTelemetryPop() "
                     "return c * 1000 + #d * 100 + d[3] end)()"),
            0x29 * 1000 + 307);
  EXPECT_EQ(luaValue("crossfireTelemetryPop() == nil and 1 or 0"), 1);
}

static UiHeartbeat lastHeartbeat(const FakeRt& rt)
{
  UiHeartbeat result = {};
  for (auto& msg : rt.end.msgs)
    if (msg.first == MSG_UI_HEARTBEAT)
      memcpy(&result, msg.second.data(), sizeof(result));
  return result;
}

TEST(UiHeartbeats, ReportTheStart)
{
  FakeRt rt;
  UiProgram ui;
  ui.start();
  ui.run(1000);
  UiHeartbeat first = lastHeartbeat(rt);
  EXPECT_EQ(first.uiState, UI_STARTING);
  EXPECT_GT(+first.uiLoopCounter, 10u);
  ASSERT_TRUE(ui.runUntil(20000, mixerTaskStarted));
  ui.run(200);
  UiHeartbeat second = lastHeartbeat(rt);
  EXPECT_EQ(second.uiState, UI_RUNNING);
  EXPECT_GT(+second.uiLoopCounter, +first.uiLoopCounter);
  ASSERT_TRUE(ui.runUntil(1000, simuIsBootComplete));
  ui.run(200);
  EXPECT_EQ(lastHeartbeat(rt).luaState, 1);

  // A menu that stops and starts the mixer does not start the UI again
  mixerTaskStop();
  luaState = INTERPRETER_LOADING;
  rtifUiPoll();
  ui.run(1);
  rt.end.msgs.clear();
  ui.runUntil(60, [&] { return !rt.end.msgs.empty(); });
  EXPECT_EQ(lastHeartbeat(rt).uiState, UI_RUNNING);
  EXPECT_EQ(lastHeartbeat(rt).luaState, 2);
}
