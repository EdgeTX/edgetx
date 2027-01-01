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
// What the menus ask the RT for, and what the user sees when it fails

#include <gtest/gtest.h>

#include <fstream>

#include "edgetx.h"
#include "gui/colorlcd/module/module_setup.h"
#include "gui/colorlcd/radio/radio_calibration.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "storage/sdcard_common.h"
#include "storage/storage.h"
#include "switches.h"
#include "targets/simu/simulib.h"
#include "telemetry/multi.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

// Of the address sanitizer, not in the headers of each compiler
extern "C" int __sanitizer_install_malloc_and_free_hooks(
    void (*malloc_hook)(const volatile void*, size_t),
    void (*free_hook)(const volatile void*));

static void openModulePage(UiProgram& ui, uint8_t module)
{
  // ModuleSubTypeChoice reads its moduleIdx before it is set, so with new
  // memory that is not 0 the page would read behind the modules
  static bool pageIsOpen;
  __sanitizer_install_malloc_and_free_hooks(
      [](const volatile void* data, size_t size) {
        if (!pageIsOpen) memset((void*)data, 0, size);
      },
      [](const volatile void*) {});
  ui.call([=] { new ModulePage(module); });
  pageIsOpen = true;
  ui.run(200);
}

struct UiRequests : public testing::Test {
  FakeRt rt;
  UiProgram ui;

  void SetUp() override
  {
    ASSERT_TRUE(ui.startToMainView());
    ui.run(300);
    ASSERT_EQ(uiBanner(), "");
    rt.end.msgs.clear();
  }

  // The commands since the last call, without their tokens
  std::vector<Bytes> commands()
  {
    std::vector<Bytes> result;
    for (auto& msg : rt.end.msgs) {
      if (msg.first != MSG_CMD || msg.second[0] == CMD_SUBSCRIBE) continue;
      Bytes cmd = msg.second;
      cmd.erase(cmd.begin() + 1);
      result.push_back(cmd);
    }
    rt.end.msgs.clear();
    return result;
  }

  void reportMode(uint8_t mode, bool discovery = false)
  {
    StSlow slow = {};
    slow.modules[0].mode = mode;
    slow.allowNewSensors = discovery;
    rt.send(MSG_ST_SLOW, slow);
    ui.run(100);
  }

  void reconnect()
  {
    rt.restart();
    auto up = [] { return uiLink.peer() == UiLink::PEER_UP; };
    ASSERT_TRUE(ui.runUntil(1000, [&] { return !up(); }));
    ASSERT_TRUE(ui.runUntil(
        1000, [&] { return up() && rt.end.link.up() && !uiLink.lost(); }));
    ui.run(50);
  }
};

TEST_F(UiRequests, EachFunctionSendsItsCommand)
{
  timerReset(1);
  timerSet(2, -77);
  telemetryReset();
  copyTrimsToOffset(1);
  ui.run(100);
  EXPECT_EQ(
      commands(),
      (std::vector<Bytes>{{CMD_TIMER, TIMER_OP_RESET, 1, 0, 0, 0, 0},
                          {CMD_TIMER, TIMER_OP_SET, 2, 0xB3, 0xFF, 0xFF, 0xFF},
                          {CMD_TELEM, TELEM_OP_RESET_ALL, 0},
                          {CMD_TRIM_OP, TRIM_OP_TRIMS_TO_OFFSET, 1}}));
  moveTrimsToOffsets();
  copySticksToOffset(2);
  copyMinMaxToOutputs(3);
  setCustomFailsafe(1);
  restartModule(0);
  ui.run(200);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_TRIM_OP, TRIM_OP_MOVE_TRIMS, 0},
                                {CMD_TRIM_OP, TRIM_OP_STICKS_TO_OFFSET, 2},
                                {CMD_TRIM_OP, TRIM_OP_MIN_MAX_TO_OUTPUTS, 3},
                                {CMD_FAILSAFE_CAPTURE, 1},
                                {CMD_RESTART_MODULE, 0}}));
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiRequests, StatisticsReset)
{
  sessionTimer = 100;
  g_eeGeneral.globalTimer = 1000;
  rtifUiResetGlobalTimer(GLOBAL_TIMER_SESSION);
  EXPECT_EQ(g_eeGeneral.globalTimer, 1000u);
  rtifUiResetGlobalTimer(GLOBAL_TIMER_ALL);
  EXPECT_EQ(g_eeGeneral.globalTimer, 0u);
  EXPECT_EQ(sessionTimer, 100);  // the RT resets it
  ui.run(100);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_RESET_GLOBAL_TIMER, GLOBAL_TIMER_SESSION},
                                {CMD_RESET_GLOBAL_TIMER, GLOBAL_TIMER_ALL}}));
}

