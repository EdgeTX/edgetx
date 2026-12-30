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

// Trims, GVars, sticky logical switches and failsafe values: both sides change
// them, the RT reports its own changes and keeps them until the UI has them

#include <algorithm>
#include <map>

#include "port_test.h"

constexpr uint32_t MODEL_A = 0xA0001, MODEL_B = 0xB0002;
constexpr int ALL_VALUES = 303, DUMP_PARTS = 8;
constexpr uint32_t SCAN_MS = 100;

// field, idx
using Id = std::pair<uint8_t, uint8_t>;
constexpr Id TRIM_1 = {OWNED_TRIM, 0};
constexpr Id STICKY = {OWNED_LS_STATE, TEST_STICKY_SWITCH};
constexpr Id GVAR_1 = {OWNED_GVAR, 0};

struct OwnedTest : PortTest {
  struct Value {
    int32_t value;
    bool rtNewer;
  };
  std::map<Id, Value> dump;  // the last one

  OwnedTest() : PortTest("basic")
  {
    EXPECT_EQ(push(TARGET_MODEL, MODEL_A), SYNC_OK);
    line.run(700);
    received.clear();
  }

  void setTrim(int value, int trim = 0)
  {
    rt.calls.push_back({TestCall::SET_TRIM, (uint8_t)trim, 0, value, {}});
  }

  void block(uint8_t task, int ms)
  {
    rt.calls.push_back({TestCall::BLOCK_TASK, task, 0, ms, {}});
  }

  bool write(uint32_t modelId, const std::vector<OwnedValue>& values)
  {
    return ui.ownedWrite(modelId, values.data(), values.size());
  }

  bool write(Id id, int32_t value)
  {
    return write(MODEL_A, {{id.first, id.second, value}});
  }

  // All reported values of an entry of this model
  std::vector<int> reports(Id id, uint32_t modelId = MODEL_A) const
  {
    std::vector<int> result;
    for (const Received& r : all(MSG_EV_OWNED)) {
      const OwnedList list = as<OwnedList>(r);
      if (list.modelId != modelId) continue;
      for (int i = 0; i < list.n; i++) {
        OwnedValue v;
        memcpy(&v, r.msg.payload + sizeof(list) + i * sizeof(v), sizeof(v));
        if (Id{v.field, v.idx} == id) result.push_back(+v.value);
      }
    }
    return result;
  }

  bool requestDump()
  {
    ui.dumpComplete = false;
    return ui.request(MSG_OWNED_DUMP_REQ, nullptr, 0);
  }

  // Not more than two in a second
  void readDump(uint32_t modelId = MODEL_A)
  {
    ASSERT_TRUE(requestDump());
    line.runUntil(500, [&] { return ui.dumpComplete; });
    ASSERT_TRUE(ui.dumpComplete);
    EXPECT_EQ(ui.dumpModelId, modelId);
    EXPECT_EQ(ui.dumpCount, ALL_VALUES);
    dump.clear();
    for (int i = 0; i < ui.dumpCount; i++) {
      const OwnedValue v = ui.dump[i];
      const Id id = {(uint8_t)(v.field & ~OWNED_RT_NEWER), v.idx};
      dump[id] = {v.value, (v.field & OWNED_RT_NEWER) != 0};
    }
    EXPECT_EQ(dump.size(), (size_t)ALL_VALUES);
  }

  int newerCount() const
  {
    return std::count_if(dump.begin(), dump.end(),
                         [](const auto& d) { return d.second.rtNewer; });
  }

  void restartUi()
  {
    received.clear();
    ui.cfg.bootId++;
    ui.start(line.now);
  }

  void newSession()
  {
    restartUi();
    line.run(1500);
    ASSERT_TRUE(ui.link.up());
  }
};

// ---- Reports

