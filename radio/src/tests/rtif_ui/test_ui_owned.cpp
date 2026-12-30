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

// The values that the RT changes while it runs, on their way to both sides

#include <gtest/gtest.h>

#include "edgetx.h"
#include "gui/colorlcd/module/custom_failsafe.h"
#include "rtif/ui/rtif_ui.h"
#include "targets/simu/simulib.h"
#include "tests/rtif_ui/ui_sync.h"

using namespace rtif;

static OwnedValue trim(uint8_t idx, int32_t raw)
{
  return {OWNED_TRIM, idx, raw};
}
static OwnedValue gvar(uint8_t idx, int32_t value)
{
  return {OWNED_GVAR, idx, value};
}

static int uiValue(const OwnedValue& v)
{
  return readOwned(g_model, ownedIndex(v));
}

static void setUiValue(const OwnedValue& v)
{
  writeOwned(g_model, ownedIndex(v), v.value);
}

// ---- With an RT that does what the test needs

struct UiOwned : public UiSync {
  void SetUp() override
  {
    UiSync::SetUp();
    ASSERT_EQ(rt.dumps, 1);
    ASSERT_EQ(rt.writes.size(), 0u);
  }

  void setRtValue(const OwnedValue& v, bool rtNewer = false)
  {
    rt.owned[ownedIndex(v)] = v.value;
    if (rtNewer) rt.newer.insert(ownedIndex(v));
  }

  int rtValue(const OwnedValue& v) { return rt.owned[ownedIndex(v)]; }

  // It keeps the first model
  void refuseOtherModels(int syncResult)
  {
    rt.pushResult = [syncResult](const FakeRt::Push& push) -> int {
      return push.begin.target == TARGET_MODEL &&
                     push.begin.modelId != idOf(FIRST)
                 ? syncResult
                 : SYNC_OK;
    };
  }
};

TEST_F(UiOwned, ChangesOfTheRt)
{
  OwnedValue sticky = {OWNED_LS_STATE, 5, 1};
  OwnedValue failsafe = {OWNED_FAILSAFE, 31, -512};
  rt.report(idOf(FIRST), {trim(0x12, 21), gvar(0x03, -7), sticky, failsafe});
  ui.run(60);
  EXPECT_EQ(g_model.flightModeData[1].trim[2].value, 21);
  EXPECT_EQ(g_model.flightModeData[0].gvars[3], -7);
  EXPECT_TRUE(g_model.logicalSw[5].lsState);
  EXPECT_EQ(g_model.failsafeChannels[31], -512);
  ui.run(1000);
  EXPECT_EQ(rt.writes.size(), 0u);
  EXPECT_EQ(pushes(), 0u);
  // With the usual delay
  ui.run(1500);
  EXPECT_NE(ui.modelFile(FIRST).find("val: -512"), std::string::npos)
      << ui.modelFile(FIRST);
}

TEST_F(UiOwned, ChangesOfTheUi)
{
  setUiValue(trim(3, 14));
  setUiValue(gvar(0x10, -900));
  ui.run(400);
  ASSERT_EQ(rt.writes.size(), 1u);
  EXPECT_EQ(rt.writes[0].size(), 2u);
  EXPECT_EQ(rtValue(trim(3, 0)), 14);
  EXPECT_EQ((int16_t)rtValue(gvar(0x10, 0)), -900);
  ui.run(2000);
  EXPECT_EQ(rt.writes.size(), 1u);
  EXPECT_EQ(pushes(), 0u);
}

TEST_F(UiOwned, AllValuesBeforeThePush)
{
  for (int i = 0; i < OWNED_COUNT; i++)
    writeOwned(g_model, i, !readOwned(g_model, i));
  g_model.beepANACenter = 1;
  size_t writes = 0;
  rt.pushResult = [&](const FakeRt::Push&) {
    writes = rt.writes.size();
    return SYNC_OK;
  };
  ASSERT_TRUE(ui.runUntil(2000, [&] { return writes; }));
  size_t values = 0;
  for (auto& write : rt.writes) {
    EXPECT_LE(write.size(), 16u);
    values += write.size();
  }
  EXPECT_EQ(values, (size_t)OWNED_COUNT);
  EXPECT_EQ(writes, rt.writes.size());
  for (int i = 0; i < OWNED_COUNT; i++)
    EXPECT_EQ(rt.owned[i], readOwned(g_model, i)) << i;
}