TEST_F(UiRequests, ALoadSendsNothing)
{
  g_model.timers[1].start = 0;
  ui.call([] { loadModel("model1.yml", false); });
  EXPECT_EQ(timersStates[1].val, 300);
  ui.run(1000);
  EXPECT_EQ(commands(), std::vector<Bytes>{});
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiRequests, FlightResetShowsTheChecklistOnce)
{
  std::ofstream(ui.dir() + "/MODELS/FIRST.txt") << "Check this";
  g_model.displayChecklist = 1;
  rt.inputs = Inputs(false, false);
  ui.run(100);
  lv_async_call([](void*) { flightReset(); }, nullptr);
  ui.run(1000);
  EXPECT_TRUE(uiShows("Check this"));
  EXPECT_EQ(commands(), (std::vector<Bytes>{{CMD_FLIGHT_RESET}}));
}

// ---- Notices

TEST_F(UiRequests, NoticeIfTheRtRefuses)
{
  rt.result = [](const Bytes&) { return STATUS_PRECONDITION; };
  timerReset(0);
  ui.run(100);
  EXPECT_EQ(uiBanner(), "Radio part refused the request");
  ui.run(2700);
  EXPECT_EQ(uiBanner(), "Radio part refused the request");
  ui.run(300);
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiRequests, NoticeWithoutAnAnswer)
{
  rt.result = [](const Bytes&) { return -1; };
  timerReset(0);
  ui.run(1900);
  EXPECT_EQ(uiBanner(), "");
  ui.run(200);
  EXPECT_EQ(uiBanner(), "No answer from the radio part");
}

TEST_F(UiRequests, NoticeWithoutALink)
{
  rt.stop(ui);
  ASSERT_EQ(uiBanner(), "Link to the radio part lost");
  timerReset(0);
  ui.run(100);
  EXPECT_EQ(uiBanner(), "No answer from the radio part");
  ui.run(3000);
  EXPECT_EQ(uiBanner(), "Link to the radio part lost");
  rt.alive = true;
  ui.run(1500);
  EXPECT_EQ(commands(), std::vector<Bytes>{});  // not sent later
}

TEST_F(UiRequests, NotForAModelThatTheRtDoesNotHave)
{
  rt.fast.flags = FAST_NO_MODEL;
  ui.run(100);
  telemetryReset();
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_RANGECHECK);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  ui.run(100);
  EXPECT_EQ(uiBanner(), "Radio part refused the request");
  // An earlier mode could be active
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL}}));
  rtifUiResetGlobalTimer(GLOBAL_TIMER_ALL);
  ui.run(100);
  EXPECT_EQ(commands().size(), 1u);
}

TEST_F(UiRequests, ManyRefusedRequestsLoseNoResult)
{
  rt.stop(ui);
  for (int i = 0; i < 1000; i++) {
    rtifUiTelemValue({CMD_TELEM_VALUE, 0, 0, 256, 0, 1, i, 0, 0});
    ui.run(1);
  }
  EXPECT_EQ(uiBanner(), "Link to the radio part lost");
  rt.alive = true;
  ui.run(1500);
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_RANGECHECK);
  ui.run(100);
  EXPECT_EQ(
      commands(),
      (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_RANGECHECK}}));
  reportMode(MODULE_MODE_NORMAL);  // the RT has ended it
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
}

