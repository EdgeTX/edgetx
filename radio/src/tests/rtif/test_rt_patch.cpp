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

// Changes that the RT makes in the images: the messages about them, new
// sensors, and what they do to a push

#include "rt_link.h"

using namespace rtif;

constexpr uint32_t MODEL_A = 0xA0001, MODEL_B = 0xB0002;
constexpr int ALL_SENSORS = 99;
constexpr int MAX_EXTENTS = 16;

struct PatchTest : RtLink {
  struct Patch {
    EvConfigPatch head;
    std::vector<uint8_t> data;
  };

  explicit PatchTest(uint32_t modelId = 0) : RtLink("basic")
  {
    connectUi();
    if (!modelId) return;
    EXPECT_EQ(push(TARGET_MODEL, modelId), SYNC_OK);
    line.run(300);
    received.clear();
  }

  void patch(uint8_t target, int32_t offset, uint8_t len)
  {
    rt.calls.push_back({TestCall::PATCH, target, len, offset, {}});
  }

  void block(uint8_t task, int ms)
  {
    rt.calls.push_back({TestCall::BLOCK_TASK, task, 0, ms, {}});
  }

  void discover(uint8_t first, int count)
  {
    rt.calls.push_back({TestCall::DISCOVER, first, 0, count, {}});
  }

  void freeSensors()
  {
    for (RtProcess* p : {&rt, &images})
      p->calls.push_back({TestCall::NO_SENSORS, 0, 0, 0, {}});
  }

  std::vector<Patch> patches() const
  {
    std::vector<Patch> result;
    for (const Received& r : all(MSG_EV_CONFIG_PATCH)) {
      Patch p = {as<EvConfigPatch>(r), {}};
      const uint8_t* data = r.msg.payload + sizeof(p.head);
      p.data.assign(data, data + p.head.len);
      result.push_back(p);
    }
    return result;
  }

  // Of all patches
  int bytes(uint8_t target) const
  {
    int n = 0;
    for (const Patch& p : patches())
      if (p.head.target == target) n += p.head.len;
    return n;
  }

  // Applies the patches to the images of the UI
  void apply()
  {
    for (const Patch& p : patches())
      for (size_t i = 0; i < p.data.size(); i++)
        images.calls.push_back({TestCall::SET_BYTE,
                                p.head.target,
                                p.data[i],
                                (int32_t)(p.head.offset + i),
                                {}});
  }

  void newSession(uint32_t ms = 1500)
  {
    received.clear();
    ui.cfg.bootId++;
    ui.start(line.now);
    line.run(ms);
    EXPECT_EQ(all(MSG_STATE_SUMMARY).size(), 1u);
  }
};

TEST(RtPatch, MessageOfOneChange)
{
  for (uint8_t target : {TARGET_RADIO, TARGET_MODEL}) {
    PatchTest l(MODEL_A);
    const uint16_t before = l.ui.patchSeqSeen;
    l.patch(target, 300, 20);
    l.line.run(100);
    const auto patches = l.patches();
    ASSERT_EQ(patches.size(), 1u);
    const EvConfigPatch& head = patches[0].head;
    EXPECT_EQ(head.target, target);
    EXPECT_EQ(+head.modelId, MODEL_A);
    EXPECT_EQ(+head.patchSeq, before + 1);
    EXPECT_EQ(+head.offset, 300);
    EXPECT_EQ(head.len, 20);
    const RtProcess::Images& images = l.readImages();
    const auto& image = target == TARGET_MODEL ? images.model : images.radio;
    EXPECT_TRUE(std::equal(patches[0].data.begin(), patches[0].data.end(),
                           image.begin() + 300));
  }
}

// Only the last message has the new number
TEST(RtPatch, SeveralMessages)
{
  PatchTest l;
  l.patch(TARGET_RADIO, 0, 1);
  l.line.run(100);
  l.received.clear();
  l.patch(TARGET_MODEL, 100, 250);
  l.patch(TARGET_MODEL, 350, 250);  // joins the first
  l.patch(TARGET_MODEL, 1000, 10);
  l.line.run(200);
  const auto patches = l.patches();
  // The part of the radio settings is sent again
  ASSERT_EQ(patches.size(), 5u);
  EXPECT_EQ(l.bytes(TARGET_MODEL), 510);
  EXPECT_EQ(l.bytes(TARGET_RADIO), 1);
  for (size_t i = 0; i < 5; i++)
    EXPECT_EQ(+patches[i].head.patchSeq, i < 4 ? 1 : 4);
}

