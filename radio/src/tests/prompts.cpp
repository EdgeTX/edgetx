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

#include "gtests.h"
#include "hal/key_driver.h"
#include "prompts.h"
#include "warning_checks.h"
#include "gui/gui_common.h"

static const char* const T1 = "first";
static const char* const T2 = "second";
static const char* const T3 = "third";

static Prompt makePrompt(const char* title, uint8_t level = PROMPT_LEVEL_INFO,
                         PromptDoneFn done = nullptr, void* ctx = nullptr)
{
  Prompt p = {};
  p.kind = PROMPT_ALERT;
  p.level = level;
  p.sound = PROMPT_NO_SOUND;
  p.title = title;
  p.done = done;
  p.ctx = ctx;
  return p;
}

static const char* shownTitle()
{
  const Prompt* p = promptShown(nullptr);
  return p ? p->title : nullptr;
}

class PromptsTest : public EdgeTxTest
{
 protected:
  void SetUp() override
  {
    EdgeTxTest::SetUp();
    promptsReset();
  }
  void TearDown() override { promptsReset(); }
};

TEST_F(PromptsTest, oneShownAtATimeInPostingOrder)
{
  Prompt a = makePrompt(T1), b = makePrompt(T2);
  prompt_id_t ia = promptPost(&a);
  prompt_id_t ib = promptPost(&b);
  EXPECT_NE(ia, PROMPT_NONE);
  EXPECT_NE(ib, PROMPT_NONE);
  EXPECT_EQ(shownTitle(), nullptr);  // nothing until promptsRun()

  promptsRun();
  prompt_id_t shown;
  promptShown(&shown);
  EXPECT_EQ(shown, ia);
  EXPECT_EQ(promptResult(ia), PROMPT_PENDING);

  promptsRun();  // the second waits while the first is shown
  EXPECT_EQ(shownTitle(), T1);

  promptAnswer(ia, PROMPT_OK);
  EXPECT_EQ(promptResult(ia), PROMPT_OK);
  EXPECT_EQ(shownTitle(), nullptr);

  promptsRun();
  EXPECT_EQ(shownTitle(), T2);
  promptAnswer(ib, PROMPT_CANCEL);
  promptsRun();
  EXPECT_TRUE(promptsIdle());
}

TEST_F(PromptsTest, identicalPromptIsNotQueuedTwice)
{
  Prompt a = makePrompt(T1);
  prompt_id_t i1 = promptPost(&a);
  prompt_id_t i2 = promptPost(&a);
  EXPECT_EQ(i1, i2);
  promptsRun();
  EXPECT_EQ(promptPost(&a), i1);  // also while shown

  promptAnswer(i1, PROMPT_OK);
  promptsRun();
  EXPECT_TRUE(promptsIdle());

  // Once finished, the same message can be posted again
  prompt_id_t i3 = promptPost(&a);
  EXPECT_NE(i3, PROMPT_NONE);
  EXPECT_NE(i3, i1);
}

TEST_F(PromptsTest, moreUrgentPromptTakesTheScreen)
{
  Prompt info = makePrompt(T1, PROMPT_LEVEL_WARNING);
  Prompt critical = makePrompt(T2, PROMPT_LEVEL_CRITICAL);
  Prompt later = makePrompt(T3, PROMPT_LEVEL_WARNING);

  prompt_id_t ii = promptPost(&info);
  promptsRun();
  EXPECT_EQ(shownTitle(), T1);

  promptPost(&later);
  prompt_id_t ic = promptPost(&critical);
  promptsRun();
  EXPECT_EQ(shownTitle(), T2);
  EXPECT_EQ(promptResult(ii), PROMPT_PENDING);

  // An answer for a prompt no longer shown is ignored
  promptAnswer(ii, PROMPT_OK);
  EXPECT_EQ(promptResult(ii), PROMPT_PENDING);

  promptAnswer(ic, PROMPT_OK);
  promptsRun();
  // The interrupted prompt comes back before the one posted after it
  EXPECT_EQ(shownTitle(), T1);
}