// The user goes on while the RT has not reported the first value yet
TEST_F(UiOwned, OneWriteOnItsWay)
{
  rt.reportsWrites = false;
  setUiValue(trim(0, 1));
  ui.run(400);
  ASSERT_EQ(rt.writes.size(), 1u);
  setUiValue(trim(0, 2));
  ui.run(400);
  ASSERT_EQ(rt.writes.size(), 1u);
  rt.reportsWrites = true;
  rt.report(idOf(FIRST), {trim(0, 1)});
  ui.run(60);
  EXPECT_EQ(uiValue(trim(0, 0)), 2);
  ui.run(400);
  EXPECT_EQ(rt.writes.size(), 2u);
  EXPECT_EQ(rtValue(trim(0, 0)), 2);
  EXPECT_EQ(uiValue(trim(0, 0)), 2);
}

TEST_F(UiOwned, BackToTheOldValueBeforeTheReport)
{
  rt.reportsWrites = false;
  setUiValue(trim(0, 1));
  ui.run(400);
  setUiValue(trim(0, 0));
  ui.run(400);
  rt.reportsWrites = true;
  rt.report(idOf(FIRST), {trim(0, 1)});
  ui.run(700);
  EXPECT_EQ(rt.writes.size(), 2u);
  EXPECT_EQ(rtValue(trim(0, 1)), 0);
  EXPECT_EQ(uiValue(trim(0, 0)), 0);
}

TEST_F(UiOwned, WithoutAReportTheValueIsSentAgain)
{
  rt.reportsWrites = false;
  setUiValue(trim(0, 1));
  ui.run(1200);
  EXPECT_EQ(rt.writes.size(), 1u);
  rt.reportsWrites = true;
  ui.run(500);
  EXPECT_EQ(rt.writes.size(), 2u);
  ui.run(1500);
  EXPECT_EQ(rt.writes.size(), 2u);
}

TEST_F(UiOwned, AnotherReportThanTheOwnValueWins)
{
  rt.reportsWrites = false;
  setUiValue(gvar(0, 50));
  ui.run(400);
  rt.report(idOf(FIRST), {gvar(0, 51)});
  ui.run(1500);
  EXPECT_EQ(uiValue(gvar(0, 0)), 51);
  EXPECT_EQ(rt.writes.size(), 1u);
}

TEST_F(UiOwned, PopupOfAGlobalVariable)
{
  g_model.gvars[4].popup = 1;
  const auto last = gvarLastChanged;
  ASSERT_NE(last, 3);
  rt.report(idOf(FIRST), {gvar(3, 8)});
  ui.run(60);
  EXPECT_EQ(uiValue(gvar(3, 0)), 8);
  EXPECT_EQ(gvarLastChanged, last);
  rt.report(idOf(FIRST), {gvar(4, 9)});
  ui.run(100);
  EXPECT_EQ(gvarLastChanged, 4);
  lv_obj_t* popup = lv_obj_get_child(lv_layer_top(), -1);
  ASSERT_TRUE(popup);
  EXPECT_STREQ(lv_label_get_text(lv_obj_get_child(popup, 0)), "GV5  = 9");
}

// ---- Dump

TEST_F(UiOwned, DumpAtTheConnection)
{
  setRtValue(trim(0, 5), true);
  setRtValue(trim(1, 6));
  setRtValue(gvar(7, 77), true);
  newSession();
  ui.run(400);
  EXPECT_EQ(rt.dumps, 2);
  // The RT wins only for what it has changed itself
  EXPECT_EQ(uiValue(trim(0, 0)), 5);
  EXPECT_EQ(uiValue(gvar(7, 0)), 77);
  EXPECT_EQ(uiValue(trim(1, 0)), 0);
  ASSERT_EQ(rt.writes.size(), 1u);
  EXPECT_EQ(rt.writes[0].size(), 1u);
  EXPECT_EQ(rtValue(trim(1, 0)), 0);
  EXPECT_EQ(pushes(), 0u);
  ui.run(2500);
  ui.selectModel(SECOND);
  EXPECT_NE(ui.modelFile(FIRST).find("value: 5"), std::string::npos);
}