TEST_F(UiRequests, AMenuBesideAScriptThatFillsTheQueue)
{
  rt.result = [](const Bytes&) { return -1; };
  while (rtifUiLuaMayRequest(CMD_STICKY_LS)) rtifUiStickySwitch(1, true);
  timerReset(0);
  ui.run(100);
  EXPECT_EQ(uiBanner(), "");
  rt.result = [](const Bytes&) { return STATUS_OK; };
  ui.run(6000);
  EXPECT_EQ(commands().back()[0], CMD_TIMER);
}

// ---- Commands while the settings are on their way

struct UiWaiting : public UiRequests {
  int pushResult = -1;

  void SetUp() override
  {
    UiRequests::SetUp();
    rt.pushResult = [this](const FakeRt::Push&) { return pushResult; };
  }

  // The RT does not have the model of the UI
  void selectSecond()
  {
    ui.selectModel("model2.yml", false);
    ui.run(300);
    ASSERT_FALSE(rtifUiMirrorOpen());
    commands();
  }

  void confirm(int result)
  {
    rt.acknowledge(rt.pushes.back(), result);
    ui.run(300);
  }
};

TEST_F(UiWaiting, RestartAndBindFollowTheirSettings)
{
  g_model.moduleData[0].channelsStart ^= 1;
  g_eeGeneral.vBatWarn++;
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  restartModule(0);
  restartModule(1);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_BIND);
  ui.run(300);
  EXPECT_EQ(rt.pushes.back().begin.target, TARGET_RADIO);
  reportMode(MODULE_MODE_NORMAL);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_BIND);
  confirm(SYNC_OK);
  EXPECT_EQ(rt.pushes.back().begin.target, TARGET_MODEL);
  EXPECT_EQ(commands(), std::vector<Bytes>{});
  confirm(SYNC_OK);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_RESTART_MODULE, 0},
                                {CMD_RESTART_MODULE, 1},
                                {CMD_SET_MODULE_MODE, 0, MODULE_MODE_BIND}}));
  EXPECT_EQ(uiBanner(), "");
}

// A push that has begun before the command has older settings
TEST_F(UiWaiting, OnlyALaterPushCounts)
{
  g_model.moduleData[0].channelsStart ^= 1;
  ui.run(400);
  g_model.moduleData[0].channelsStart ^= 2;
  restartModule(0);
  confirm(SYNC_OK);
  EXPECT_EQ(commands(), std::vector<Bytes>{});
  confirm(SYNC_OK);
  EXPECT_EQ(commands(), (std::vector<Bytes>{{CMD_RESTART_MODULE, 0}}));
}

TEST_F(UiWaiting, BindBesideAScriptThatChangesTheModelAllTheTime)
{
  pushResult = SYNC_OK;
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  for (int i = 0; i < 100; i++) {
    limitAddress(5)->offset = i + 1;
    ui.run(10);
  }
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_BIND}}));
}

TEST_F(UiWaiting, NoBindWithRefusedSettings)
{
  for (int result : {(int)SYNC_INVALID, (int)SYNC_CRC, -1}) {
    SCOPED_TRACE(result);
    g_model.moduleData[0].channelsStart++;
    RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
    restartModule(0);
    ui.run(300);
    if (result >= 0)
      confirm(result);
    else
      ui.run(1900);
    EXPECT_EQ(uiBanner(), "Radio part refused the request");
    EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
    EXPECT_EQ(
        commands(),
        (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL}}));
    if (result < 0) return;
    // Now they are refused already
    ui.run(3500);
    EXPECT_EQ(uiBanner().find("Radio part refused"), std::string::npos);
    RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
    ui.run(100);
    EXPECT_EQ(uiBanner(), "Radio part refused the request");
    EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
    commands();
  }
}

TEST_F(UiWaiting, ALaterModeEndsTheBind)
{
  g_model.moduleData[0].channelsStart ^= 1;
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  ui.run(300);
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_NORMAL);
  confirm(SYNC_OK);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL}}));
  // Also one that is refused
  selectSecond();
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_RANGECHECK);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  confirm(SYNC_OK);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL}}));
}

