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

// The orderly end of the UI: what it has saved, and the time of the session.
// The program here ends the RT program with the UI, so most tests have an RT of
// their own.

#include <gtest/gtest.h>

#include <fstream>

#include "dialog.h"
#include "edgetx.h"
#include "os/sleep.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "targets/simu/simulib.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"
#include "tests/rtif_ui/ui_sync.h"

using namespace rtif;

constexpr uint32_t BEFORE = 5000;  // globalTimer

// The rest of the end takes 100 ms, and the main loop has a period of 50 ms
constexpr int WITHOUT_REQUEST_MS = 200 + 200;
constexpr int WITHOUT_ANSWER_MS = WITHOUT_REQUEST_MS + 2000;

static int valueOf(const std::string& file, const char* name)
{
  const size_t pos = file.find(name);
  return pos == std::string::npos ? -1
                                  : atoi(file.c_str() + pos + strlen(name));
}

struct UiEnd : public testing::Test {
  FakeRt rt;
  UiProgram ui;
  uint32_t sessionMs = 100000;  // the RT counts it
  uint32_t takenMs = 0;         // its value when the UI has taken it
  int requests = 0;
  bool answers = true;

  UiEnd()
  {
    rt.result = [this](const Bytes& cmd) {
      if (cmd[0] != CMD_RESET_GLOBAL_TIMER) return (int)STATUS_OK;
      EXPECT_EQ(cmd[2], GLOBAL_TIMER_SESSION);
      requests++;
      takenMs = sessionMs;
      sessionMs = 0;
      return answers ? (int)STATUS_OK : -1;
    };
    const RtHostStep step = rtHostStep;
    rtHostStep = [this, step](const Bytes& rx, Bytes& tx) {
      if (++sessionMs % 100 == 0 && rt.alive && rt.end.link.up() &&
          rt.end.link.buildMatch()) {
        StTimers timers = {};
        timers.sessionTimer = sessionMs / 1000;
        rt.send(MSG_ST_TIMERS, timers);
      }
      step(rx, tx);
    };
  }

  void start()
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(2000, rtifUiMirrorOpen));
    ui.run(500);
    g_eeGeneral.globalTimer = BEFORE;
  }

  // Of the files
  int globalTimer() const { return valueOf(ui.radioFile(), "globalTimer: "); }
  int trimStep() const { return valueOf(ui.modelFile(FIRST), "trimInc: "); }

  static void change()
  {
    g_model.trimInc = 1;
    storageDirty(EE_MODEL | EE_GENERAL);
  }

  // Ends the program after a change, which has to be in the files
  void stop(int limitMs)
  {
    change();
    const int ms = ui.stop(20000);
    EXPECT_GE(ms, 200);
    EXPECT_LE(ms, limitMs);
    EXPECT_EQ(trimStep(), 1);
  }
};

TEST_F(UiEnd, SessionIsAddedOnce)
{
  start();
  EXPECT_GE(sessionTimer, 100);
  stop(WITHOUT_REQUEST_MS);
  EXPECT_EQ(requests, 1);
  EXPECT_NEAR(globalTimer(), BEFORE + takenMs / 1000, 1);
  EXPECT_LT(sessionMs, 100u);
}

// The program was killed before, the RT goes on
TEST_F(UiEnd, StartAgainstARunningSession)
{
  const int saved = globalTimer();
  ASSERT_TRUE(ui.startToMainView());
  ui.run(1500);
  EXPECT_EQ(sessionTimer, sessionMs / 1000);
  EXPECT_EQ(globalTimer(), saved);
  ui.call([] {
    storageDirty(EE_GENERAL);
    storageCheck(true);
  });
  EXPECT_EQ(globalTimer(), std::max(saved, 0));
  EXPECT_EQ(requests, 0);
}

TEST_F(UiEnd, RequestLostAtALinkReset)
{
  start();
  rt.result = [this](const Bytes& cmd) {
    if (cmd[0] == CMD_RESET_GLOBAL_TIMER) requests++;
    return -1;
  };
  const RtHostStep step = rtHostStep;
  rtHostStep = [this, step](const Bytes& rx, Bytes& tx) {
    step(rx, tx);
    if (requests == 1) {
      requests++;
      rt.restart();
    }
  };
  stop(WITHOUT_ANSWER_MS);
  EXPECT_EQ(requests, 2);
  EXPECT_EQ(globalTimer(), BEFORE);
}