TEST_F(UiOwned, NothingIsSentBeforeTheDump)
{
  rt.dumpParts = 0;
  setUiValue(trim(0, 9));
  g_model.beepANACenter = 1;
  newSession();
  ui.run(2500);
  EXPECT_EQ(rt.dumps, 1 + 3);  // again after each second
  EXPECT_EQ(rt.writes.size(), 0u);
  EXPECT_EQ(pushes(), 0u);
  rt.dumpParts = 8;
  ui.run(1500);
  EXPECT_EQ(rt.dumps, 1 + 4);
  EXPECT_EQ(rt.writes.size(), 1u);
  EXPECT_EQ(pushes(), 1u);
}

TEST_F(UiOwned, AnIncompleteDumpCounts)
{
  setRtValue(trim(0, 5), true);
  rt.dumpParts = 7;
  newSession();
  setUiValue(trim(1, 9));
  ui.run(500);
  EXPECT_EQ(uiValue(trim(0, 0)), 5);
  // Its last part without the one before
  rt.dumpParts = 0;
  rt.sendDumpPart(idOf(FIRST), 0);
  rt.sendDumpPart(idOf(FIRST), 2);
  rt.sendDumpPart(idOf(FIRST), 7);
  ui.run(200);
  EXPECT_EQ(rt.writes.size(), 0u);
  for (int i = 0; i < 8; i++) rt.sendDumpPart(idOf(FIRST), i);
  ui.run(400);
  EXPECT_EQ(rt.writes.size(), 1u);
}

// The UI goes to another model and back in the middle of a dump
TEST_F(UiOwned, ALoadEndsADump)
{
  rt.dumpParts = 0;
  newSession();
  for (int i = 0; i < 4; i++) rt.sendDumpPart(idOf(FIRST), i);
  ui.run(60);
  ui.call([] {
    selectModel(SECOND);
    selectModel(FIRST);
    setUiValue(trim(0, 9));
  });
  setRtValue({OWNED_FAILSAFE, 31, 100}, true);
  for (int i = 4; i < 8; i++) rt.sendDumpPart(idOf(FIRST), i);
  ui.run(800);
  // The RT takes it for delivered
  EXPECT_EQ(g_model.failsafeChannels[31], 100);
  EXPECT_EQ(rt.writes.size(), 0u);
  rt.dumpParts = 8;
  ui.run(1000);
  EXPECT_EQ(rt.writes.size(), 1u);
}

TEST_F(UiOwned, NoDumpWithoutTheModel)
{
  rt.pushResult = [](const FakeRt::Push&) { return -1; };
  rt.summary.flags = SUMMARY_NO_MODEL;
  rt.summary.modelId = 0;
  rt.fast.flags = FAST_NO_MODEL;
  newSession();
  ui.run(1000);
  EXPECT_EQ(rt.dumps, 1);
  EXPECT_EQ(rt.pushes.back().begin.target, TARGET_MODEL);
}

TEST_F(UiOwned, DumpAfterEachSwitch)
{
  for (const char* name : {SECOND, FIRST}) {
    const int dumps = rt.dumps;
    ui.call([name] { selectModel(name); });
    ui.run(1000);
    EXPECT_EQ(rt.dumps, dumps + 1);
    EXPECT_EQ(rt.writes.size(), 0u);
  }
}

// ---- Reports for the previous model, to which the user returns