TEST(RtOwned, ChangeOfTheRt)
{
  OwnedTest l;
  for (int value : {42, -17}) {
    l.received.clear();
    l.setTrim(value);
    l.line.run(SCAN_MS + 20);
    // The complete word without a sign, the mode is 0
    EXPECT_EQ(l.reports(TRIM_1), std::vector<int>{value & 0x7FF});
    EXPECT_EQ(l.all(MSG_EV_OWNED).size(), 1u);
    l.line.run(500);
    EXPECT_EQ(l.all(MSG_EV_OWNED).size(), 1u);
  }
  EXPECT_TRUE(l.all(MSG_EV_CONFIG_PATCH).empty());
}

// Every value has its place, and each write is reported
TEST(RtOwned, AllValues)
{
  OwnedTest l;
  std::vector<OwnedValue> values;
  for (uint8_t mode = 0; mode < PROTO_FLIGHT_MODES; mode++) {
    for (uint8_t i = 0; i < PROTO_TRIMS; i++)
      values.push_back(
          {OWNED_TRIM, (uint8_t)(mode << 4 | i), 1 + mode * 8 + i});
    for (uint8_t i = 0; i < PROTO_GVARS; i++)
      values.push_back(
          {OWNED_GVAR, (uint8_t)(mode << 4 | i), -(1 + mode * 16 + i)});
  }
  // Those that no function sets keep the value
  for (uint8_t i = 0; i < PROTO_LOGICAL_SWITCHES; i++)
    if (i != TEST_STICKY_SWITCH) values.push_back({OWNED_LS_STATE, i, i & 1});
  for (uint8_t i = 0; i < PROTO_CHANNELS; i++)
    values.push_back({OWNED_FAILSAFE, i, i % 2 ? -1000 - i : 1000 + i});
  ASSERT_EQ(values.size(), ALL_VALUES - 1u);

  for (size_t pos = 0; pos < values.size(); pos += 16) {
    const size_t end = std::min(pos + 16, values.size());
    ASSERT_TRUE(l.write(MODEL_A, {values.begin() + pos, values.begin() + end}));
    l.line.run(20);
  }
  l.line.run(200);
  l.readDump();
  EXPECT_EQ(l.newerCount(), 0);
  for (const OwnedValue& v : values) {
    const Id id = {v.field, v.idx};
    EXPECT_EQ(l.dump[id].value, +v.value) << +v.field << ", " << +v.idx;
    EXPECT_EQ(l.reports(id), std::vector<int>{v.value});
  }
  EXPECT_EQ(l.rt.out.messagesDropped, 0u);
  // They are in the active model
  EXPECT_EQ(l.read().failsafe[7], -1007);
  EXPECT_EQ(l.rt.out.trim, 1);
}

TEST(RtOwned, WritesThatAreDropped)
{
  OwnedTest l;
  const OwnedValue trim = {OWNED_TRIM, 0, 5};
  const std::vector<OwnedValue> bad = {
      {OWNED_LS_STATE, 1, 2},  {OWNED_FAILSAFE, 0, 32768},
      {OWNED_FAILSAFE, 32, 0}, {OWNED_GVAR, 0x0F, 0},
      {OWNED_TRIM, 0x90, 0},   {OWNED_TRIM, 1, 20 << 11},
  };
  uint32_t dropped = 0;
  for (const OwnedValue& v : bad) {
    ASSERT_TRUE(l.write(MODEL_A, {trim, v}));
    l.line.run(50);
    EXPECT_EQ(l.rt.out.messagesDropped, ++dropped);
  }
  // Another model
  ASSERT_TRUE(l.write(MODEL_B, {trim}));
  l.line.run(200);
  EXPECT_EQ(l.rt.out.messagesDropped, dropped);
  EXPECT_EQ(l.rt.out.trim, 0);
  EXPECT_TRUE(l.all(MSG_EV_OWNED).empty());
  EXPECT_TRUE(l.ui.link.idle());
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}

TEST(RtOwned, GvarOutsideItsLimits)
{
  OwnedTest l;
  l.images.set(FIELD_GVAR_LIMIT, 0, 50);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l.received.clear();
  ASSERT_TRUE(l.write(GVAR_1, 700));
  l.line.run(200);
  EXPECT_EQ(l.reports(GVAR_1), std::vector<int>{700});
}