TEST_F(UiWaiting, ALoadDropsWithoutANotice)
{
  g_model.moduleData[0].channelsStart ^= 1;
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  restartModule(0);
  ui.run(300);
  selectSecond();
  timerSet(0, 1);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  pushResult = SYNC_OK;
  ui.selectModel("model1.yml", false);
  ui.run(1000);
  ASSERT_TRUE(rtifUiMirrorOpen());
  EXPECT_EQ(commands(), std::vector<Bytes>{});
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiWaiting, TimersAndSwitchesForTheNewModel)
{
  ui.selectModel("model2.yml", false);
  timerSet(0, 5);  // before the next iteration
  ui.run(300);
  timerSet(1, 6);
  timerSet(1, 7);
  timerReset(2);
  EXPECT_TRUE(rtifUiLuaMayRequest(CMD_STICKY_LS));
  rtifUiStickySwitch(63, true);
  rtifUiStickySwitch(4, true);
  rtifUiStickySwitch(4, false);
  ui.run(300);
  EXPECT_EQ(commands(), std::vector<Bytes>{});
  confirm(SYNC_OK);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_TIMER, TIMER_OP_SET, 0, 5, 0, 0, 0},
                                {CMD_TIMER, TIMER_OP_SET, 1, 7, 0, 0, 0},
                                {CMD_TIMER, TIMER_OP_RESET, 2, 0, 0, 0, 0},
                                {CMD_STICKY_LS, 4, 0},
                                {CMD_STICKY_LS, 63, 1}}));
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiWaiting, NothingForAModelThatTheRtDoesNotTake)
{
  selectSecond();
  timerSet(0, 5);
  rtifUiStickySwitch(4, true);
  confirm(SYNC_CRC);
  EXPECT_EQ(uiBanner(), "Radio part refused the request");
  EXPECT_EQ(commands(), std::vector<Bytes>{});
  // A script that asks in each run must not hide the reason
  for (int i = 0; i < 100; i++) {
    EXPECT_FALSE(rtifUiLuaMayRequest(CMD_TIMER));
    ui.run(50);
  }
  EXPECT_EQ(uiBanner(),
            "No answer from the radio part\nRadio part has the previous model");
}

TEST_F(UiWaiting, NotLongerThanForAPushWithoutAnAnswer)
{
  selectSecond();
  timerSet(0, 5);
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  ui.run(2200);
  EXPECT_EQ(uiBanner(), "Radio part refused the request");
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  pushResult = SYNC_OK;
  ui.run(4000);
  EXPECT_TRUE(rtifUiMirrorOpen());
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL}}));
}

TEST_F(UiWaiting, ALinkResetDrops)
{
  selectSecond();
  timerSet(0, 5);
  restartModule(0);
  pushResult = SYNC_OK;
  reconnect();
  ui.run(1000);
  EXPECT_TRUE(rtifUiMirrorOpen());
  EXPECT_EQ(commands(), std::vector<Bytes>{});
}

TEST_F(UiWaiting, OthersAreRefusedAtOnce)
{
  selectSecond();
  setCustomFailsafe(0);
  copySticksToOffset(0);
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_RANGECHECK);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  RTIF_SET_ALLOW_NEW_SENSORS(true);
  EXPECT_FALSE(allowNewSensors);
  EXPECT_FALSE(rtifUiLuaMayRequest(CMD_TELEM));
  ui.run(100);
  EXPECT_EQ(uiBanner(), "Radio part refused the request");
  confirm(SYNC_OK);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL}}));
}

// The first model stays on the RT, and it is in the bind mode
TEST_F(UiWaiting, TheEndOfAModeReachesTheRtInAnyCase)
{
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  ui.run(100);
  selectSecond();
  confirm(SYNC_CRC);
  ASSERT_FALSE(rtifUiMirrorOpen());
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_NORMAL);
  rtifUiCalibrate(CALIB_STEP_MIDPOINT);
  ui.run(100);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL},
                                {CMD_CALIB, CALIB_STEP_MIDPOINT}}));
}