TEST(RtPatch, PartsThatTouch)
{
  static constexpr struct {
    int offset, len, total;  // after 100 to 119 and 200 to 219
  } CASES[] = {
      {110, 5, 40}, {119, 2, 41}, {120, 10, 50},  {90, 10, 50},   {121, 10, 50},
      {89, 10, 50}, {90, 40, 60}, {120, 80, 120}, {90, 150, 150},
  };
  for (const auto& c : CASES) {
    PatchTest l;
    l.patch(TARGET_MODEL, 100, 20);
    l.patch(TARGET_MODEL, 200, 20);
    l.patch(TARGET_RADIO, 100, 200);
    l.patch(TARGET_MODEL, c.offset, c.len);
    l.line.run(200);
    EXPECT_EQ(l.bytes(TARGET_MODEL), c.total) << c.offset << ", " << c.len;
    EXPECT_EQ(l.bytes(TARGET_RADIO), 200);
  }
}

TEST(RtPatch, TooManyParts)
{
  enum { BOTH, LAST_RADIO, ONLY_MODEL };
  for (int content : {BOTH, LAST_RADIO, ONLY_MODEL}) {
    for (int count : {MAX_EXTENTS, MAX_EXTENTS + 1}) {
      PatchTest l;
      const auto isRadio = [&](int i) {
        return content == BOTH ? i == 3
                               : content == LAST_RADIO && i == MAX_EXTENTS;
      };
      int radioBytes = 0;
      for (int i = 0; i < count; i++) {
        l.patch(isRadio(i) ? TARGET_RADIO : TARGET_MODEL, 50 * i, 1);
        radioBytes += isRadio(i);
      }
      l.line.run(1500);
      const bool collapsed = count > MAX_EXTENTS;
      EXPECT_EQ(l.bytes(TARGET_MODEL),
                collapsed ? STEP_MODEL_SIZE : count - radioBytes);
      EXPECT_EQ(l.bytes(TARGET_RADIO),
                collapsed && radioBytes ? STEP_RADIO_SIZE : radioBytes);
      EXPECT_EQ(l.ui.patchSeqSeen, count);
      EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
    }
  }
}

// ---- With a push

TEST(RtPatch, PushOfAKindDeletesItsPart)
{
  PatchTest l;
  l.patch(TARGET_RADIO, 30, 3);
  l.patch(TARGET_MODEL, 100, 5);
  l.line.run(100);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.newSession();
  EXPECT_EQ(l.bytes(TARGET_RADIO), 3);
  EXPECT_EQ(l.bytes(TARGET_MODEL), 0);
  // The change of a push does not repeat a message
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  l.newSession();
  EXPECT_TRUE(l.patches().empty());
}

// The bytes do not matter, also if they are those of the pushed image
TEST(RtPatch, DuringACommit)
{
  PatchTest l;
  l.images.set(FIELD_MIX_WEIGHT, 3, 33);
  l.startPush(TARGET_MODEL);
  // Valid, but housekeeping has not made it active yet
  l.line.runUntil(500, [&] {
    l.block(TestCall::TASK_HOUSEKEEPING, 2);
    return l.ui.link.idle();
  });
  l.patch(TARGET_MODEL, 100, 5);
  l.line.runUntil(500, [&] { return !l.ui.waiting(); });
  EXPECT_EQ(l.lastAck(0), SYNC_STALE);
  l.line.run(50);
  EXPECT_EQ(l.patches().size(), 1u);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.expectSameImages();
  l.patch(TARGET_MODEL, 100, 5);
  l.line.run(50);
  EXPECT_EQ(l.patches().size(), 2u);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
}

