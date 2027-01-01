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
// The start of RF: the checks with their dialogs, the command, and the notice
// that RF is off. First with chosen states, then with the RT program.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

#include "gui/colorlcd/radio/radio_calibration.h"
#include "rtif/ui/rtif_ui.h"
#include "targets/simu/simulib.h"
#include "tests/rt_host/os_stepped.h"
#include "tests/rtif_ui/ui_sync.h"

using namespace rtif;

static bool throttleDialog() { return uiWarns(STR_THROTTLE_UPPERCASE); }
static bool switchDialog() { return uiWarns(STR_SWITCHWARN); }
static bool noDialog() { return !throttleDialog() && !switchDialog(); }
static int warningSounds()
{
  int count = 0;
  for (auto& sound : uiSounds())
    count += sound.find("thralert") != std::string::npos ||
             sound.find("swalert") != std::string::npos;
  return count;
}

// warningSounds() counts only files that exist
static void addWarningSounds(const UiProgram& ui)
{
  const std::string dir = ui.dir() + "/SOUNDS/en/SYSTEM/";
  std::filesystem::create_directories(dir);
  std::ofstream(dir + "thralert.wav").put('x');
  std::ofstream(dir + "swalert.wav").put('x');
}

// ---- Chosen states

struct UiStartRf : public testing::Test {
  FakeRt rt;
  UiProgram ui;
  int status = STATUS_OK;  // for the command, -1: no answer
  bool obeys = true;

  UiStartRf()
  {
    rt.result = [this](const Bytes& cmd) -> int {
      if (cmd[0] != CMD_START_RF) return STATUS_OK;
      if (obeys && status == STATUS_OK) rt.fast.flags = FAST_PULSES;
      return status;
    };
  }

  void setInputs(bool throttleUp, bool switchDown)
  {
    rt.inputs = Inputs(throttleUp, switchDown);
  }

  // The app starts while the RT is running with RF off
  void start(bool throttleUp, bool switchDown)
  {
    rt.fast.flags = 0;
    ui.start();
    setInputs(throttleUp, switchDown);
    ASSERT_TRUE(ui.runUntil(20000, [&] {
      return throttleUp   ? throttleDialog()
             : switchDown ? switchDialog()
                          : simuIsBootComplete() && !starts().empty();
    }));
  }

  void startWithRf()
  {
    ASSERT_TRUE(ui.startToMainView());
    setInputs(false, false);
    ui.run(300);
    ASSERT_EQ(uiBanner(), "");
    ASSERT_EQ(starts().size(), 0u);
  }

  void press(uint8_t key)
  {
    rt.inputs->tail.keys = 1u << key;
    ui.run(200);
    rt.inputs->tail.keys = 0;
    ui.run(200);
  }

  std::vector<CmdStartRf> starts() const
  {
    std::vector<CmdStartRf> result;
    for (auto& msg : rt.end.msgs) {
      if (msg.first != MSG_CMD || msg.second[0] != CMD_START_RF) continue;
      CmdStartRf cmd;
      EXPECT_EQ(msg.second.size(), sizeof(cmd));
      memcpy(&cmd, msg.second.data(), sizeof(cmd));
      result.push_back(cmd);
    }
    return result;
  }

  // The RT has lost its RAM
  void loseMemory(uint32_t runMs = 0)
  {
    rt.fast.flags = FAST_NO_MODEL;
    rt.summary = {0, 0, 0, 0, SUMMARY_NO_MODEL | SUMMARY_NO_RADIO};
    rt.pushResult = [this](const FakeRt::Push& push) {
      if (push.begin.target == TARGET_MODEL) {
        rt.fast.flags = 0;
        rt.summary.flags = 0;
      }
      return SYNC_OK;
    };
    rt.restart();
    ui.run(runMs);
  }
};

TEST_F(UiStartRf, WithNothingToWarnAbout)
{
  start(false, false);
  ui.run(1000);
  ASSERT_EQ(starts().size(), 1u);
  EXPECT_EQ(+starts()[0].modelId, idOf(FIRST));
  EXPECT_EQ(+starts()[0].lua, 0);
  EXPECT_TRUE(noDialog());
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiStartRf, OneDialogAfterTheOther)
{
  start(true, true);
  EXPECT_FALSE(switchDialog());
  EXPECT_TRUE(uiButton(STR_PRESS_ANY_KEY_TO_SKIP));
  EXPECT_TRUE(uiShows(STR_THROTTLE_NOT_IDLE));
  ui.run(1000);
  EXPECT_EQ(uiBanner(), "RF off");
  press(KEY_EXIT);
  EXPECT_FALSE(throttleDialog());
  EXPECT_TRUE(switchDialog());
  EXPECT_TRUE(starts().empty());
  press(KEY_EXIT);
  EXPECT_TRUE(noDialog());
  EXPECT_EQ(starts().size(), 1u);
  EXPECT_EQ(uiBanner(), "");
  ui.run(2000);
  EXPECT_TRUE(noDialog());  // with RF on, nothing changes
  EXPECT_EQ(starts().size(), 1u);
}