// The mixer keeps its state of the switch
TEST(RtOwned, StateOfAStickySwitch)
{
  OwnedTest l;
  ASSERT_TRUE(l.write(STICKY, 1));
  l.line.run(300);
  EXPECT_EQ(l.reports(STICKY), (std::vector<int>{1, 0}));
  EXPECT_FALSE(l.ui.fast.lsStates >> TEST_STICKY_SWITCH & 1);
}

// A function of the RT holds the value that the UI changes
TEST(RtOwned, TheRtWins)
{
  OwnedTest l;
  l.rt.afterStep = [&] { l.setTrim(42); };
  l.line.run(200);
  l.received.clear();
  ASSERT_TRUE(l.write(TRIM_1, 7));
  l.line.run(300);
  l.rt.afterStep = nullptr;
  EXPECT_EQ(l.reports(TRIM_1), (std::vector<int>{7, 42}));
  EXPECT_EQ(l.rt.out.trim, 42);
}

TEST(RtOwned, FailsafeValuesAtOnce)
{
  constexpr int TYPE_XJT_LITE = 14;
  RtLink l("basic");
  l.rt.calls.push_back({TestCall::MODULE_TYPE, 0, 0, TYPE_XJT_LITE, {}});
  l.images.calls = l.rt.calls;
  l.connectUi();
  l.images.set(FIELD_FAILSAFE_MODE, 0, 2);  // values of the channels
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  int frames = 0;
  l.rt.afterStep = [&] {
    // Start, length, type, number, flags
    const std::vector<uint8_t>& tx = l.rt.moduleTx[0];
    frames += tx.size() > 4 && tx[2] == 1 && tx[3] == 3 && tx[4] & 0x40;
  };
  const auto next = [&] {
    frames = 0;
    return l.line.runUntil(20000, [&] { return frames > 0; });
  };
  ASSERT_LT(next(), 20000u);
  ASSERT_GT(next(), 1000u);
  const OwnedValue v = {OWNED_FAILSAFE, 1, 300};
  ASSERT_TRUE(l.ui.ownedWrite(MODEL_A, &v, 1));
  EXPECT_LT(next(), 50u);
  // Other values do not cause it
  const OwnedValue trim = {OWNED_TRIM, 1, 3};
  ASSERT_TRUE(l.ui.ownedWrite(MODEL_A, &trim, 1));
  EXPECT_GT(next(), 1000u);
}

// ---- With a push

TEST(RtOwned, WritesAroundACommit)
{
  OwnedTest l;
  l.images.set(FIELD_MIX_WEIGHT, 3, 33);
  int value = 0;
  l.startPush(TARGET_MODEL, MODEL_A);
  l.line.runUntil(2000, [&] {
    if (l.ui.link.room() > 2 && l.write(TRIM_1, value + 1)) value++;
    return !l.ui.waiting();
  });
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  EXPECT_GT(value, 5);
  l.line.run(200);
  EXPECT_EQ(l.rt.out.trim, value);
  EXPECT_EQ(l.reports(TRIM_1).back(), value);
  l.expectSameImages();
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}

// The command resets the trims, the write comes after it
TEST(RtOwned, WriteAfterACommand)
{
  OwnedTest l;
  l.setTrim(42);
  l.line.run(200);
  l.block(TestCall::TASK_HOUSEKEEPING, 50);
  const uint8_t token =
      l.sendCmd(CmdTrimOp{CMD_TRIM_OP, 0, TRIM_OP_MOVE_TRIMS, 0});
  ASSERT_TRUE(l.write(TRIM_1, 7));
  l.line.run(500);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(l.rt.out.trim, 7);
}