TEST_F(UiEnd, AnswerLost)
{
  start();
  answers = false;
  stop(WITHOUT_ANSWER_MS);
  EXPECT_EQ(requests, 1);
  EXPECT_EQ(globalTimer(), BEFORE);
}

TEST_F(UiEnd, RtStopsDuringTheEnd)
{
  start();
  change();
  simuStop();
  ui.run(100);
  rt.alive = false;
  stop(WITHOUT_ANSWER_MS);
  EXPECT_EQ(globalTimer(), BEFORE);
}

TEST_F(UiEnd, NoLink)
{
  start();
  rt.alive = false;
  ui.run(500);
  stop(WITHOUT_REQUEST_MS);
  EXPECT_EQ(requests, 0);
  EXPECT_EQ(globalTimer(), BEFORE);
}

TEST_F(UiEnd, OtherBuild)
{
  rt.end.cfg.buildId[0] ^= 1;
  rt.end.init(0);
  ASSERT_TRUE(ui.startToMainView());
  ui.run(500);
  ASSERT_EQ(uiLink.peer(), UiLink::PEER_OTHER_BUILD);
  g_eeGeneral.globalTimer = BEFORE;
  sessionTimer = 7;  // not from this RT
  stop(WITHOUT_REQUEST_MS);
  EXPECT_EQ(requests, 0);
  EXPECT_EQ(globalTimer(), BEFORE);
}

TEST_F(UiEnd, RtWithoutTheModel)
{
  start();
  rt.fast.flags = FAST_NO_MODEL;
  ui.run(100);
  ASSERT_FALSE(rtifUiMirrorOpen());
  stop(WITHOUT_REQUEST_MS);
  EXPECT_EQ(requests, 0);
  EXPECT_EQ(globalTimer(), BEFORE);
}

// None of these may wait for the user
TEST_F(UiEnd, MuchHappensDuringTheWait)
{
  start();
  answers = false;
  rt.send(MSG_EV_POPUP, EvPopup{RTIF_POPUP_TELEMETRY_FULL});
  rt.restartWithoutRf(ui, true, true);
  rt.pushResult = [](const FakeRt::Push&) { return SYNC_INVALID; };
  stop(WITHOUT_ANSWER_MS);
  EXPECT_EQ(requests, 1);
  EXPECT_EQ(rt.command(CMD_START_RF), Bytes{});
}

// The supply can end during the wait
TEST_F(UiEnd, SavesBeforeTheWait)
{
  start();
  answers = false;
  change();
  simuStop();
  ASSERT_TRUE(ui.runUntil(WITHOUT_REQUEST_MS, [&] { return requests == 1; }));
  EXPECT_EQ(trimStep(), 1);
  EXPECT_GT(ui.stop(WITHOUT_ANSWER_MS), 1000);  // it was still waiting
}

// The queue then has only values from before
TEST_F(UiEnd, SlowSaving)
{
  start();
  uiFsync = [](int) {
    sleep_ms(3000);
    return 0;
  };
  change();
  ASSERT_GT(ui.stop(60000), 3000);
  EXPECT_EQ(requests, 1);
  EXPECT_NEAR(globalTimer(), BEFORE + takenMs / 1000, 1);
}

TEST_F(UiEnd, ChangesOfTheRtDuringTheWait)
{
  start();
  answers = false;
  simuStop();
  ui.run(1000);
  ASSERT_EQ(requests, 1);
  // Trim of stick 1 in flight mode 0
  rt.report(idOf(FIRST), {toOwnedValue(0, 40)});
  ASSERT_GE(ui.stop(3000), 0);
  EXPECT_EQ(readOwned(g_model, 0), 40);
  static ModelData saved;
  ASSERT_FALSE(readModel(FIRST, (uint8_t*)&saved, sizeof(saved)));
  EXPECT_EQ(readOwned(saved, 0), 40);
}

// ---- With a dialog open

static bool confirmed;

struct Blocked {
  const char* name;
  std::function<void(UiEnd&)> open;
  const char* title;
};