TEST_F(UiStartRf, TheEndOfTheConditionsEndsTheDialogs)
{
  start(true, true);
  setInputs(false, true);
  ui.run(100);
  EXPECT_FALSE(throttleDialog());
  EXPECT_TRUE(switchDialog());
  setInputs(false, false);
  ui.run(100);
  EXPECT_TRUE(noDialog());
  EXPECT_EQ(starts().size(), 1u);
}

TEST_F(UiStartRf, ModelSwitch)
{
  startWithRf();
  setInputs(true, false);
  ui.run(200);
  EXPECT_TRUE(noDialog());
  rt.pushResult = [this](const FakeRt::Push&) {
    rt.fast.flags = 0;
    return SYNC_OK;
  };
  ui.selectModel(SECOND, false);
  ASSERT_TRUE(ui.runUntil(1000, throttleDialog));
  EXPECT_TRUE(starts().empty());
  press(KEY_EXIT);
  ASSERT_EQ(starts().size(), 1u);
  EXPECT_EQ(+starts()[0].modelId, idOf(SECOND));
}

// ---- The command

TEST_F(UiStartRf, RepeatsARefusedCommand)
{
  status = STATUS_PRECONDITION;
  start(false, false);
  const size_t before = starts().size();
  ui.run(5000);
  EXPECT_NEAR(starts().size() - before, 10, 1);
  EXPECT_EQ(uiBanner(), "RF off");  // no notice about the answer
  status = STATUS_OK;
  ui.run(600);
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiStartRf, WaitsForTheAnswer)
{
  status = -1;
  start(false, false);
  const size_t before = starts().size();
  ASSERT_TRUE(ui.runUntil(3000, [&] { return starts().size() > before; }));
  ui.run(1500);
  EXPECT_EQ(starts().size(), before + 1);
  status = STATUS_OK;
  ASSERT_TRUE(ui.runUntil(1000, [&] { return starts().size() > before + 1; }));
  ui.run(100);
  EXPECT_EQ(uiBanner(), "");  // no notice about the missing one either
}

TEST_F(UiStartRf, NotDuringAPush)
{
  obeys = false;
  start(false, false);
  ui.run(1000);
  rt.pushResult = [](const FakeRt::Push&) { return -1; };
  const size_t pushes = rt.pushes.size();
  g_model.beepANACenter ^= 1;
  ASSERT_TRUE(ui.runUntil(1000, [&] { return rt.pushes.size() > pushes; }));
  ui.run(20);
  const size_t before = starts().size();
  ui.run(1500);
  EXPECT_EQ(starts().size(), before);
  rt.acknowledge(rt.pushes.back(), SYNC_OK);
  ui.run(700);
  EXPECT_GT(starts().size(), before);
  EXPECT_TRUE(noDialog());
}

// ---- When the checks count

// The RT calculates the inputs with its images
TEST_F(UiStartRf, InputsBeforeTheAnswerToThePushDoNotCount)
{
  for (int i = 0; i < 20; i++) {
    SCOPED_TRACE(i);
    const bool throttleUp = i % 2;
    static FakeRt::Push waiting;
    if (!i) {
      startWithRf();
    } else {
      rt.fast.flags = FAST_PULSES;
      ui.run(100);
    }
    setInputs(!throttleUp, false);
    const size_t before = starts().size();
    rt.pushResult = [](const FakeRt::Push& push) {
      waiting = push;
      return -1;
    };
    const size_t pushes = rt.pushes.size();
    ui.selectModel(throttleUp ? FIRST : SECOND, false);
    ASSERT_TRUE(ui.runUntil(1000, [&] { return rt.pushes.size() > pushes; }));
    rt.fast.flags = 0;
    ui.run(500 + i / 2);
    EXPECT_TRUE(noDialog());
    // The last old ones directly before the answer, in the same poll of the UI
    // in some of the phases of its main loop
    rt.send(MSG_ST_FAST, rt.fast);
    rt.send(MSG_ST_INPUTS, rt.inputs->payload());
    ui.run(2);
    rt.summary.modelId = waiting.begin.modelId;
    rt.acknowledge(waiting, SYNC_OK);
    setInputs(throttleUp, false);
    ASSERT_TRUE(ui.runUntil(
        300, [&] { return throttleDialog() || starts().size() > before; }));
    EXPECT_EQ(throttleDialog(), throttleUp);
    if (throttleUp) press(KEY_EXIT);
    EXPECT_EQ(starts().size(), before + 1);
    if (HasFailure()) return;
  }
}

TEST_F(UiStartRf, StateBeforeTheAnswerToThePushDoesNotCount)
{
  startWithRf();
  setInputs(true, false);
  rt.pushResult = [this](const FakeRt::Push&) {
    rt.sendsFast = false;
    return SYNC_OK;
  };
  rt.fast.flags = 0;
  obeys = false;
  ui.selectModel(SECOND, false);
  ASSERT_TRUE(ui.runUntil(1000, [&] { return !rt.sendsFast; }));
  ui.run(200);
  EXPECT_EQ(uiBanner(), "");
  EXPECT_TRUE(noDialog());
  rt.sendsFast = true;
  EXPECT_TRUE(ui.runUntil(100, throttleDialog));
}