// The RT changes the values between the check of the image and its use
TEST(RtOwned, ChangesDuringACommit)
{
  constexpr int SWITCH_1_DOWN = 3;
  OwnedTest l;
  l.images.set(FIELD_STICKY_OFF, 0, SWITCH_1_DOWN);
  EXPECT_NE(l.readImages().modelCrc, l.images.readImages().modelCrc);
  l.startPush(TARGET_MODEL, MODEL_A);
  l.line.runUntil(500, [&] {
    l.block(TestCall::TASK_HOUSEKEEPING, 2);
    return l.ui.link.idle();
  });
  l.setTrim(42);
  l.line.runUntil(500, [&] { return !l.ui.waiting(); });
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  l.expectSameImages();
  EXPECT_EQ(l.rt.out.trim, 42);
}

// The state of the switch in the image is another one
TEST(RtOwned, EditOfAStickySwitch)
{
  OwnedTest l;
  EXPECT_EQ(l.command(CmdStickyLs{CMD_STICKY_LS, 0, TEST_STICKY_SWITCH, 1}),
            STATUS_OK);
  l.images.set(FIELD_STICKY_OFF, 0, 3);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l.line.run(200);
  l.expectSameImages();
  EXPECT_EQ(l.reports(STICKY), std::vector<int>{1});
  EXPECT_TRUE(l.ui.fast.lsStates >> TEST_STICKY_SWITCH & 1);
}

TEST(RtOwned, ModelSwitch)
{
  OwnedTest l;
  l.ui.loopRuns = false;  // so rtNewer stays
  l.setTrim(42);
  l.line.run(200);
  l.received.clear();
  l.images.calls.push_back({TestCall::SET_TRIM, 0, 0, -17, {}});
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(500, [&] { return !l.rt.out.pulses; });
  l.setTrim(55);  // of the old model
  l.line.runUntil(500, [&] { return l.rt.out.pulses != 0; });
  // The model is active, the UI does not know it yet
  EXPECT_TRUE(l.all(MSG_SYNC_ACK).empty());
  l.setTrim(9, 1);
  l.line.run(200);
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  EXPECT_EQ(l.reports({OWNED_TRIM, 1}, MODEL_B), std::vector<int>{9});
  EXPECT_TRUE(l.reports(TRIM_1, MODEL_B).empty());
  // An old write
  ASSERT_TRUE(l.write(MODEL_A, {{OWNED_TRIM, 0, 5}}));
  l.readDump(MODEL_B);
  EXPECT_EQ(l.dump[TRIM_1].value, -17 & 0x7FF);
  EXPECT_FALSE(l.dump[TRIM_1].rtNewer);
  EXPECT_TRUE((l.dump[{OWNED_TRIM, 1}].rtNewer));
  EXPECT_EQ(l.newerCount(), 1);
}

TEST(RtOwned, LinkResetDuringAModelSwitch)
{
  OwnedTest l;
  l.setTrim(42);
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(500, [&] { return !l.rt.out.pulses; });
  ASSERT_FALSE(l.rt.out.pulses);
  l.ui.loopRuns = false;
  l.newSession();
  EXPECT_EQ(+l.ui.summary.modelId, MODEL_B);
  l.readDump(MODEL_B);
  EXPECT_EQ(l.dump[TRIM_1].value, 0);
  EXPECT_EQ(l.newerCount(), 0);
}

// ---- End of rtNewer

TEST(RtOwned, NewerUntilTheUiHasHandledIt)
{
  OwnedTest l;
  l.ui.loopRuns = false;
  l.setTrim(42);
  l.line.run(700);
  EXPECT_EQ(l.reports(TRIM_1), std::vector<int>{42});
  l.readDump();
  EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
  EXPECT_EQ(l.newerCount(), 1);
  l.ui.loopRuns = true;
  l.line.run(700);
  l.readDump();
  EXPECT_EQ(l.newerCount(), 0);
  EXPECT_EQ(l.dump[TRIM_1].value, 42);
}