TEST_F(PromptsTest, ownerClosesWaitingOrShownPrompt)
{
  Prompt a = makePrompt(T1), b = makePrompt(T2);
  prompt_id_t ia = promptPost(&a);
  prompt_id_t ib = promptPost(&b);
  promptsRun();

  promptClose(ib, PROMPT_RESOLVED);  // still waiting
  EXPECT_EQ(promptResult(ib), PROMPT_RESOLVED);
  promptClose(ia, PROMPT_RESOLVED);  // shown
  EXPECT_EQ(promptResult(ia), PROMPT_RESOLVED);

  promptsRun();
  EXPECT_EQ(shownTitle(), nullptr);
  EXPECT_TRUE(promptsIdle());

  // Closing again changes nothing
  promptClose(ia, PROMPT_OK);
  EXPECT_EQ(promptResult(ia), PROMPT_RESOLVED);
}

static int doneCalls;
static uint8_t doneResult;
static void* doneCtx;

static void onDone(uint8_t result, void* ctx)
{
  doneCalls++;
  doneResult = result;
  doneCtx = ctx;
}

TEST_F(PromptsTest, doneIsCalledFromPromptsRunOnly)
{
  doneCalls = 0;
  int token;
  Prompt a = makePrompt(T1, PROMPT_LEVEL_INFO, onDone, &token);
  prompt_id_t ia = promptPost(&a);
  promptsRun();

  promptAnswer(ia, PROMPT_OK);
  EXPECT_EQ(doneCalls, 0);  // not from inside the view's answer

  promptsRun();
  EXPECT_EQ(doneCalls, 1);
  EXPECT_EQ(doneResult, PROMPT_OK);
  EXPECT_EQ(doneCtx, &token);

  promptsRun();
  EXPECT_EQ(doneCalls, 1);  // once
}

static prompt_id_t chainedId;
static Prompt chained;

static void postNext(uint8_t, void*) { chainedId = promptPost(&chained); }

TEST_F(PromptsTest, doneMayPostTheNextPrompt)
{
  chained = makePrompt(T2);
  chainedId = PROMPT_NONE;
  Prompt a = makePrompt(T1, PROMPT_LEVEL_INFO, postNext);
  prompt_id_t ia = promptPost(&a);
  promptsRun();
  promptAnswer(ia, PROMPT_OK);

  promptsRun();
  EXPECT_NE(chainedId, PROMPT_NONE);
  EXPECT_EQ(shownTitle(), T2);
}

TEST_F(PromptsTest, fullTableRefusesAndFinishedSlotsAreReused)
{
  static const char* titles[16] = {"0", "1", "2", "3", "4", "5", "6", "7",
                                   "8", "9", "a", "b", "c", "d", "e", "f"};
  prompt_id_t ids[16];
  int posted = 0;
  for (int i = 0; i < 16; i++) {
    Prompt p = makePrompt(titles[i]);
    ids[i] = promptPost(&p);
    if (ids[i] != PROMPT_NONE) posted++;
  }
  EXPECT_EQ(posted, 8);
  EXPECT_EQ(ids[8], PROMPT_NONE);

  promptClose(ids[0], PROMPT_RESOLVED);
  Prompt p = makePrompt(titles[8]);
  prompt_id_t reused = promptPost(&p);
  EXPECT_NE(reused, PROMPT_NONE);

  // The old id is stale now: never mistaken for the new prompt
  EXPECT_NE(reused, ids[0]);
  EXPECT_EQ(promptResult(ids[0]), PROMPT_CANCEL);
  EXPECT_EQ(promptResult(reused), PROMPT_PENDING);
}

TEST_F(PromptsTest, unknownIdIsCancelled)
{
  EXPECT_EQ(promptResult(PROMPT_NONE), PROMPT_CANCEL);
  promptClose(PROMPT_NONE, PROMPT_OK);
  promptAnswer(PROMPT_NONE, PROMPT_OK);
  EXPECT_TRUE(promptsIdle());
}