TEST_F(UiStartRf, PushWhileADialogIsOpen)
{
  start(true, false);
  rt.pushResult = [](const FakeRt::Push&) { return -1; };
  const size_t pushes = rt.pushes.size();
  g_model.beepANACenter ^= 1;
  ASSERT_TRUE(ui.runUntil(1000, [&] { return rt.pushes.size() > pushes; }));
  ui.run(20);
  press(KEY_EXIT);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
  rt.acknowledge(rt.pushes.back(), SYNC_OK);
  ui.run(100);
  EXPECT_EQ(starts().size(), 1u);
}

// The queue then has only the states from the begin of the block
TEST_F(UiStartRf, MainLoopBlockedAfterThePush)
{
  startWithRf();
  rt.pushResult = [this](const FakeRt::Push&) {
    rt.fast.flags = 0;
    return SYNC_OK;
  };
  for (int i = 0; i < 6; i++) {
    SCOPED_TRACE(i);
    setInputs(false, false);
    const size_t before = starts().size();
    ui.selectModel(i % 2 ? FIRST : SECOND, false);
    ASSERT_TRUE(ui.runUntil(1000, rtifUiSynced));
    steppedBlock("menus", 3000);
    ui.run(2000);
    setInputs(true, false);
    ASSERT_TRUE(ui.runUntil(1500, throttleDialog));
    EXPECT_EQ(starts().size(), before);
    press(KEY_EXIT);
    EXPECT_EQ(starts().size(), before + 1);
    if (HasFailure()) return;
  }
}

TEST_F(UiStartRf, MainLoopBlockedWhileADialogIsOpen)
{
  start(true, false);
  setInputs(false, false);
  steppedBlock("menus", 3000);
  ui.run(2000);
  setInputs(true, false);
  ui.run(1500);
  EXPECT_TRUE(throttleDialog());
  EXPECT_TRUE(starts().empty());
}

// The checks need two evaluations with less than 300 ms in between
TEST_F(UiStartRf, SlowMainLoop)
{
  const auto runSlowly = [this](int count, uint32_t blockMs) {
    while (count--) {
      steppedBlock("menus", blockMs);
      ui.run(blockMs + 20);
    }
  };
  rt.fast.flags = 0;
  ui.start();
  setInputs(true, false);
  ui.run(5);
  runSlowly(20, 400);
  runSlowly(20, 250);
  ASSERT_TRUE(ui.runUntil(20000, throttleDialog));
  runSlowly(8, 250);
  EXPECT_TRUE(throttleDialog());
  setInputs(false, false);
  runSlowly(4, 250);
  EXPECT_TRUE(noDialog());
  EXPECT_EQ(starts().size(), 1u);
}

TEST_F(UiStartRf, NothingWithoutInputs)
{
  rt.fast.flags = 0;
  ASSERT_TRUE(ui.startToMainView());
  ui.run(1500);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
  EXPECT_EQ(uiBanner(), "RF off");
}

TEST_F(UiStartRf, RefusedRadioSettingsAfterGoodOnes)
{
  startWithRf();
  rt.pushResult = [this](const FakeRt::Push& push) {
    if (push.begin.target == TARGET_RADIO) return SYNC_INVALID;
    rt.fast.flags = 0;
    return SYNC_OK;
  };
  g_eeGeneral.vBatWarn++;
  ui.run(1000);
  EXPECT_EQ(uiBanner().find("Radio part rejected "), 0u);
  setInputs(true, false);
  ui.selectModel(SECOND, false);
  ASSERT_TRUE(ui.runUntil(1000, throttleDialog));
  press(KEY_EXIT);
  EXPECT_EQ(starts().size(), 1u);
  EXPECT_EQ(rt.fast.flags, FAST_PULSES);
}

TEST_F(UiStartRf, RefusedFirstRadioSettings)
{
  bool valid = false;
  rt.summary.flags = SUMMARY_NO_RADIO;
  rt.fast.flags = 0;
  rt.pushResult = [&](const FakeRt::Push& push) {
    return push.begin.target == TARGET_RADIO && !valid ? SYNC_INVALID : SYNC_OK;
  };
  ASSERT_TRUE(ui.startToMainView());
  setInputs(true, false);
  ui.run(1500);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
  valid = true;
  g_eeGeneral.vBatWarn++;
  ASSERT_TRUE(ui.runUntil(1000, throttleDialog));
  press(KEY_EXIT);
  EXPECT_EQ(starts().size(), 1u);
}

// ---- The start of the app

TEST_F(UiStartRf, AppStartWhileRfIsOn)
{
  ASSERT_TRUE(ui.startToMainView());
  setInputs(true, true);
  ui.run(2000);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
  EXPECT_EQ(uiBanner(), "");
}

// During the restart of a module, the RT has RF off and switches it on itself
TEST_F(UiStartRf, RfReturnsWhileADialogIsOpen)
{
  start(true, true);
  rt.fast.flags = FAST_PULSES;
  ui.run(200);
  EXPECT_EQ(uiBanner(), "");
  EXPECT_TRUE(throttleDialog());
  press(KEY_EXIT);
  press(KEY_EXIT);
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
}