// Only a heartbeat after the frame with the acknowledgement counts
TEST(RtOwned, BaselineOfTheHeartbeats)
{
  for (bool advances : {false, true}) {
    OwnedTest l;
    l.ui.loopRuns = false;
    l.line.run(100);
    int heartbeats = 0;
    // Only heartbeats carry acknowledgements. The first and the second have
    // different counters, the later ones only if it advances.
    l.line.lose = [&](Direction dir, uint8_t type) {
      if (dir == RT_TO_UI) return false;
      if (type != MSG_UI_HEARTBEAT) return true;
      if (l.reports(TRIM_1).empty()) return false;
      heartbeats++;
      l.ui.loopRuns = heartbeats == 1 || advances;
      return false;
    };
    l.setTrim(42);
    l.line.runUntil(1000, [&] { return heartbeats == 6; });
    ASSERT_EQ(heartbeats, 6);
    l.line.lose = nullptr;
    l.readDump();
    EXPECT_EQ(l.dump[TRIM_1].rtNewer, !advances);
  }
}

// The acknowledgement of the first 1 must not count for the second one
TEST(RtOwned, SameValueAgain)
{
  OwnedTest l;
  l.line.lose = [&](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  for (int value : {1, 2, 1}) {
    l.setTrim(value);
    l.line.run(SCAN_MS + 10);
  }
  l.line.lose = nullptr;
  EXPECT_EQ(l.reports(TRIM_1), (std::vector<int>{1, 2, 1}));
  l.ui.loopRuns = false;
  l.line.run(300);
  l.readDump();
  EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
  l.ui.loopRuns = true;
  l.line.run(700);
  l.readDump();
  EXPECT_EQ(l.newerCount(), 0);
}

// A change after the acknowledgement cancels the end
TEST(RtOwned, ChangeAfterTheAcknowledgement)
{
  OwnedTest l;
  l.ui.loopRuns = false;
  l.setTrim(1);
  l.line.run(300);
  l.line.lose = [&](Direction dir, uint8_t) { return dir == RT_TO_UI; };
  l.setTrim(2);
  l.line.run(SCAN_MS + 10);  // the UI does not get it
  l.ui.loopRuns = true;
  l.line.run(200);
  l.ui.loopRuns = false;
  l.line.lose = nullptr;
  l.restartUi();
  l.line.run(1000);
  l.readDump();
  EXPECT_EQ(l.dump[TRIM_1].value, 2);
  EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
}

// The UI has the first value, but not the second one
TEST(RtOwned, AcknowledgementOfAnOldValue)
{
  OwnedTest l;
  const auto popups = [&](int first, int n) {
    for (int i = first; i < first + n; i++)
      l.rt.calls.push_back({TestCall::POPUP, (uint8_t)i, 0, 0, {}});
    l.line.run(20);
  };
  // The window is full, so the first report waits in the queue. The second one
  // is sent only after the acknowledgement of the first one.
  l.line.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  popups(1, 4);
  l.setTrim(1);
  l.line.run(SCAN_MS + 10);
  popups(1, 3);
  l.setTrim(2);
  l.line.run(SCAN_MS + 10);
  EXPECT_TRUE(l.reports(TRIM_1).empty());
  l.line.lose = [&](Direction dir, uint8_t type) {
    return dir == RT_TO_UI && type == MSG_EV_OWNED &&
           !l.reports(TRIM_1).empty();
  };
  l.line.run(500);
  EXPECT_EQ(l.reports(TRIM_1), std::vector<int>{1});
  l.line.lose = nullptr;
  l.ui.loopRuns = false;
  l.newSession();
  l.readDump();
  EXPECT_EQ(l.dump[TRIM_1].value, 2);
  EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
}

TEST(RtOwned, NewBaselineForALaterReport)
{
  OwnedTest l;
  l.ui.loopRuns = false;
  l.setTrim(1);
  l.line.run(400);  // the first baseline is set
  // The UI runs on, but its heartbeats get lost
  l.line.lose = [](Direction, uint8_t type) {
    return type == MSG_UI_HEARTBEAT;
  };
  l.ui.loopRuns = true;
  l.line.run(50);
  l.ui.loopRuns = false;
  l.setTrim(2, 1);
  l.line.run(SCAN_MS + 50);
  EXPECT_EQ(l.reports({OWNED_TRIM, 1}), std::vector<int>{2});
  l.line.lose = nullptr;
  l.line.run(200);
  l.readDump();
  EXPECT_EQ(l.newerCount(), 2);
}

// It counts from 0 again, and its heartbeats can arrive before its HELLO
TEST(RtOwned, UiRestartsAfterTheAcknowledgement)
{
  OwnedTest l;
  l.ui.loopRuns = false;
  l.ui.setLoopCounter(100);
  l.setTrim(42);
  l.line.run(400);  // the baseline is set
  EXPECT_EQ(l.reports(TRIM_1), std::vector<int>{42});
  l.ui.setLoopCounter(0);
  int hellos = 0;
  int heartbeats = 0;
  l.line.lose = [&](Direction dir, uint8_t type) {
    if (dir != UI_TO_RT) return false;
    if (type == MSG_HELLO) return hellos++ == 0;
    heartbeats += type == MSG_UI_HEARTBEAT && hellos == 1;
    return false;
  };
  l.newSession();
  EXPECT_GT(hellos, 1);
  EXPECT_GT(heartbeats, 0);
  l.line.lose = nullptr;
  l.readDump();
  EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
}

// The UI ends before it has the changes, and then starts with its file
TEST(RtOwned, ChangesWithoutTheUi)
{
  OwnedTest l;
  ASSERT_TRUE(l.write(TRIM_1, 0));
  l.line.run(300);
  l.line.lose = [](Direction, uint8_t) { return true; };
  for (int value : {1, 0}) {
    l.setTrim(value);  // back to the value in the file
    l.line.run(SCAN_MS + 10);
  }
  l.setTrim(8, 1);
  l.line.run(3000);
  l.line.lose = nullptr;
  l.newSession();
  l.readDump();
  EXPECT_EQ(l.dump[TRIM_1].value, 0);
  EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
  EXPECT_EQ((l.dump[{OWNED_TRIM, 1}].value), 8);
  // The dump is the report
  l.line.run(700);
  l.readDump();
  EXPECT_EQ(l.newerCount(), 0);
}

// Also if the next session begins before the comparison
TEST(RtOwned, ChangeDirectlyBeforeALinkReset)
{
  OwnedTest l;
  l.ui.loopRuns = false;
  for (int wait : {0, 60, 105}) {
    l.setTrim(10 + wait);
    l.line.run(wait);
    l.newSession();
    l.readDump();
    EXPECT_EQ(l.dump[TRIM_1].value, 10 + wait);
    EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
    EXPECT_EQ(l.newerCount(), 1);
  }
}

// ---- Dump

TEST(RtOwned, SecondRequestDuringADump)
{
  OwnedTest l;
  ASSERT_TRUE(l.requestDump());
  l.line.runUntil(500, [&] { return l.all(MSG_OWNED_DUMP).size() == 2; });
  ASSERT_TRUE(l.requestDump());
  l.line.run(1200);
  EXPECT_TRUE(l.ui.dumpComplete);
  EXPECT_EQ(l.all(MSG_OWNED_DUMP).size(), (size_t)DUMP_PARTS);
}

TEST(RtOwned, ThreeRequestsInASecond)
{
  OwnedTest l;
  for (int i = 0; i < 2; i++) l.readDump();
  ASSERT_TRUE(l.requestDump());
  l.line.run(500);
  EXPECT_FALSE(l.ui.dumpComplete);
  EXPECT_EQ(l.all(MSG_OWNED_DUMP).size(), 2u * DUMP_PARTS);
  l.line.run(600);
  l.readDump();
}

TEST(RtOwned, LinkResetDuringADump)
{
  OwnedTest l;
  for (int parts : {1, 3}) {
    l.received.clear();
    ASSERT_TRUE(l.requestDump());
    l.line.runUntil(500,
                    [&] { return (int)l.all(MSG_OWNED_DUMP).size() == parts; });
    l.newSession();
    EXPECT_TRUE(l.all(MSG_OWNED_DUMP).empty());
    EXPECT_EQ(l.all(MSG_STATE_SUMMARY).size(), 1u);
    l.readDump();
    l.line.run(500);
  }
}

// A part waits in the queue because the window is full
TEST(RtOwned, LinkResetWithAPartInTheQueue)
{
  OwnedTest l;
  ASSERT_TRUE(l.requestDump());
  l.line.runUntil(500, [&] { return !l.all(MSG_OWNED_DUMP).empty(); });
  l.line.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  l.line.run(100);
  EXPECT_LT(l.all(MSG_OWNED_DUMP).size(), (size_t)DUMP_PARTS);
  l.line.lose = nullptr;
  l.newSession();
  EXPECT_TRUE(l.all(MSG_OWNED_DUMP).empty());
  l.readDump();
}

// The values of the new model must not follow under the number of the old one
TEST(RtOwned, ModelSwitchDuringADump)
{
  OwnedTest l;
  ASSERT_TRUE(l.requestDump());
  l.startPush(TARGET_MODEL, MODEL_B);
  // The dump stops at a full window, the push does not
  l.line.lose = [](Direction dir, uint8_t type) {
    return dir == RT_TO_UI && type == MSG_OWNED_DUMP;
  };
  l.line.runUntil(500, [&] { return !l.rt.out.pulses; });
  ASSERT_FALSE(l.rt.out.pulses);
  l.line.runUntil(500, [&] { return l.rt.out.pulses; });
  ASSERT_TRUE(l.rt.out.pulses);
  l.line.lose = nullptr;
  l.line.run(500);
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
  const size_t parts = l.all(MSG_OWNED_DUMP).size();
  EXPECT_GT(parts, 0u);
  EXPECT_LT(parts, (size_t)DUMP_PARTS);
  EXPECT_FALSE(l.ui.dumpComplete);
  l.readDump(MODEL_B);
}

TEST(RtOwned, DumpAndModelSwitch)
{
  OwnedTest l;
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(500, [&] { return l.ui.link.room() > 4; });
  ASSERT_TRUE(l.requestDump());
  l.line.run(1500);
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  // Every part names its own model
  l.readDump(MODEL_B);
}

TEST(RtOwned, WhileARequestWaitsForTheKeys)
{
  OwnedTest l;
  const uint8_t token = l.request(OP_PASSTHROUGH, 1);
  l.line.run(100);
  l.readDump();
  EXPECT_EQ(l.result(token), -1);
  l.pressKeys();
  l.line.run(OPENING_MS + 100);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}

TEST(RtOwned, WithoutAModel)
{
  for (bool sameBuild : {true, false}) {
    RtLink l;
    l.ui.cfg.buildId[0] ^= !sameBuild;
    l.connect(sameBuild);
    l.rt.calls.push_back({TestCall::SET_TRIM, 0, 0, 42, {}});
    l.line.run(500);
    ASSERT_TRUE(l.ui.request(MSG_OWNED_DUMP_REQ, nullptr, 0));
    l.line.run(200);
    EXPECT_TRUE(l.ui.dumpComplete);
    EXPECT_EQ(l.ui.dumpModelId, 0u);
    EXPECT_EQ(l.ui.dumpCount, 0);
    const auto parts = l.all(MSG_OWNED_DUMP);
    ASSERT_EQ(parts.size(), 1u);
    EXPECT_EQ(RtLink::as<OwnedDump>(parts[0]).last, 1);
    EXPECT_TRUE(l.all(MSG_EV_OWNED).empty());
  }
}

// Before an update of the RT
TEST(RtOwned, DumpForAnotherBuild)
{
  OwnedTest l;
  l.ui.cfg.buildId[0] ^= 1;
  l.newSession();
  l.setTrim(42);
  l.line.run(200);
  EXPECT_TRUE(l.all(MSG_EV_OWNED).empty());
  l.readDump();
  EXPECT_EQ(l.dump[TRIM_1].value, 42);
  EXPECT_TRUE(l.dump[TRIM_1].rtNewer);
}