// The commit comes after the first message of a long list
TEST(RtPatch, CommitDuringTheMessages)
{
  PatchTest l;
  l.images.set(FIELD_MIX_WEIGHT, 3, 33);
  l.startPush(TARGET_MODEL);
  for (int i = 0; i <= MAX_EXTENTS; i++) l.patch(TARGET_MODEL, 50 * i, 1);
  l.line.runUntil(2000, [&] { return !l.ui.waiting(); });
  EXPECT_EQ(l.lastAck(0), SYNC_STALE);
  l.line.run(1000);
  EXPECT_EQ(l.bytes(TARGET_MODEL), STEP_MODEL_SIZE);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
}

TEST(RtPatch, WithAModelSwitch)
{
  PatchTest l(MODEL_A);
  // Not sent yet when the model changes
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(500, [&] { return !l.rt.out.pulses; });
  l.block(TestCall::TASK_LINK, 250);
  l.patch(TARGET_MODEL, 100, 5);
  l.line.run(600);
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  auto patches = l.patches();
  ASSERT_EQ(patches.size(), 1u);
  EXPECT_EQ(patches[0].head.len, 0);
  EXPECT_EQ(patches[0].head.target, TARGET_MODEL);
  EXPECT_EQ(+patches[0].head.modelId, MODEL_B);
  EXPECT_EQ(+patches[0].head.patchSeq, 1);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_B), SYNC_OK);

  // During the messages: they keep the number of their model
  for (int i = 0; i <= MAX_EXTENTS; i++) l.patch(TARGET_MODEL, 50 * i, 1);
  l.received.clear();
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l.line.run(1000);
  patches = l.patches();
  EXPECT_EQ(l.bytes(TARGET_MODEL), STEP_MODEL_SIZE);
  for (const auto& p : patches) EXPECT_EQ(+p.head.modelId, MODEL_B);
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
}

// ---- Sessions

TEST(RtPatch, LinkResetDuringTheMessages)
{
  PatchTest l;
  for (int i = 0; i <= MAX_EXTENTS; i++) l.patch(TARGET_MODEL, 50 * i, 1);
  l.line.runUntil(1000, [&] { return l.patches().size() == 5; });
  l.newSession(2500);
  EXPECT_EQ(l.bytes(TARGET_MODEL), STEP_MODEL_SIZE);
  const auto patches = l.patches();
  uint32_t offset = 0;
  for (const auto& p : patches) {
    EXPECT_EQ(+p.head.offset, offset);
    offset += p.head.len;
    EXPECT_EQ(+p.head.patchSeq, offset < STEP_MODEL_SIZE ? 0 : 17);
  }
  EXPECT_LE(l.all(MSG_EV_CONFIG_PATCH).back().ms,
            l.all(MSG_STATE_SUMMARY)[0].ms);
  EXPECT_EQ(+l.ui.summary.patchSeq, 17);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
}

// The push gets STALE, then the RT is a new one that knows no change
TEST(RtPatch, NewStartOfTheRt)
{
  PatchTest l;
  l.ui.patchSeqSeen = 7;  // of the RT before
  l.newSession();
  EXPECT_EQ(l.ui.patchSeqSeen, 0);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
}

TEST(RtPatch, WhileTheUiIsAway)
{
  PatchTest l;
  l.line.lose = [](Direction, uint8_t) { return true; };
  l.line.run(3000);
  l.patch(TARGET_RADIO, 50, 4);
  l.line.run(3000);
  l.line.lose = nullptr;
  l.newSession();
  EXPECT_EQ(l.bytes(TARGET_RADIO), 4);
  l.newSession();  // the UI has not pushed its image yet
  EXPECT_EQ(l.bytes(TARGET_RADIO), 4);
}

// ---- Sensors

// In the patches of the model, with the label that they have got on the RT
static void expectSensors(const PatchTest& l, int first, int count,
                          uint32_t modelId)
{
  std::string data;
  for (const PatchTest::Patch& p : l.patches()) {
    if (p.head.target != TARGET_MODEL || p.data.empty()) continue;
    EXPECT_EQ(+p.head.modelId, modelId);
    data.append(p.data.begin(), p.data.end());
  }
  std::vector<int> sensors, expected;
  for (int i = 0; i < ALL_SENSORS; i++) {
    const int id = 0x5100 + i;
    char slot[9];  // ID, instance, label, number of the subtype
    snprintf(slot, sizeof(slot), "%c%c%c%04X%c", id & 0xFF, id >> 8, 2, id, 1);
    if (data.find(std::string(slot, 8)) != std::string::npos)
      sensors.push_back(i);
  }
  for (int i = 0; i < count; i++) expected.push_back(first + i);
  EXPECT_EQ(sensors, expected);
}