struct UiStartWithoutRt : public UiStartRf,
                          public testing::WithParamInterface<bool> {
};

TEST_P(UiStartWithoutRt, ReachesTheMainView)
{
  if (GetParam())
    rt.end.cfg.buildId[0] ^= 1;
  else
    rt.alive = false;
  rt.restart();
  rt.fast.flags = 0;
  ASSERT_TRUE(ui.startToMainView());
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
  EXPECT_EQ(uiBanner(), GetParam() ? STR_RT_FW_DIFFERS : STR_RT_LINK_LOST);

  // The positions of the switches are not known
  g_model.switchWarning = 3;
  setAllPreflightSwitchStates();
  EXPECT_EQ(g_model.switchWarning, 3u);
  ui.run(60);
  EXPECT_EQ(uiBanner(), STR_RT_NO_ANSWER);
}

INSTANTIATE_TEST_SUITE_P(SilentAndOtherBuild, UiStartWithoutRt,
                         testing::Bool());

// ---- The link

// The link can return between the end of the dialog and its evaluation
TEST_F(UiStartRf, AShortLossOfTheLinkReleasesNothing)
{
  start(false, true);
  for (int i = 0; i < 600; i++) {
    rt.alive = false;
    ui.run(300 + i % 25);
    rt.alive = true;
    rt.send(MSG_ST_FAST, rt.fast);  // at once: a loss of a few ms
    ui.run(101 + i / 25);  // each length in many phases of the main loop
    ASSERT_TRUE(switchDialog());
  }
  EXPECT_TRUE(starts().empty());
}

TEST_F(UiStartRf, ALostLinkEndsTheDialog)
{
  for (bool throttle : {true, false}) {
    if (throttle) start(true, false);
    setInputs(throttle, !throttle);
    const auto dialog = throttle ? throttleDialog : switchDialog;
    ui.run(200);
    ASSERT_TRUE(dialog());
    rt.alive = false;
    ui.run(500);
    EXPECT_TRUE(noDialog());
    EXPECT_EQ(uiBanner(), "Link to the radio part lost");
    rt.alive = true;
    ui.run(500);
    EXPECT_TRUE(dialog());
    if (HasFailure()) return;
  }
  EXPECT_TRUE(starts().empty());
}

TEST_F(UiStartRf, LinkResetWhileADialogIsOpen)
{
  start(false, true);
  rt.restart();
  ui.run(1000);
  press(KEY_EXIT);
  EXPECT_TRUE(starts().empty());
  EXPECT_TRUE(switchDialog());  // it is a new one, or still open
  if (switchDialog()) press(KEY_EXIT);
  EXPECT_EQ(starts().size(), 1u);
}

TEST_F(UiStartRf, LinkResetBeforeTheAnswer)
{
  status = -1;
  start(false, true);
  press(KEY_EXIT);
  ASSERT_EQ(starts().size(), 1u);
  status = STATUS_OK;
  rt.restart();
  EXPECT_TRUE(ui.runUntil(1000, switchDialog));
  ui.run(500);
  EXPECT_EQ(starts().size(), 1u);
  press(KEY_EXIT);
  EXPECT_EQ(starts().size(), 2u);
}

// RF was on, so it starts again at once
TEST_F(UiStartRf, TheRtHasLostItsMemory)
{
  startWithRf();
  setInputs(true, true);
  const size_t pushes = rt.pushes.size();
  loseMemory();
  ASSERT_TRUE(ui.runUntil(2000, [&] { return !starts().empty(); }));
  EXPECT_EQ(rt.pushes.size(), pushes + 2);
  ui.run(1000);
  EXPECT_EQ(starts().size(), 1u);
  EXPECT_TRUE(noDialog());
}

// The user is at the radio for the restart, so the checks come again
TEST_F(UiStartRf, RebootByCommand)
{
  startWithRf();
  setInputs(true, false);
  ASSERT_TRUE(uiLink.request(CmdOneArg{CMD_REBOOT, 0, REBOOT_NORMAL}));
  ui.run(200);  // RF is on until the reset
  EXPECT_TRUE(noDialog());
  loseMemory();
  ASSERT_TRUE(ui.runUntil(2000, throttleDialog));
  EXPECT_TRUE(starts().empty());
  press(KEY_EXIT);
  EXPECT_EQ(starts().size(), 1u);
  // The one after that is not by command
  loseMemory();
  ASSERT_TRUE(ui.runUntil(2000, [&] { return starts().size() == 2; }));
  EXPECT_TRUE(noDialog());
}

TEST_F(UiStartRf, RefusedReboot)
{
  startWithRf();
  setInputs(true, false);
  const auto answer = rt.result;
  rt.result = [=](const Bytes& cmd) -> int {
    return cmd[0] == CMD_REBOOT ? STATUS_CANCELLED : answer(cmd);
  };
  ASSERT_TRUE(uiLink.request(CmdOneArg{CMD_REBOOT, 0, REBOOT_NORMAL}));
  ui.run(200);
  loseMemory();
  ASSERT_TRUE(ui.runUntil(2000, [&] { return !starts().empty(); }));
  EXPECT_TRUE(noDialog());
}