TEST_F(UiWaiting, ARefusedRangeCheckOpensNoDialog)
{
  selectSecond();
  g_model.moduleData[0].type = MODULE_TYPE_MULTIMODULE;
  openModulePage(ui, 0);
  lv_obj_t* button = uiButton(STR_MODULE_RANGE);
  ASSERT_NE(button, nullptr);
  lv_event_send(button, LV_EVENT_CLICKED, nullptr);
  ui.run(100);
  EXPECT_FALSE(lv_obj_has_state(button, LV_STATE_CHECKED));
  EXPECT_FALSE(uiShows(STR_RANGE_TEST));
  // Later it opens
  confirm(SYNC_OK);
  lv_event_send(button, LV_EVENT_CLICKED, nullptr);
  ui.run(100);
  EXPECT_TRUE(uiShows(STR_RANGE_TEST));
}

// ---- Mode of a module, discovery

TEST_F(UiRequests, AnOldStateDoesNotEndABind)
{
  rt.result = [](const Bytes&) { return -1; };
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  RTIF_SET_ALLOW_NEW_SENSORS(true);
  reportMode(MODULE_MODE_NORMAL, false);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_BIND);
  EXPECT_TRUE(allowNewSensors);
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);  // not a new one
  ui.run(100);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_DISCOVER_SENSORS, 1},
                                {CMD_SET_MODULE_MODE, 0, MODULE_MODE_BIND}}));
  ui.run(2000);
  reportMode(MODULE_MODE_NORMAL, false);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  EXPECT_FALSE(allowNewSensors);
}

TEST_F(UiRequests, ALostNormalIsSentAgain)
{
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_BIND);
  ui.run(100);
  reportMode(MODULE_MODE_BIND);
  rt.result = [](const Bytes&) { return -1; };
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_NORMAL);
  reconnect();
  rt.result = [](const Bytes&) { return STATUS_OK; };
  commands();
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  reportMode(MODULE_MODE_BIND);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 0, MODULE_MODE_NORMAL}}));
  // A load forgets it: the mode does not come from this UI
  ui.call([] { loadModel("model1.yml", false); });
  ui.run(1000);
  commands();
  reportMode(MODULE_MODE_BIND);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_BIND);
  EXPECT_EQ(commands(), std::vector<Bytes>{});
}

TEST_F(UiRequests, TheEndOfABindOfAMultiModule)
{
  setMultiBindStatus(1, MULTI_BIND_INITIATED);
  setMultiBindStatus(0, MULTI_BIND_INITIATED);
  rt.send(MSG_EV_MODULE, EvModule{1});
  ui.run(50);
  EXPECT_EQ(getMultiBindStatus(1), MULTI_BIND_FINISHED);
  EXPECT_EQ(getMultiBindStatus(0), MULTI_BIND_INITIATED);
}

TEST_F(UiRequests, TheBindButtonAfterTheEndOfABind)
{
  g_model.moduleData[1].type = MODULE_TYPE_MULTIMODULE;
  openModulePage(ui, 1);
  lv_obj_t* button = uiButton(STR_MODULE_BIND);
  ASSERT_NE(button, nullptr);
  commands();
  lv_event_send(button, LV_EVENT_CLICKED, nullptr);
  ui.run(700);  // the page has changed the settings
  EXPECT_TRUE(lv_obj_has_state(button, LV_STATE_CHECKED));
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 1, MODULE_MODE_BIND}}));
  rt.send(MSG_EV_MODULE, EvModule{1});
  ui.run(200);
  EXPECT_EQ(commands(),
            (std::vector<Bytes>{{CMD_SET_MODULE_MODE, 1, MODULE_MODE_NORMAL}}));
  EXPECT_FALSE(lv_obj_has_state(button, LV_STATE_CHECKED));
  EXPECT_EQ(moduleState[1].mode, MODULE_MODE_NORMAL);
  EXPECT_EQ(getMultiBindStatus(1), MULTI_BIND_NONE);
}

// ---- Calibration

struct UiCalibration : public UiRequests {
  void open()
  {
    ui.call([] { startCalibration(); });
    ui.run(100);
  }

  void next()
  {
    Inputs inputs;
    for (uint32_t keys : {1u << KEY_ENTER, 0u}) {
      inputs.tail.keys = keys;
      rt.send(MSG_ST_INPUTS, inputs.payload());
      ui.run(200);
    }
  }