TEST_F(UiOwned, DroppedReportsWinAfterTheReturn)
{
  for (bool reset : {false, true}) {
    SCOPED_TRACE(reset);
    const int value = 20 + reset;
    refuseOtherModels(SYNC_CRC);
    rt.writes.clear();
    ui.call([value] {
      setUiValue(trim(1, value));  // directly before the switch
      storageDirty(EE_MODEL);
      selectModel(SECOND);
    });
    ui.run(700);
    setRtValue(trim(0, value));  // the RT has reported it, so not newer
    rt.report(idOf(FIRST), {trim(0, value)});
    ui.run(100);
    EXPECT_EQ(uiValue(trim(0, 0)), 0);
    if (reset) newSession();
    ui.call([] { selectModel(FIRST); });
    if (reset) newSession();
    ui.run(1000);
    EXPECT_EQ(uiValue(trim(0, 0)), value);
    EXPECT_EQ(rtValue(trim(0, 0)), value);
    EXPECT_EQ(uiValue(trim(1, 0)), value);
    EXPECT_EQ(rtValue(trim(1, 0)), value);
    // Only once: now the UI wins again
    setUiValue(trim(0, 0));
    ui.run(400);
    EXPECT_EQ(rtValue(trim(0, 0)), 0);
  }
}

TEST_F(UiOwned, DroppedEntriesOfADumpToo)
{
  refuseOtherModels(SYNC_CRC);
  rt.dumpParts = 0;
  newSession();
  ui.call([] { selectModel(SECOND); });
  setRtValue(trim(0, 20), true);
  setRtValue(trim(1, 21));
  rt.sendDumpPart(idOf(FIRST), 0);
  ui.run(700);
  rt.newer.clear();
  rt.dumpParts = 8;
  ui.call([] { selectModel(FIRST); });
  ui.run(1000);
  EXPECT_EQ(uiValue(trim(0, 0)), 20);
  EXPECT_EQ(uiValue(trim(1, 0)), 0);
}

// The RT has no longer what it has reported
TEST_F(UiOwned, NoMarksForAModelThatTheRtHasLeft)
{
  const struct {
    const char* name;
    std::function<void()> leave;
  } cases[] = {
      {"accepted",
       [this] {
         rt.pushResult = [](const FakeRt::Push&) { return SYNC_OK; };
         g_model.beepANACenter ^= 1;
       }},
      {"refused",
       [this] {
         refuseOtherModels(SYNC_INVALID);
         g_model.beepANACenter ^= 1;
       }},
      {"restarted",
       [this] {
         rt.summary.flags = SUMMARY_NO_MODEL;
         newSession();
         rt.summary.flags = 0;
       }},
      {"another one", [this] { rt.report(1234, {trim(3, 1)}); }},
  };
  for (auto& c : cases) {
    SCOPED_TRACE(c.name);
    refuseOtherModels(SYNC_CRC);
    ui.call([] { selectModel(SECOND); });
    ui.run(700);
    rt.report(idOf(FIRST), {trim(0, 20)});
    ui.run(100);
    c.leave();
    ui.run(700);
    // The next dump of the first model has another value than its file
    rt.summary.modelId = idOf(FIRST);
    setRtValue(trim(0, 20));
    refuseOtherModels(SYNC_CRC);
    newSession();
    ui.call([] { selectModel(FIRST); });
    ui.run(1500);
    EXPECT_EQ(uiValue(trim(0, 0)), 0);
    EXPECT_EQ(rtValue(trim(0, 0)), 0);
  }
}

// ---- Values that the RT would not take

TEST_F(UiOwned, AWrongValueIsNotSent)
{
  setUiValue(trim(0x21, 20 << 11));
  setUiValue(trim(0, 3));
  ui.run(1000);
  ASSERT_EQ(rt.writes.size(), 1u);
  EXPECT_EQ(rt.writes[0].size(), 1u);
  EXPECT_EQ(pushes(), 0u);
  EXPECT_EQ(uiBanner(), "Radio part rejected flightModeData[2]");
  setUiValue(trim(0x21, 4));
  ui.run(500);
  EXPECT_EQ(rtValue(trim(0x21, 0)), 4);
  EXPECT_EQ(uiBanner(), "");
}