// Nobody knows whether RF was on in this session
TEST_F(UiStartRf, LinkResetBeforeTheFirstState)
{
  startWithRf();
  setInputs(true, true);
  rt.sendsFast = false;
  loseMemory(100);
  rt.restart();
  ui.run(100);
  rt.sendsFast = true;
  ASSERT_TRUE(ui.runUntil(2000, [&] { return !starts().empty(); }));
  EXPECT_TRUE(noDialog());
}

TEST_F(UiStartRf, LinkResetAfterAStateWithoutRf)
{
  startWithRf();
  setInputs(true, true);
  obeys = false;
  loseMemory(1000);
  EXPECT_TRUE(noDialog());
  const size_t before = starts().size();
  EXPECT_GE(before, 1u);
  rt.restart();
  EXPECT_TRUE(ui.runUntil(1000, throttleDialog));
  EXPECT_EQ(starts().size(), before);
}

TEST_F(UiStartRf, EndOfTheProgramReleasesNothing)
{
  addWarningSounds(ui);
  start(true, true);
  EXPECT_EQ(warningSounds(), 1);
  simuStop();
  for (int i = 0; i < 1000; i++) {
    ui.step();
    ASSERT_FALSE(switchDialog());
    ASSERT_EQ(warningSounds(), 0);
  }
  EXPECT_TRUE(starts().empty());
}

TEST_F(UiStartRf, LinkResetBeforeTheSecondDialog)
{
  start(true, true);
  rt.restart();
  for (int i = 0; i < 1000; i++) {
    ui.step();
    ASSERT_TRUE(throttleDialog());  // the link is back before it counts as lost
  }
  press(KEY_EXIT);
  EXPECT_TRUE(throttleDialog());
  EXPECT_FALSE(switchDialog());
  EXPECT_TRUE(starts().empty());
}

TEST_F(UiStartRf, EndOfTheProgramAtTheSecondDialog)
{
  start(false, true);
  simuStop();
  ui.run(1000);
  EXPECT_TRUE(starts().empty());
}

// ---- The notice that RF is off

TEST_F(UiStartRf, WithoutAKnownReason)
{
  startWithRf();
  obeys = false;
  rt.fast.flags = 0;
  ui.run(850);
  EXPECT_EQ(uiBanner(), "");
  ui.run(300);
  EXPECT_EQ(uiBanner(), "RF off");
  rt.fast.flags = FAST_PULSES;
  ui.run(150);
  EXPECT_EQ(uiBanner(), "");
  rt.fast.flags = 0;
  ui.run(150);
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiStartRf, NotCalibrated)
{
  startWithRf();
  setInputs(true, true);
  rt.pushResult = [this](const FakeRt::Push&) {
    rt.fast.flags = 0;
    return SYNC_OK;
  };
  ui.call([] {
    g_eeGeneral.chkSum++;
    selectModel(SECOND);
  });
  ui.run(1500);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
  EXPECT_EQ(uiBanner(), "RF off: not calibrated");
  // The patch of the RT brings the values of the calibration
  rt.patch(TARGET_RADIO, 0, offsetof(RadioCoreData, chkSum), evalChkSum());
  ASSERT_TRUE(ui.runUntil(1000, throttleDialog));
  press(KEY_EXIT);
  press(KEY_EXIT);
  EXPECT_EQ(starts().size(), 1u);
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiStartRf, NotCalibratedButRfIsOn)
{
  startWithRf();
  g_eeGeneral.chkSum++;
  setInputs(true, true);
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_EQ(uiBanner(), "");
}

// The RT must not get it between the last step and the answer to this step
TEST_F(UiStartRf, NoCommandDuringACalibration)
{
  startWithRf();
  ui.call([] { g_eeGeneral.chkSum++; });
  obeys = false;
  loseMemory();
  ASSERT_TRUE(ui.runUntil(2000, [&] { return !starts().empty(); }));
  ui.call([] { startCalibration(); });
  ui.run(200);
  press(KEY_ENTER);
  ASSERT_TRUE(uiShows(STR_SETMIDPOINT));
  const size_t before = starts().size();
  ui.run(2000);
  EXPECT_EQ(starts().size(), before);
  press(KEY_EXIT);
  ui.run(1000);
  EXPECT_GT(starts().size(), before);
}

// ---- Flight reset by the menu

TEST_F(UiStartRf, FlightResetWhileRfIsOn)
{
  startWithRf();
  setInputs(true, true);
  ui.run(100);
  static bool ended;
  ended = false;
  lv_async_call(
      [](void*) {
        flightReset();
        ended = true;
      },
      nullptr);
  ASSERT_TRUE(ui.runUntil(500, throttleDialog));
  ui.run(50);
  EXPECT_EQ(rt.command(CMD_FLIGHT_RESET).size(), sizeof(Cmd));
  EXPECT_EQ(uiBanner(), "");
  press(KEY_EXIT);
  EXPECT_FALSE(throttleDialog());
  EXPECT_TRUE(switchDialog());
  EXPECT_FALSE(ended);
  press(KEY_EXIT);
  EXPECT_TRUE(ended);
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(starts().empty());
}