  std::vector<int> steps()
  {
    std::vector<int> result;
    for (auto& cmd : commands())
      if (cmd[0] == CMD_CALIB) result.push_back(cmd[1]);
    return result;
  }
};

TEST_F(UiCalibration, EachStepOnce)
{
  open();
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_START});
  next();
  EXPECT_TRUE(uiShows(STR_SETMIDPOINT));
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_MIDPOINT});
  ui.run(1000);
  next();
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_MOVE_STICKS});
  next();
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_STORE});
  EXPECT_TRUE(uiShows(STR_CALIB_DONE));
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiCalibration, ARefusedStepStartsAgain)
{
  open();
  next();
  steps();
  rt.result = [](const Bytes& cmd) {
    return cmd[2] == CALIB_STEP_START ? STATUS_OK : STATUS_PRECONDITION;
  };
  next();
  EXPECT_FALSE(uiShows(STR_MOVESTICKSPOTS));
  EXPECT_TRUE(uiShows(STR_START));
  EXPECT_EQ(uiBanner(), "Calibration not stored");
  EXPECT_EQ(steps(),
            (std::vector<int>{CALIB_STEP_MOVE_STICKS, CALIB_STEP_START}));
  ui.run(3500);
  EXPECT_EQ(uiBanner(), "");
  EXPECT_EQ(steps(), std::vector<int>{});
}

// The failed step and the START both fall into a time without a link
TEST_F(UiCalibration, TheStartWaitsForTheLink)
{
  open();
  next();
  next();
  ASSERT_TRUE(uiShows(STR_MOVESTICKSPOTS));
  rt.result = [](const Bytes&) { return -1; };
  steps();
  next();  // STORE, without an answer
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_STORE});
  rt.stop(ui);
  EXPECT_TRUE(uiShows(STR_START));
  EXPECT_EQ(steps(), std::vector<int>{});
  // The first START is lost in another reset
  rt.alive = true;
  ASSERT_TRUE(
      ui.runUntil(1500, [&] { return !rt.command(CMD_CALIB).empty(); }));
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_START});
  reconnect();
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_START});
  EXPECT_NE(uiBanner(), "No answer from the radio part");
  // It has an answer now: never again
  rt.result = [](const Bytes&) { return STATUS_OK; };
  ui.run(2100);
  rt.end.msgs.clear();
  ui.run(3000);
  EXPECT_LE(steps().size(), 1u);
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiCalibration, TheUserIsFasterThanTheStartThatIsDue)
{
  open();
  next();
  rt.stop(ui);
  EXPECT_TRUE(uiShows(STR_START));
  // Leaving the page does not cancel it, opening the page adds none
  ui.call([] { startCalibration(); });
  ui.run(100);
  steps();
  rt.alive = true;
  ui.run(1500);
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_START});
}

// The reset of the link still waits in the queue, so the RT gets nothing yet
TEST_F(UiCalibration, OpenedDirectlyAfterALoad)
{
  ui.call([] { rtifUiModelUnload(); });
  reconnect();
  commands();
  ui.call([] {
    rtifUiModelLoaded();
    startCalibration();
  });
  ui.run(100);
  EXPECT_EQ(steps(), std::vector<int>{CALIB_STEP_START});
  EXPECT_EQ(uiBanner(), "");
  ui.run(3000);
  EXPECT_EQ(steps(), std::vector<int>{});
}

TEST_F(UiCalibration, OpenedWithoutALink)
{
  rt.stop(ui);
  open();
  EXPECT_EQ(uiBanner(), "No answer from the radio part");
  ui.run(3000);
  EXPECT_EQ(uiBanner(), "Link to the radio part lost");
  rt.alive = true;
  ui.run(1500);
  EXPECT_EQ(uiBanner(), "");
  EXPECT_EQ(steps(), std::vector<int>{});
}

// ---- With the RT program

struct UiRtRequests : public testing::Test {
  UiProgram ui;

  void SetUp() override
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(1000, rtifUiMirrorOpen));
    ui.run(1500);
    ASSERT_TRUE(rtHostOut.pulses);
  }

  void press(uint8_t key)
  {
    simuSetKey(key, true);
    ui.run(200);
    simuSetKey(key, false);
    ui.run(300);
  }
};