struct UiEndDialog : public UiEnd, public testing::WithParamInterface<Blocked> {
};

static void later(void (*func)(void*)) { lv_async_call(func, nullptr); }

TEST_P(UiEndDialog, Ends)
{
  start();
  confirmed = false;
  GetParam().open(*this);
  ui.run(1000);
  EXPECT_TRUE(uiShowsLine(GetParam().title));
  stop(WITHOUT_REQUEST_MS);
  EXPECT_EQ(requests, 1);
  EXPECT_FALSE(confirmed);
  EXPECT_EQ(rt.command(CMD_START_RF), Bytes{});
}

INSTANTIATE_TEST_SUITE_P(
    All, UiEndDialog,
    testing::Values(
        Blocked{"Throttle",
                [](UiEnd& t) { t.rt.restartWithoutRf(t.ui, true, false); },
                STR_THROTTLE_UPPERCASE},
        Blocked{"Switches",
                [](UiEnd& t) { t.rt.restartWithoutRf(t.ui, false, true); },
                STR_SWITCHWARN},
        // It does not look at the power key
        Blocked{"ModelStillPowered",
                [](UiEnd&) {
                  later([](void*) {
                    confirmed = confirmationDialog(STR_MODEL_STILL_POWERED,
                                                   nullptr, false,
                                                   [] { return false; });
                  });
                },
                STR_MODEL_STILL_POWERED},
        Blocked{"Alert",
                [](UiEnd&) {
                  later([](void*) {
                    raiseAlert("Title", "Text", STR_PRESS_ANY_KEY_TO_SKIP,
                               AU_ERROR);
                  });
                },
                "Title"},
        Blocked{"Checklist",
                [](UiEnd& t) {
                  std::ofstream(t.ui.dir() + "/MODELS/FIRST.txt") << "Check it";
                  later([](void*) {
                    g_model.displayChecklist = 1;
                    checkAll();
                  });
                },
                "Check it"},
        Blocked{"Menu",
                [](UiEnd&) {
                  later([](void*) {
                    new ConfirmDialog("Title", "Text", [] {});
                  });
                },
                "Text"}),
    [](const auto& info) { return std::string(info.param.name); });

// ---- The link stays up, as for the USB storage

struct UiClose : public UiRtSync {
};

static void closeAndResume(void*)
{
  edgeTxClose(false);
  EXPECT_EQ(sessionTimer, 0);
  edgeTxResume();
}

TEST_F(UiClose, SessionWithTheRtProgram)
{
  start();
  ui.run(8000);
  const int session = sessionTimer;
  ASSERT_GE(session, 7);
  const uint32_t before = g_eeGeneral.globalTimer;
  const uint32_t linkSession = uiLink.session();
  later(closeAndResume);
  ui.run(1500);
  EXPECT_NEAR(g_eeGeneral.globalTimer, before + session, 1);
  EXPECT_EQ(valueOf(ui.radioFile(), "globalTimer: "),
            (int)g_eeGeneral.globalTimer);
  EXPECT_EQ(uiLink.session(), linkSession);
  EXPECT_TRUE(ui.runUntil(2000, rtifUiMirrorOpen));
  ui.run(500);
  EXPECT_LE(sessionTimer, 3);  // the RT counts from 0
  EXPECT_TRUE(rtHostOut.pulses);
  EXPECT_NE(rtHostOut.uiLink, 0);
}

// The values that only the RT has counted
TEST_F(UiClose, PersistentValuesAtTheEnd)
{
  start();
  uiAnalogs[4] = 3500;
  g_model.potsWarnMode = POTS_WARN_AUTO;
  g_model.potsWarnEnabled = 1;
  ui.run(4000);
  const int timer = timersStates[0].val;
  ASSERT_GT(timer, 1003);
  ASSERT_GT(ui.stop(1000), 0);
  static ModelData saved;
  ASSERT_FALSE(readModel(FIRST, (uint8_t*)&saved, sizeof(saved)));
  EXPECT_NEAR(saved.timers[0].value, timer, 1);
  EXPECT_NEAR(saved.potsWarnPosition[0], GET_LOWRES_POT_POSITION(0), 1);
  EXPECT_GT(saved.potsWarnPosition[0], 30);
}