// The dialogs of the checks are enough
TEST_F(UiStartRf, FlightResetWhileTheChecksAreDue)
{
  start(true, true);
  ui.call([] { flightReset(); });
  press(KEY_EXIT);
  EXPECT_FALSE(throttleDialog());
  EXPECT_TRUE(switchDialog());
  press(KEY_EXIT);
  EXPECT_TRUE(noDialog());
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_EQ(starts().size(), 1u);
}

// ---- With the RT program

constexpr int THROTTLE = 2;
constexpr int POT = 4;

struct UiRtStart : public testing::Test {
  UiProgram ui;

  void SetUp() override { addWarningSounds(ui); }

  void start()
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(1000, rtifUiMirrorOpen));
    ui.run(1500);
    ASSERT_TRUE(rf());
  }

  static bool rf() { return rtHostOut.pulses; }

  void press(uint8_t key)
  {
    simuSetKey(key, true);
    ui.run(200);
    simuSetKey(key, false);
    ui.run(300);
  }

  // Changes the text of a file of the settings
  void replace(const std::string& file, const std::string& from,
               const std::string& to)
  {
    const std::string path = ui.dir() + file;
    std::stringstream old;
    old << std::ifstream(path).rdbuf();
    std::string text = old.str();
    const size_t at = text.find(from);
    ASSERT_NE(at, std::string::npos);
    text.replace(at, from.size(), to);
    std::ofstream(path) << text;
  }

  // The warning expects the present position
  void warnAboutThePot()
  {
    g_model.potsWarnMode = POTS_WARN_MANUAL;
    g_model.potsWarnEnabled = 1;
    SAVE_POT_POSITION(0);
    storageDirty(EE_MODEL);
    ui.call([] { storageCheck(true); });
    ui.run(500);
  }
};

TEST_F(UiRtStart, StartWithARaisedThrottle)
{
  uiAnalogs[THROTTLE] = 2048;
  ui.start();
  ASSERT_TRUE(ui.runUntil(20000, throttleDialog));
  ui.run(1000);
  EXPECT_TRUE(throttleDialog());
  EXPECT_FALSE(rf());
  EXPECT_EQ(uiBanner(), "RF off");
  EXPECT_EQ(warningSounds(), 1);

  uiAnalogs[THROTTLE] = 0;
  ui.run(600);
  EXPECT_FALSE(throttleDialog());
  EXPECT_TRUE(rf());
  EXPECT_EQ(uiBanner(), "");
  ASSERT_TRUE(ui.runUntil(20000, simuIsBootComplete));
}

TEST_F(UiRtStart, ASwitchThatIsNotUp)
{
  ui.start();
  simuSetSwitch(0, 1);  // SA down
  ASSERT_TRUE(ui.runUntil(20000, switchDialog));
  ui.run(1000);
  EXPECT_FALSE(throttleDialog());
  EXPECT_FALSE(rf());
  EXPECT_EQ(uiBanner(), "RF off");
  EXPECT_EQ(warningSounds(), 1);
  simuSetSwitch(0, -1);
  ui.run(600);
  EXPECT_FALSE(switchDialog());
  EXPECT_TRUE(rf());
  EXPECT_EQ(uiBanner(), "");
}

// ENTER, RTN and a touch, as on a radio without a split
enum Warning { BY_THROTTLE, BY_SWITCH, BY_POT };
struct UiRtSkip : public UiRtStart,
                  public testing::WithParamInterface<std::tuple<int, Warning>> {
};

TEST_P(UiRtSkip, StartsRf)
{
  const auto [key, warning] = GetParam();
  start();
  if (warning == BY_THROTTLE) {
    uiAnalogs[THROTTLE] = 2048;
  } else if (warning == BY_SWITCH) {
    simuSetSwitch(0, 1);
  } else {
    warnAboutThePot();
    uiAnalogs[POT] = 3500;
  }
  ui.run(200);
  EXPECT_TRUE(rf());
  ui.selectCopy();
  const auto dialog = warning == BY_THROTTLE ? throttleDialog : switchDialog;
  ASSERT_TRUE(ui.runUntil(2000, dialog));
  ui.run(1000);
  ASSERT_FALSE(rf());
  if (warning == BY_POT)
    EXPECT_TRUE(
        uiShows((std::string(CHAR_POT) + getPotLabel(0) + " ").c_str()));
  if (key < 0)
    ui.touch(uiButton(STR_PRESS_ANY_KEY_TO_SKIP));
  else
    press(key);
  ui.run(300);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(rf());
  EXPECT_EQ(uiBanner(), "");
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(rf());
}

INSTANTIATE_TEST_SUITE_P(
    All, UiRtSkip,
    testing::Combine(testing::Values(KEY_ENTER, KEY_EXIT, -1),
                     testing::Values(BY_THROTTLE, BY_SWITCH, BY_POT)));

// It has lost its memory, too
TEST_F(UiRtStart, TheRtReturnsAfterRf)
{
  start();
  uiAnalogs[THROTTLE] = 2048;
  simuSetSwitch(0, 1);
  ui.run(200);
  rtHostKill();
  ASSERT_TRUE(ui.runUntil(4000, rf));
  ui.run(1500);
  EXPECT_TRUE(rf());
  EXPECT_TRUE(noDialog());
}