TEST_F(UiRtRequests, EachFunctionWorksOnTheRt)
{
  timerSet(0, 5000);
  ui.run(300);
  EXPECT_NEAR(timersStates[0].val, 5000, 2);
  timerReset(0);
  ui.run(300);
  EXPECT_NEAR(timersStates[0].val, 0, 2);
  ui.run(2000);
  ASSERT_GT(sessionTimer, 1);
  rtifUiResetGlobalTimer(GLOBAL_TIMER_ALL);
  ui.run(300);
  EXPECT_LE(sessionTimer, 1);

  uiAnalogs[0] = 3000;
  ui.run(200);
  const int channel = channelOutputs[0];
  copySticksToOffset(0);
  ui.run(300);
  uiAnalogs[0] = 2048;
  ui.run(200);
  EXPECT_NEAR(channelOutputs[0], channel, 20);

  TestCall module = {};
  module.type = TestCall::MODULE_TYPE;
  module.value = MODULE_TYPE_MULTIMODULE;
  rtHostCalls.push_back(module);
  ui.run(200);
  ASSERT_TRUE(rtHostOut.modules[0].supply);
  restartModule(0);
  EXPECT_TRUE(ui.runUntil(500, [] { return !rtHostOut.modules[0].supply; }));
  EXPECT_TRUE(ui.runUntil(500, [] { return rtHostOut.modules[0].supply; }));

  TestCall sensor = {};
  sensor.type = TestCall::TELEM_RSSI;
  sensor.value = 80;
  rtHostCalls.push_back(sensor);
  sensor.type = TestCall::TELEM_VALUE;
  sensor.value = 55;
  rtHostCalls.push_back(sensor);
  ASSERT_TRUE(ui.runUntil(500, [] { return telemetryItems[0].value == 550; }));
  ASSERT_TRUE(telemetryItems[0].isAvailable());
  telemetryReset();
  EXPECT_TRUE(
      ui.runUntil(500, [] { return !telemetryItems[0].isAvailable(); }));
  // The RT accepts the others
  setCustomFailsafe(0);
  copyTrimsToOffset(1);
  moveTrimsToOffsets();
  copyMinMaxToOutputs(1);
  flightReset();
  ui.run(500);
  EXPECT_EQ(uiBanner(), "");
  EXPECT_LE(sessionTimer, 3);
}

TEST_F(UiRtRequests, ModuleMode)
{
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_RANGECHECK);
  ui.run(700);
  EXPECT_EQ(rtHostOut.modules[0].mode, MODULE_MODE_RANGECHECK);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_RANGECHECK);
  RTIF_SET_MODULE_MODE(0, MODULE_MODE_NORMAL);
  EXPECT_TRUE(ui.runUntil(
      100, [] { return rtHostOut.modules[0].mode == MODULE_MODE_NORMAL; }));
  ui.run(700);
  EXPECT_EQ(moduleState[0].mode, MODULE_MODE_NORMAL);
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiRtRequests, CalibrationOverAResetOfTheRt)
{
  ui.call([] { startCalibration(); });
  ui.run(200);
  press(KEY_ENTER);
  press(KEY_ENTER);
  ASSERT_TRUE(uiShows(STR_MOVESTICKSPOTS));
  rtHostKill();
  EXPECT_TRUE(
      ui.runUntil(1500, [] { return uiBanner() == "Calibration not stored"; }));
  EXPECT_TRUE(ui.runUntil(500, [] { return uiShows(STR_START); }));
  // And a complete one
  ASSERT_TRUE(ui.runUntil(4000, [] { return uiBanner().empty(); }));
  press(KEY_ENTER);
  press(KEY_ENTER);
  for (uint16_t value : {0, 4095, 2048}) {
    uiAnalogs.fill(value);
    ui.run(300);
  }
  uiAnalogs[2] = 0;
  ui.run(200);
  press(KEY_ENTER);
  ui.run(300);
  EXPECT_TRUE(uiShows(STR_CALIB_DONE));
  EXPECT_EQ(uiBanner(), "");
}