// Not even for a model that the RT does not run
TEST_F(UiOwned, AnImageWithAWrongValueGoesAgainAfterItsCorrection)
{
  for (const char* name : {FIRST, SECOND}) {
    SCOPED_TRACE(name);
    rt.pushResult = [](const FakeRt::Push& push) {
      ModelCoreData image;
      if (push.begin.target == TARGET_RADIO) return SYNC_OK;
      memcpy(&image, push.image.data(), sizeof(image));
      return image.flightModeData[2].gvars[0] > GVAR_MAX + MAX_FLIGHT_MODES
                 ? SYNC_INVALID
                 : SYNC_OK;
    };
    ui.call([name] {
      if (name != FIRST) selectModel(name);
      setUiValue(gvar(0x20, 2000));
      g_model.beepANACenter ^= 1;
    });
    pushes();
    ui.run(1500);
    EXPECT_EQ(pushes(), 1u);
    EXPECT_NE(uiBanner(), "");
    setUiValue(gvar(0x20, 20));
    ui.run(1000);
    EXPECT_EQ(pushes(), 1u);
    EXPECT_EQ(uiBanner(), "");
    EXPECT_EQ(rtValue(gvar(0x20, 0)), 20);
  }
}

// ---- Function switches, with the second board

#if defined(FUNCTION_SWITCHES)
struct UiFunctionSwitches : public UiSync {
  int first = 0;  // its number among all switches

  void SetUp() override
  {
    UiSync::SetUp();
    while (!switchIsCustomSwitch(first)) first++;
    prepare();
    ui.run(700);
  }

  void prepare()
  {
    for (int i = first; i < first + 2; i++) {
      g_model.cfsSetType(i, SWITCH_2POS);
      g_model.cfsSetStart(i, FS_START_PREVIOUS);
    }
  }

  int states()
  {
    return g_model.cfsState(first) | g_model.cfsState(first + 1) << 1;
  }

  void rtHas(uint8_t states)
  {
    rt.fast.cfsState = states;
    ui.run(100);
  }
};

TEST_F(UiFunctionSwitches, TheFileFollowsTheRt)
{
  rtHas(0b10);
  EXPECT_EQ(states(), 0b10);
  EXPECT_EQ(rt.writes.size(), 0u);
  ui.run(2500);
  const std::string file = ui.modelFile(FIRST);
  const size_t list = file.find("customSwitches:");
  ASSERT_NE(list, std::string::npos);
  EXPECT_NE(file.find("state: 1", list), std::string::npos) << file;
}

TEST_F(UiFunctionSwitches, StatesOfTheOtherModel)
{
  rtHas(0b01);
  rt.pushResult = [](const FakeRt::Push&) { return -1; };
  ui.call([this] {
    selectModel(SECOND);
    prepare();
    g_model.cfsSetState(first, false);
    g_model.cfsSetState(first + 1, true);
  });
  ui.run(700);
  EXPECT_EQ(states(), 0b10);
  rt.fast.cfsState = 0b10;  // the RT takes over the image
  rt.acknowledge(rt.pushes.back(), SYNC_OK);
  ui.run(100);
  EXPECT_TRUE(rtifUiMirrorOpen());
  EXPECT_EQ(states(), 0b10);
}
#endif

// ---- With the RT program

TEST_F(UiRtSync, TrimsInBothDirections)
{
  start();
  rtHostCalls = {testCall(TestCall::SET_TRIM, 0, 0, 100)};
  ui.run(300);
  EXPECT_EQ(g_model.flightModeData[0].trim[0].value, 100);
  g_model.flightModeData[0].trim[0].value = -30;
  ui.run(600);
  EXPECT_EQ(rtHostOut.trim, -30);
  expectSameImages();
  // A trim key moves it from there
  simuSetTrim(1, true);
  ui.run(300);
  simuSetTrim(1, false);
  ui.run(600);
  EXPECT_NE(rtHostOut.trim, -30);
  EXPECT_EQ(g_model.flightModeData[0].trim[0].value, rtHostOut.trim);
  expectSameImages();
}