TEST_F(UiRtStart, TheRtReturnsDuringTheChecks)
{
  uiAnalogs[THROTTLE] = 2048;
  ui.start();
  ASSERT_TRUE(ui.runUntil(20000, throttleDialog));
  rtHostKill();
  ASSERT_TRUE(ui.runUntil(1000, noDialog));
  ASSERT_TRUE(ui.runUntil(4000, throttleDialog));
  EXPECT_FALSE(rf());
  press(KEY_EXIT);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(rf());
}

// The checks follow the direction of the new model
TEST_F(UiRtStart, ReversedThrottle)
{
  replace(std::string("/MODELS/") + SECOND,
          "timers:", "throttleReversed: 1\ntimers:");
  start();
  bool reversed = false;
  for (uint16_t value : {4095, 0, 0, 4095, 4095, 0}) {
    SCOPED_TRACE(value);
    uiAnalogs[THROTTLE] = value;
    ui.run(200);
    EXPECT_TRUE(noDialog());
    reversed = !reversed;
    ui.selectModel(reversed ? SECOND : FIRST, false);
    ASSERT_EQ(g_model.throttleReversed, reversed);
    const bool isUp = reversed ? value == 0 : value != 0;
    ASSERT_TRUE(ui.runUntil(1000, [] { return !rf(); }));
    ASSERT_TRUE(ui.runUntil(1500, [] { return throttleDialog() || rf(); }));
    ui.run(100);
    EXPECT_EQ(throttleDialog(), isUp);
    EXPECT_EQ(rf(), !isUp);
    if (isUp) press(KEY_EXIT);
    EXPECT_TRUE(rf());
    if (HasFailure()) return;
  }
}

// The idle position is where the ordinary calibration has a raised throttle,
// and the other way round.
static const char OLD_CALIBRATION[] =
    "   RV:\n      mid: 1023\n      spanNeg: 1008\n      spanPos: 1008\n";

struct UiRtCalibration : public UiRtStart,
                         public testing::WithParamInterface<bool> {
  static constexpr uint16_t IDLE = 1400;

  void expectWarning(bool up)
  {
    ASSERT_TRUE(ui.runUntil(20000, [] { return throttleDialog() || rf(); }));
    ui.run(100);
    EXPECT_EQ(throttleDialog(), up);
    EXPECT_EQ(rf(), !up);
  }
};

TEST_P(UiRtCalibration, AtPowerOn)
{
  replace("/RADIO/radio.yml", OLD_CALIBRATION,
          "   RV:\n      mid: 1400\n      spanNeg: 700\n      spanPos: 640\n");
  uiAnalogs[THROTTLE] = GetParam() ? 2048 : IDLE;
  ui.start();
  expectWarning(GetParam());
}

// The RT has the older radio settings, and gets the new ones with RF off
TEST_P(UiRtCalibration, WithOlderSettingsOnTheRt)
{
  uiAnalogs[THROTTLE] = 2048;
  ui.start();
  ASSERT_TRUE(ui.runUntil(20000, throttleDialog));
  press(KEY_EXIT);
  ASSERT_TRUE(ui.runUntil(20000, simuIsBootComplete));
  ui.run(500);
  uiAnalogs[THROTTLE] = GetParam() ? 2048 : IDLE;
  ui.run(100);
  ui.call([] {
    auto& calib = g_eeGeneral.calib[THROTTLE];
    calib.mid = 1400;
    calib.spanNeg = 700;
    calib.spanPos = 640;
    g_eeGeneral.chkSum = evalChkSum();
    selectModel(SECOND);
  });
  ASSERT_TRUE(ui.runUntil(1000, [] { return !rf(); }));
  expectWarning(GetParam());
}

INSTANTIATE_TEST_SUITE_P(IdleAndRaised, UiRtCalibration, testing::Bool());

// The position of a flex switch comes from the pot of the pushed settings
struct UiRtFlexSwitch : public UiRtStart,
                        public testing::WithParamInterface<bool> {
};

TEST_P(UiRtFlexSwitch, AtPowerOn)
{
  replace("/RADIO/radio.yml", "   P3:\n      type: with_detent",
          "   P3:\n      type: switch");
  std::ofstream(ui.dir() + "/RADIO/radio.yml", std::ios::app)
      << "flexSwitches:\n   FL1:\n      channel: P3\n";
  replace("/RADIO/radio.yml", "   FL1:\n      type: NONE",
          "   FL1:\n      type: 2POS");
  replace(std::string("/MODELS/") + FIRST, "switchWarning:\n",
          "switchWarning:\n   FL1:\n      pos: up\n");
  uiAnalogs[POT + 2] = GetParam() ? 4095 : 0;
  ui.start();
  ASSERT_TRUE(ui.runUntil(20000, [] { return switchDialog() || rf(); }));
  ui.run(100);
  ASSERT_EQ(switchGetFlexConfig_raw(0), 2);
  EXPECT_EQ(switchDialog(), GetParam());
  EXPECT_EQ(rf(), !GetParam());
}