TEST_F(PromptsTest, messageIsCopied)
{
  char buf[16];
  strcpy(buf, "local");
  Prompt a = makePrompt(T1);
  a.msg = buf;
  prompt_id_t ia = promptPost(&a);
  strcpy(buf, "changed");
  promptsRun();
  const Prompt* shown = promptShown(nullptr);
  ASSERT_NE(shown, nullptr);
  EXPECT_STREQ(shown->msg, "local");
  EXPECT_NE(shown->msg, buf);

  // Same text from another buffer: the same prompt
  char other[16];
  strcpy(other, "local");
  a.msg = other;
  EXPECT_EQ(promptPost(&a), ia);

  // No message stays no message, and differs from an empty one
  Prompt b = makePrompt(T1);
  prompt_id_t ib = promptPost(&b);
  EXPECT_NE(ib, ia);
  Prompt c = makePrompt(T1);
  c.msg = "";
  EXPECT_NE(promptPost(&c), ib);
}

TEST_F(PromptsTest, longMessageIsCut)
{
  char buf[PROMPT_TEXT_LEN + 10];
  memset(buf, 'x', sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  Prompt a = makePrompt(T1);
  a.msg = buf;
  promptPost(&a);
  promptsRun();
  EXPECT_EQ(strlen(promptShown(nullptr)->msg), (size_t)PROMPT_TEXT_LEN - 1);
}

TEST_F(PromptsTest, setMsgUpdatesTextAndRevision)
{
  Prompt a = makePrompt(T1);
  a.msg = "Throttle (35%)";
  prompt_id_t ia = promptPost(&a);
  promptsRun();
  uint8_t rev = promptTextRevision(ia);

  promptSetMsg(ia, "Throttle (35%)");  // unchanged
  EXPECT_EQ(promptTextRevision(ia), rev);

  char buf[24];
  strcpy(buf, "Throttle (20%)");
  promptSetMsg(ia, buf);
  buf[0] = 0;
  EXPECT_NE(promptTextRevision(ia), rev);
  EXPECT_STREQ(promptShown(nullptr)->msg, "Throttle (20%)");

  promptAnswer(ia, PROMPT_OK);
  promptSetMsg(ia, "late");  // finished: ignored
  EXPECT_EQ(promptResult(ia), PROMPT_OK);
}

TEST_F(PromptsTest, fromTaskMailboxTakesOneMessageAtATime)
{
  static const char* const M1 = "log error";
  static const char* const M2 = "other error";

  EXPECT_TRUE(promptPostFromTask(STR_WARNING, M1, nullptr));
  EXPECT_TRUE(promptPostFromTask(STR_WARNING, M1, nullptr));  // same one
  EXPECT_FALSE(promptPostFromTask(STR_WARNING, M2, nullptr));
  EXPECT_TRUE(promptsIdle());  // posted by the UI task only

  promptsRun();
  prompt_id_t id;
  const Prompt* p = promptShown(&id);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(p->kind, PROMPT_MESSAGE);
  EXPECT_STREQ(p->msg, M1);
  EXPECT_FALSE(promptPostFromTask(STR_WARNING, M2, nullptr));  // still shown

  promptAnswer(id, PROMPT_OK);
  promptsRun();  // mailbox free again
  EXPECT_TRUE(promptPostFromTask(STR_WARNING, M2, nullptr));
  promptsRun();
  p = promptShown(nullptr);
  ASSERT_NE(p, nullptr);
  EXPECT_STREQ(p->msg, M2);
}

// The startup warnings are prompts owned by the warning state machine.
class WarningPromptsTest : public PromptsTest
{
 protected:
  uint8_t sw = 0;       // a switch that exists and can warn on this radio
  int8_t goodPos = -1;  // its simu position the warning wants
  int8_t badPos = 1;

  uint8_t warnStateAt(int8_t pos)
  {
    simuSetSwitch(sw, pos);
    refreshInputsForWarnings();
    return g_model.getSwitchStateForWarning(sw);
  }

  void SetUp() override
  {
    PromptsTest::SetUp();
    RADIO_RESET();
    MODEL_RESET();
    // Only one switch warns: no throttle (centred sticks would raise it), no
    // pots, no other switch.
    g_model.disableThrottleWarning = true;
    g_model.potsWarnMode = 0;
    g_model.switchWarning = 0;

    // The first switch with two positions that read differently
    uint8_t good = 0;
    bool found = false;
    for (sw = 0; sw < switchGetMaxAllSwitches() && !found; sw++) {
      if (!SWITCH_EXISTS(sw) || !SWITCH_WARNING_ALLOWED(sw)) continue;
      good = warnStateAt(goodPos);
      found = (good != warnStateAt(badPos));
      if (found) break;
    }
    ASSERT_TRUE(found);
    g_model.setSwitchWarning(sw, good);
    simuSetSwitch(sw, badPos);
  }
  void TearDown() override
  {
    g_model.switchWarning = 0;
    g_model.disableThrottleWarning = false;
    simuSetSwitch(sw, -1);
    PromptsTest::TearDown();
  }

  prompt_id_t startSwitchWarning()
  {
    warningChecksStart(WCC_FLIGHT_RESET);
    warningChecksRun();
    promptsRun();
    prompt_id_t id;
    const Prompt* p = promptShown(&id);
    EXPECT_NE(p, nullptr);
    if (p) EXPECT_EQ(p->kind, PROMPT_SWITCH_WARNING);
    EXPECT_EQ(activeWarningCheck(), WCS_CHECK_SWITCHES);
    return id;
  }
};

TEST_F(WarningPromptsTest, closedByTheMachineOnceCorrected)
{
  prompt_id_t id = startSwitchWarning();
  simuSetSwitch(sw, goodPos);
  promptsRun();
  warningChecksRun();
  EXPECT_TRUE(warningChecksIdle());
  EXPECT_EQ(promptResult(id), PROMPT_RESOLVED);
  promptsRun();
  EXPECT_TRUE(promptsIdle());
}

TEST_F(WarningPromptsTest, skippedByThePilot)
{
  prompt_id_t id = startSwitchWarning();
  promptAnswer(id, PROMPT_OK);
  promptsRun();
  warningChecksRun();
  EXPECT_TRUE(warningChecksIdle());
  EXPECT_EQ(promptResult(id), PROMPT_OK);
}

TEST_F(WarningPromptsTest, restartClosesTheRunningWarning)
{
  prompt_id_t first = startSwitchWarning();
  prompt_id_t second = startSwitchWarning();
  EXPECT_EQ(promptResult(first), PROMPT_RESOLVED);
  EXPECT_NE(second, first);
  simuSetSwitch(sw, goodPos);
  promptsRun();
  warningChecksRun();
  EXPECT_TRUE(warningChecksIdle());
}

// Boot: a key held at power on is only named if still down after 3 s.
TEST_F(PromptsTest, keysStuckAtBoot)
{
  int key = 0;  // the first key this radio has
  while (key < (int)MAX_KEYS && !keyIsSupported(EnumKeys(key))) key++;
  if (key == (int)MAX_KEYS) GTEST_SKIP() << "no hardware key";

  simuSetKey(key, true);
  warningChecksStart(WCC_BOOT);
  warningChecksRun();
  EXPECT_EQ(activeWarningCheck(), WCS_IDLE);  // grace period
  EXPECT_FALSE(warningChecksIdle());

  g_tmr10ms += 310;
  warningChecksRun();
  EXPECT_EQ(activeWarningCheck(), WCS_CHECK_KEYS);
  promptsRun();
  prompt_id_t id;
  const Prompt* p = promptShown(&id);
  ASSERT_NE(p, nullptr);
  EXPECT_STRNE(p->msg, "");

  simuSetKey(key, false);
  promptsRun();
  warningChecksRun();
  EXPECT_EQ(promptResult(id), PROMPT_RESOLVED);
  EXPECT_NE(activeWarningCheck(), WCS_CHECK_KEYS);

  // let the rest of the boot sequence finish
  for (int i = 0; i < 10 && !warningChecksIdle(); i++) {
    prompt_id_t shown;
    if (promptShown(&shown)) promptAnswer(shown, PROMPT_OK);
    promptsRun();
    warningChecksRun();
  }
  EXPECT_TRUE(warningChecksIdle());
}

#if defined(EXTERNAL_ANTENNA)
TEST_F(PromptsTest, antennaAnswerAppliesTheChoice)
{
  setExternalAntennaEnabled(false);
  prompt_id_t id = postAntennaPrompt(ANTENNA_PROMPT_ASK);
  promptsRun();
  const Prompt* p = promptShown(nullptr);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(p->kind, PROMPT_CHOICE);
  EXPECT_EQ(p->choicesCount, 2);
  promptAnswer(id, PROMPT_CHOICE_FIRST + 1);  // external
  promptsRun();
  EXPECT_TRUE(globalData.externalAntennaEnabled);

  id = postAntennaPrompt(ANTENNA_PROMPT_CONFIRM);
  setExternalAntennaEnabled(false);
  promptsRun();
  promptAnswer(id, PROMPT_CANCEL);
  promptsRun();
  EXPECT_FALSE(globalData.externalAntennaEnabled);
}
#endif

#if defined(COLORLCD)

#include "mainwindow.h"
#include "prompt_view.h"
#include "view_main.h"

static void uiTick()
{
  promptsRun();
  promptViewSync();
  MainWindow::instance()->run();
}

// Two warnings posted at once: one dialog at a time, the second one opens
// once the first is closed by the user.
TEST_F(PromptsTest, colourWarningsDoNotStack)
{
  ViewMain::instance();
  MainWindow::instance()->run();
  auto& children = MainWindow::instance()->getChildren();
  size_t base = children.size();

  POPUP_WARNING(T1);
  POPUP_WARNING(T2);
  for (int i = 0; i < 3; i++) uiTick();
  EXPECT_EQ(children.size(), base + 1);
  EXPECT_STREQ(promptShown(nullptr)->msg, T1);

  children.back()->closeWindow();  // the user dismisses it
  for (int i = 0; i < 3; i++) uiTick();
  EXPECT_EQ(children.size(), base + 1);
  EXPECT_STREQ(promptShown(nullptr)->msg, T2);

  children.back()->closeWindow();
  for (int i = 0; i < 3; i++) uiTick();
  EXPECT_EQ(children.size(), base);
  EXPECT_TRUE(promptsIdle());
}

static int confirmed, cancelled;

TEST_F(PromptsTest, colourConfirmCallbacksAndAutoResolve)
{
  ViewMain::instance();
  MainWindow::instance()->run();
  auto& children = MainWindow::instance()->getChildren();
  size_t base = children.size();

  confirmed = cancelled = 0;
  bool resolved = false;
  uiConfirm(
      T1, T2, []() { confirmed++; }, []() { cancelled++; },
      [&]() { return resolved; });
  for (int i = 0; i < 3; i++) uiTick();
  EXPECT_EQ(children.size(), base + 1);
  EXPECT_EQ(confirmed + cancelled, 0);

  resolved = true;  // e.g. telemetry stopped
  for (int i = 0; i < 3; i++) uiTick();
  EXPECT_EQ(confirmed, 1);
  EXPECT_EQ(cancelled, 0);
  EXPECT_EQ(children.size(), base);

  // Closed any other way: cancelled
  uiConfirm(T1, T2, []() { confirmed++; }, []() { cancelled++; });
  for (int i = 0; i < 3; i++) uiTick();
  children.back()->closeWindow();
  for (int i = 0; i < 3; i++) uiTick();
  EXPECT_EQ(confirmed, 1);
  EXPECT_EQ(cancelled, 1);
}

#else

// B&W: an alert covers the menu until a key is pressed.
TEST_F(PromptsTest, bwAlertAcknowledgedByKeyPress)
{
  ALERT(T1, T2, AU_NONE);
  promptsRun();
  EXPECT_TRUE(isEventCaughtByPopup());
  EXPECT_TRUE(runPromptView(0));
  EXPECT_TRUE(runPromptView(EVT_ENTRY));  // not a key press
  EXPECT_FALSE(promptsIdle());
  runPromptView(EVT_KEY_FIRST(KEY_EXIT));
  promptsRun();
  EXPECT_TRUE(promptsIdle());
  EXPECT_FALSE(runPromptView(0));
}

#endif