TEST(RtPatch, ManySensorsAtOnce)
{
  constexpr int SENSOR_SIZE = 14;
  for (int count : {18, ALL_SENSORS}) {
    PatchTest l(MODEL_A);
    l.freeSensors();
    l.line.run(50);
    l.discover(0, count);
    l.line.run(1000);
    expectSensors(l, 0, count, MODEL_A);
    EXPECT_EQ(l.bytes(TARGET_MODEL), count * SENSOR_SIZE);
    // The UI takes over all of them
    l.apply();
    l.expectSameImages();
    EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
    l.expectSameImages();
    EXPECT_EQ(l.ui.link.counters().resets, 0u);
  }
}

TEST(RtPatch, SensorsUntilThePush)
{
  PatchTest l(MODEL_A);
  l.freeSensors();
  l.discover(0, 2);
  l.line.run(100);
  expectSensors(l, 0, 2, MODEL_A);
  l.newSession();
  expectSensors(l, 0, 2, MODEL_A);
  l.apply();
  EXPECT_EQ(l.push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l.newSession();
  expectSensors(l, 0, 0, MODEL_A);
  // Another change of the model does not repeat them
  l.discover(2, 1);
  l.patch(TARGET_MODEL, 100, 1);
  l.line.run(100);
  expectSensors(l, 2, 1, MODEL_A);
}

TEST(RtPatch, SensorOfTheOldModel)
{
  PatchTest l(MODEL_A);
  l.freeSensors();
  l.line.run(20);
  l.startPush(TARGET_MODEL, MODEL_B);
  l.line.runUntil(500, [&] { return !l.rt.out.pulses; });
  l.block(TestCall::TASK_LINK, 250);
  l.discover(0, 3);
  l.line.run(600);
  EXPECT_EQ(l.lastAck(0), SYNC_OK);
  expectSensors(l, 0, 0, MODEL_A);
  EXPECT_EQ(l.bytes(TARGET_MODEL), 0);
}

// ---- Calibration

TEST(RtPatch, OnlyAStoredCalibration)
{
  for (bool store : {false, true}) {
    PatchTest l;
    const auto step = [&](uint8_t s) {
      EXPECT_EQ(l.command(CMD_CALIB, s), STATUS_OK);
      l.line.run(200);
    };
    step(CALIB_STEP_MIDPOINT);
    step(CALIB_STEP_MOVE_STICKS);
    for (int raw : {100, 3900}) {
      for (int i = 0; i < 4; i++) l.rt.in.analogs[i] = raw;
      l.line.run(300);
    }
    step(store ? CALIB_STEP_STORE : CALIB_STEP_START);
    EXPECT_EQ(l.patches().empty(), !store);
    EXPECT_EQ(l.bytes(TARGET_MODEL), 0);
    // It stays with a push of the model
    EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
    l.newSession();
    EXPECT_EQ(l.patches().empty(), !store);
    l.apply();
    l.expectSameImages();
    EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
    l.expectSameImages();
  }
}

// ---- Together with a request that waits for the keys

TEST(RtPatch, DuringAConfirmation)
{
  PatchTest l;
  uint8_t token = l.sendCmd(CmdReboot{CMD_REBOOT, 0, REBOOT_NORMAL});
  for (int i = 0; i <= MAX_EXTENTS; i++) l.patch(TARGET_MODEL, 50 * i, 1);
  l.line.run(50);
  EXPECT_EQ(l.command(Cmd{CMD_CONFIRM_CANCEL, 0}), STATUS_OK);
  l.line.run(1500);
  EXPECT_EQ(l.result(token), STATUS_CANCELLED);

  token = l.sendCmd(CmdReboot{CMD_REBOOT, 0, REBOOT_NORMAL});
  l.patch(TARGET_MODEL, 0, 1);
  l.line.run(1500);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  EXPECT_EQ(l.result(token), -1);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.runUntil(2000, [&] { return l.result(token) >= 0; });
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}