TEST_F(UiRtSync, EachKindOfValue)
{
  start();
  setUiValue(gvar(0x21, -100));
  setUiValue({OWNED_FAILSAFE, 9, 300});
  LogicalSwitchData& sw = g_model.logicalSw[7];
  sw.func = LS_FUNC_STICKY;
  sw.lsPersist = 1;
  ui.run(900);
  ASSERT_TRUE(rtifUiStickySwitch(7, true));
  ui.run(900);
  EXPECT_TRUE(sw.lsState);
  expectSameImages();
  ui.selectModel(SECOND);
  ui.selectModel(FIRST);
  ui.run(1000);
  EXPECT_TRUE(g_model.logicalSw[7].lsState);
  EXPECT_TRUE(getSwitch(SWSRC_FIRST_LOGICAL_SWITCH + 7));
  expectSameImages();
}

TEST_F(UiRtSync, CapturedFailsafeOnThePage)
{
  start();
  uiAnalogs[0] = 4095;
  ui.run(300);
  ui.call([] { new FailSafePage(INTERNAL_MODULE); });
  ui.run(200);
  char text[16];
  EXPECT_FALSE(uiShows("100.0%"));
  setCustomFailsafe(INTERNAL_MODULE);
  ui.run(700);
  EXPECT_GT(g_model.failsafeChannels[0], 900);
  snprintf(text, sizeof(text), "%d%%",
           calcRESXto100(g_model.failsafeChannels[0]));
  EXPECT_TRUE(uiShows(text)) << text;
  expectSameImages();
}

// The keys move a trim while the UI has the other model, for each time of the
// return, also with a link reset. The user has edited another one before.
TEST_F(UiRtSync, TrimsWhileTheUserGoesToAnotherModelAndBack)
{
  start();
  int value = 0;
  unsigned kept = 0;
  for (bool reset : {false, true}) {
    for (uint32_t ms = 0; ms < 400; ms += reset ? 100 : 30) {
      SCOPED_TRACE(ms);
      value++;
      bool left = false;  // the RT stops the pulses for a switch
      auto run = [&](uint32_t steps) {
        while (steps--) {
          ui.step();
          left |= !rtHostOut.pulses;
        }
      };
      ui.call([&] {
        g_model.flightModeData[0].trim[1].value = value;
        storageDirty(EE_MODEL);
        selectModel(SECOND);
      });
      run(ms / 2);
      rtHostCalls = {testCall(TestCall::SET_TRIM, 0, 0, value)};
      run(ms - ms / 2);
      if (reset) {
        rtHostStep = [](const Bytes&, Bytes&) {};
        run(400);
        rtHostStep = rtHostProcessStep;
      }
      ui.call([] { selectModel(FIRST); });
      run(1500);
      // After the gap, a push can take longer than the RT waits for it. The UI
      // then repeats it.
      ASSERT_TRUE(ui.runUntil(4000, rtifUiMirrorOpen));
      run(300);
      expectSameImages();
      EXPECT_EQ(g_model.flightModeData[0].trim[1].value, value);
      if (!left) {
        kept++;
        EXPECT_EQ(rtHostOut.trim, value);
      }
      if (HasFailure()) return;
    }
  }
  EXPECT_GT(kept, 0u);
}

TEST_F(UiRtSync, ALinkResetWhileBothSidesChangeValues)
{
  start();
  for (int i = 1; i <= 4; i++) {
    for (int gv = 0; gv < MAX_GVARS; gv++)
      g_model.flightModeData[i % MAX_FLIGHT_MODES].gvars[gv] = 10 * i + gv;
    rtHostCalls = {testCall(TestCall::SET_TRIM, 0, 0, 10 + i)};
    ui.run(80 * i);
    rtHostStep = [](const Bytes&, Bytes&) {};
    rtHostCalls = {};
    ui.run(400);
    rtHostStep = rtHostProcessStep;
    ui.run(1500);
    EXPECT_EQ(g_model.flightModeData[0].trim[0].value, 10 + i);
    EXPECT_EQ(g_model.flightModeData[i % MAX_FLIGHT_MODES].gvars[8],
              10 * i + 8);
    expectSameImages();
  }
}