INSTANTIATE_TEST_SUITE_P(UpAndDown, UiRtFlexSwitch, testing::Bool());

TEST_F(UiRtStart, FlightReset)
{
  start();
  uiSounds();
  uiAnalogs[THROTTLE] = 2048;
  ui.run(200);
  lv_async_call([](void*) { flightReset(); }, nullptr);
  ASSERT_TRUE(ui.runUntil(500, throttleDialog));
  ui.run(1000);
  EXPECT_TRUE(throttleDialog());
  EXPECT_TRUE(rf());
  EXPECT_EQ(uiBanner(), "");
  press(KEY_EXIT);
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_EQ(warningSounds(), 1);
  EXPECT_TRUE(rf());
}

// RF was on without a calibration, so it comes back without the checks. But
// after a calibration, nobody has checked the new values.
TEST_F(UiRtStart, CalibrationAfterTheReturnOfTheRt)
{
  start();
  ui.call([] {
    g_eeGeneral.chkSum++;
    storageDirty(EE_GENERAL);
    storageCheck(true);
  });
  ui.run(1000);
  ASSERT_TRUE(rf());
  rtHostKill();
  ASSERT_TRUE(
      ui.runUntil(4000, [] { return uiBanner() == "RF off: not calibrated"; }));
  ui.run(1000);
  ASSERT_FALSE(rf());
  uiAnalogs[THROTTLE] = 2048;
  ui.call([] { startCalibration(); });
  ui.run(200);
  press(KEY_ENTER);
  press(KEY_ENTER);
  for (uint16_t value : {0, 4095, 2048}) {
    uiAnalogs.fill(value);
    ui.run(300);
  }
  ASSERT_TRUE(uiShows(STR_MOVESTICKSPOTS));
  press(KEY_ENTER);
  ui.run(600);
  EXPECT_TRUE(throttleDialog());
  EXPECT_FALSE(rf());
  uiAnalogs[THROTTLE] = 0;
  ui.run(600);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(rf());
}

// The throttle goes up and to its centre, as the page demands. A dialog must
// not cover it, also when the RT is lost.
TEST_F(UiRtStart, NoDialogOverTheCalibration)
{
  uiAnalogs[THROTTLE] = 2048;
  ui.start();
  ASSERT_TRUE(ui.runUntil(20000, throttleDialog));
  press(KEY_EXIT);
  ASSERT_TRUE(ui.runUntil(20000, simuIsBootComplete));
  ui.run(500);
  ASSERT_TRUE(rf());
  ui.call([] { startCalibration(); });
  ui.run(200);
  for (const char* step : {STR_SETMIDPOINT, STR_MOVESTICKSPOTS}) {
    press(KEY_ENTER);
    ASSERT_TRUE(uiShows(step));
    ui.run(500);
    EXPECT_TRUE(noDialog());
    EXPECT_TRUE(rf());
  }
  rtHostKill();
  ui.run(100);
  ASSERT_TRUE(ui.runUntil(4000, rf));
  ui.run(1000);
  EXPECT_TRUE(noDialog());
  EXPECT_TRUE(rf());
}

// A radio without settings: first the calibration, only then the throttle
struct UiRtFirstCalibration : public UiRtStart,
                              public testing::WithParamInterface<bool> {
};

TEST_P(UiRtFirstCalibration, ThenRf)
{
  std::filesystem::remove(ui.dir() + "/RADIO/radio.yml");
  uiAnalogs[THROTTLE] = 2048;
  simuSetSwitch(0, 1);
  ui.start();
  // Two messages: no valid settings, new ones are written
  ASSERT_TRUE(ui.runUntil(20000, [] { return uiShows(STR_BAD_RADIO_DATA); }));
  ui.run(1000);  // the keys come over the link
  press(KEY_ENTER);
  ASSERT_TRUE(uiShows(STR_STORAGE_FORMAT));
  press(KEY_ENTER);
  ASSERT_TRUE(ui.runUntil(20000, [] { return uiShows(STR_START); }));
  ui.run(700);
  EXPECT_TRUE(noDialog());
  EXPECT_FALSE(rf());
  EXPECT_EQ(uiBanner(), "RF off: not calibrated");

  press(KEY_ENTER);
  EXPECT_TRUE(uiShows(STR_SETMIDPOINT));
  press(KEY_ENTER);
  for (uint16_t value : {0, 4095, 2048}) {
    uiAnalogs.fill(value);
    ui.run(300);
  }
  EXPECT_TRUE(noDialog());
  uiAnalogs[THROTTLE] = GetParam() ? 2048 : 0;
  ui.run(300);
  press(KEY_ENTER);
  ui.run(300);
  if (GetParam()) {
    EXPECT_TRUE(throttleDialog());
    EXPECT_FALSE(rf());
    uiAnalogs[THROTTLE] = 0;
    ui.run(600);
  }
  EXPECT_FALSE(throttleDialog());
  EXPECT_TRUE(rf());
  EXPECT_EQ(uiBanner(), "");
}

INSTANTIATE_TEST_SUITE_P(IdleAndRaised, UiRtFirstCalibration, testing::Bool());
