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

#include <gtest/gtest.h>

#include <algorithm>
#include <map>

#include "messages.h"

using namespace rtif;

enum { UP_TO_UI = 1, DOWN_TO_RT = 2, BOTH = 3 };

// The expected rules, written independently of the table in the code
struct Row {
  uint8_t type;
  uint8_t ch;
  int dir;
  bool frozen;
  bool loader;
  size_t min;
  size_t max;
  std::vector<Bytes> valid;  // includes messages of the lengths min and max
};

static Bytes owned(uint8_t field, uint8_t idx = 0xFF)
{
  return {field, idx, 0xFF, 0xFF, 0xFF, 0xFF};
}

static Bytes ownedDump(uint8_t n, const Bytes& entries)
{
  return Bytes{1, 2, 3, 4, 0, 1, n} + entries;
}

static Bytes ownedList(uint8_t n, const Bytes& entries)
{
  return Bytes{1, 2, 3, 4, n} + entries;
}

static Bytes inputs(uint8_t n, uint64_t switches)
{
  StInputsTail tail = {switches, 0xFFFFFFFF, 0xFFFFFFFF};
  return Bytes{n} + Bytes(4 * n, 0xFF) + bytesOf(tail);
}

static Bytes fast(uint8_t flightMode)
{
  return Bytes{0xFF, flightMode} + Bytes(98, 0xFF);
}

static Bytes moduleStatus(uint8_t protocol, uint8_t mode, uint8_t lastOfName)
{
  return Bytes{protocol, mode} + Bytes(19, 0xFF) + Bytes{lastOfName};
}

static Bytes slow(const Bytes& module0, const Bytes& module1, uint8_t trainer)
{
  return Bytes{0xFF} + module0 + module1 + Bytes{0xFF, trainer, 0xFF};
}

static Bytes telem(uint8_t idx, uint8_t kind, const Bytes& tail = {})
{
  TelemItem item = {idx, kind, -1, -1, -1, -1};
  return bytesOf(item) + tail;
}

static Bytes patch(uint8_t target, uint8_t len)
{
  EvConfigPatch p = {target, 1, 2, 0xFFFF, len};
  return bytesOf(p) + Bytes(len, 0xAA);
}

static Bytes sensorCreated(uint8_t idx)
{
  EvSensorCreated e = {1, idx, 0xFF, 0xFFFF, 0xFF, 0xFF, 0xFF, 0xFF};
  return bytesOf(e);
}

static Bytes syncBegin(uint8_t target)
{
  SyncBegin s = {1, target, 2, 3, 0xFFFF, 4};
  return bytesOf(s);
}

static Bytes syncAck(uint8_t result)
{
  SyncAck s = {1, result, 2, 3};
  return bytesOf(s);
}

static const std::vector<Row>& rows()
{
  static const std::vector<Row> table = {
      {0x02, 0, BOTH, true, true, 0, 0, {{}}},
      {0x03, 0, BOTH, false, false, 4, 4, {Bytes(4, 0xFF)}},
      {0x04, 0, BOTH, false, false, 4, 4, {Bytes(4, 0xFF)}},
      {0x05, 0, UP_TO_UI, true, false, 5, 5, {Bytes(5, 0), Bytes(5, 1)}},
      {0x06, 2, UP_TO_UI, false, false, 15, 15, {Bytes(15, 0xFF)}},
      {0x10, 1, UP_TO_UI, false, false, 100, 100, {fast(0), fast(8)}},
      {0x11,
       1,
       UP_TO_UI,
       false,
       false,
       17,
       97,
       {inputs(0, 0), inputs(20, 0xAAAAAAAAAAAAAAAA),
        inputs(3, 0x5555555555555555)}},
      {0x12, 1, UP_TO_UI, false, false, 27, 27, {Bytes(27, 0xFF)}},
      {0x13,
       1,
       UP_TO_UI,
       false,
       false,
       15,
       240,
       {telem(0, 0), repeat(telem(98, 0), 16), telem(1, 1, {0}),
        telem(1, 1, Bytes{8} + Bytes(16, 0xFF)), telem(1, 2, Bytes(8, 0xFF)),
        telem(1, 3, Bytes(7, 0xFF)), telem(1, 4, {0}),
        telem(1, 4, Bytes{16} + Bytes(16, 'x')) + telem(2, 1, {1, 0, 0})}},
      {0x14,
       1,
       UP_TO_UI,
       false,
       false,
       48,
       48,
       {slow(moduleStatus(0, 0, 0), moduleStatus(12, 10, 0), 0),
        slow(moduleStatus(12, 10, 0), moduleStatus(0, 0, 0), 3)}},
      {0x15,
       1,
       UP_TO_UI,
       false,
       false,
       1,
       161,
       {{0},
        Bytes{1} + Bytes(64, 0xFF),
        Bytes{2} + Bytes(64, 0xFF),
        Bytes{3} + Bytes(128, 0xFF),
        Bytes{4} + Bytes(32, 0xFF),
        Bytes{5} + Bytes(96, 0xFF),
        Bytes{6} + Bytes(96, 0xFF),
        Bytes{7} + Bytes(160, 0xFF)}},
      {0x16, 1, UP_TO_UI, false, false, 2, 129, {Bytes(2, 1), Bytes(129, 1)}},
      {0x30,
       1,
       DOWN_TO_RT,
       false,
       false,
       2,
       128,
       {{0, 0},
        Bytes{0xFF, 1} + repeat(Bytes{0xFF, 6} + Bytes(12, 0xFF), 9),
        {0, 1, 0, 1, 2, 3},
        {5, 0, 0, 0, 0, 2, 1, 2, 3, 4}}},
      {0x31,
       1,
       DOWN_TO_RT,
       true,
       false,
       6,
       6,
       {{0, 0, 0, 0, 0, 0}, {1, 3, 0xFF, 0xFF, 0xFF, 0xFF}}},
      {0x32, 1, DOWN_TO_RT, false, false, 0, 0, {{}}},
      {0x40, 2, UP_TO_UI, false, false, 1, 1, {{0}, {56}}},
      {0x41,
       2,
       UP_TO_UI,
       false,
       false,
       3,
       11,
       {{0, 0xFF, 0xFF, 'x'},
        Bytes{0, 0xFF, 0xFF} + Bytes(8, 'x'),
        Bytes{1} + Bytes(7, 0xFF),
        Bytes{2} + Bytes(4, 0xFF),
        {3, 2, 0xFF, 0xFF},
        {3, 4, 0, 0},
        {4, 0xFF, 0xFF},
        {5, 0, 0xFF, 0xFF, 0xFF, 0xFF},
        {5, 2, 0, 0, 0, 0}}},
      {0x42, 2, UP_TO_UI, false, false, 1, 1, {{0}, {0xFF}}},
      {0x43, 2, UP_TO_UI, false, false, 1, 1, {{0}, {0xFF}}},
      {0x44, 2, UP_TO_UI, true, false, 2, 2, {{1, 0}, {5, 0xFF}}},
      {0x45, 2, UP_TO_UI, true, false, 2, 2, {{1, 0}, {5, 5}}},
      {0x46, 2, UP_TO_UI, false, false, 1, 1, {{0}, {7}}},
      {0x47,
       2,
       UP_TO_UI,
       false,
       false,
       5,
       239,
       {ownedList(0, {}), ownedList(39, repeat(owned(4), 39)),
        ownedList(1, owned(1))}},
      {0x48,
       2,
       UP_TO_UI,
       false,
       false,
       10,
       202,
       {patch(0, 0), patch(1, 192), patch(1, 1)}},
      {0x49,
       2,
       UP_TO_UI,
       false,
       false,
       12,
       12,
       {sensorCreated(0), sensorCreated(98)}},
      {0x4A, 2, UP_TO_UI, false, false, 1, 1, {{0}, {1}}},
      {0x4B,
       2,
       UP_TO_UI,
       false,
       false,
       2,
       127,
       {{0, 0xFF}, {1, 90}, Bytes{1} + Bytes(126, 0xFF)}},
      {0x60,
       2,
       DOWN_TO_RT,
       true,
       false,
       2,
       3,
       {{1, 0xFF, 0}, {1, 0xFF, 1}, {2, 0xFF}}},
      {0x60,
       2,
       DOWN_TO_RT,
       false,
       false,
       2,
       13,
       {{0x10, 0xFF, 0, 0, 0, 0, 0, 0},
        {0x10, 0xFF, 1, 2, 0xFF, 0xFF, 0xFF, 0xFF},
        {0x11, 0xFF},
        {0x12, 0xFF, 4},
        {0x13, 0xFF, 1, 98},
        {0x14, 0xFF, 1},
        Bytes{0x15, 0xFF, 98} + Bytes(10, 0xFF),
        {0x16, 0xFF, 63, 1},
        {0x17, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 1},
        {0x18, 0xFF, 1, 10},
        {0x19, 0xFF, 3, 31},
        {0x1A, 0xFF},
        {0x1B, 0xFF, 1},
        {0x1C, 0xFF, 1},
        {0x1D, 0xFF, 3},
        {0x1E, 0xFF, 1},
        {0x1F, 0xFF, 1},
        {0x20, 0xFF, 15}}},
      {0x61, 2, UP_TO_UI, true, false, 2, 2, {{0xFF, 0}, {0xFF, 5}}},
      {0x62,
       2,
       DOWN_TO_RT,
       false,
       false,
       5,
       101,
       {ownedList(0, {}), ownedList(16, repeat(owned(4), 16)),
        ownedList(1, owned(1))}},
      {0x63, 2, DOWN_TO_RT, true, false, 0, 0, {{}}},
      {0x64,
       2,
       UP_TO_UI,
       true,
       false,
       7,
       235,
       {ownedDump(0, {}), ownedDump(38, repeat(owned(4), 38)),
        ownedDump(2, owned(0x81) + owned(0x84))}},
      {0x90, 2, DOWN_TO_RT, false, false, 15, 15, {syncBegin(0), syncBegin(1)}},
      {0x91,
       2,
       DOWN_TO_RT,
       false,
       false,
       5,
       228,
       {Bytes(5, 0xFF), Bytes(228, 0xFF)}},
      {0x92, 2, DOWN_TO_RT, false, false, 2, 2, {Bytes(2, 0xFF)}},
      {0x93, 2, UP_TO_UI, false, false, 9, 9, {syncAck(0), syncAck(3)}},
      {0xB0, 2, DOWN_TO_RT, false, false, 2, 65, {Bytes(2, 1), Bytes(65, 1)}},
      {0xB1, 2, DOWN_TO_RT, false, false, 6, 6, {Bytes(6, 0xFF)}},
      {0xB2, 2, BOTH, false, false, 1, 240, {Bytes(1, 0), Bytes(240, 0xFF)}},
      {0xB3, 2, DOWN_TO_RT, false, false, 0, 0, {{}}},
      {0xC0, 2, DOWN_TO_RT, true, true, 8, 8, {Bytes(8, 0xFF)}},
      {0xC1,
       2,
       DOWN_TO_RT,
       true,
       true,
       5,
       228,
       {Bytes(5, 0xFF), Bytes(228, 0xFF)}},
      {0xC2, 2, DOWN_TO_RT, true, true, 0, 0, {{}}},
      {0xC3, 2, UP_TO_UI, true, false, 1, 1, {{0}, {7}}},
  };
  return table;
}

static bool check(Role me, bool frozenOnly, uint8_t ch, uint8_t type,
                  const Bytes& payload)
{
  // A copy of the exact size, so that ASan finds every read past the end
  const Bytes exact(payload.begin(), payload.end());
  return checkMsg(me, frozenOnly, ch,
                  {type, exact.data(), (uint8_t)exact.size()});
}

static bool toUi(uint8_t type, const Bytes& p, uint8_t ch = CH_REL)
{
  return check(UI, false, ch, type, p);
}

static bool toRt(uint8_t type, const Bytes& p, uint8_t ch = CH_REL)
{
  return check(RT, false, ch, type, p);
}

TEST(RtifProto, everyRow)
{
  for (const Row& r : rows()) {
    SCOPED_TRACE(testing::Message() << "type " << (int)r.type);
    size_t min = MAX_PAYLOAD, max = 0;
    for (const Bytes& p : r.valid) {
      min = std::min(min, p.size());
      max = std::max(max, p.size());
      for (Role me : {UI, RT, RT_BOOT}) {
        for (bool frozenOnly : {false, true}) {
          for (uint8_t ch = 0; ch < 4; ch++) {
            const bool expected =
                ch == r.ch && (r.dir & (me == UI ? UP_TO_UI : DOWN_TO_RT)) &&
                (r.frozen || !frozenOnly) && (r.loader || me != RT_BOOT);
            EXPECT_EQ(check(me, frozenOnly, ch, r.type, p), expected)
                << "me " << (int)me << " frozenOnly " << frozenOnly << " ch "
                << (int)ch << " len " << p.size();
          }
        }
      }
    }
    EXPECT_EQ(min, r.min);
    EXPECT_EQ(max, r.max);

    const Role me = (r.dir & UP_TO_UI) ? UI : RT;
    for (const Bytes& p : r.valid) {
      // Only messages that end with free bytes have more than one length here
      const bool freeLength = r.type == 0x16 || r.type == 0x4B ||
                              r.type == 0x91 || r.type == 0xB0 ||
                              r.type == 0xB2 || r.type == 0xC1 ||
                              (r.type == 0x41 && p[0] == PLAY_FILE);
      if (!p.empty() && (!freeLength || p.size() == r.min)) {
        EXPECT_FALSE(
            check(me, false, r.ch, r.type, Bytes(p.begin(), p.end() - 1)))
            << "one byte short of " << p.size();
      }
      if (p.size() < 0xFF && (!freeLength || p.size() == r.max)) {
        EXPECT_FALSE(check(me, false, r.ch, r.type, p + Bytes{0}))
            << "one byte more than " << p.size();
      }
    }
  }
}

TEST(RtifProto, unknownTypes)
{
  for (int type = 0; type < 256; type++) {
    bool known = type == MSG_HELLO;
    for (const Row& r : rows()) known |= r.type == type;
    if (known) continue;
    for (Role me : {UI, RT, RT_BOOT})
      for (uint8_t ch = 0; ch < 4; ch++)
        for (size_t len : {0, 1, 2, 4, 6, 240})
          EXPECT_FALSE(check(me, false, ch, type, Bytes(len, 1))) << type;
  }
}

TEST(RtifProto, hello)
{
  const Bytes ui = helloFrom(UI, 1, 0);
  const Bytes rt = helloFrom(RT, 1, 0);
  const Bytes boot = helloFrom(RT_BOOT, 1, 0);
  ASSERT_EQ(ui.size(), 18u);
  ASSERT_EQ(rt.size(), 23u);

  for (bool frozenOnly : {false, true}) {
    // The role must be the one of the other side, so an echo is dropped
    EXPECT_FALSE(check(UI, frozenOnly, 0, MSG_HELLO, ui));
    EXPECT_TRUE(check(UI, frozenOnly, 0, MSG_HELLO, rt));
    EXPECT_TRUE(check(UI, frozenOnly, 0, MSG_HELLO, boot));
    for (Role me : {RT, RT_BOOT}) {
      EXPECT_TRUE(check(me, frozenOnly, 0, MSG_HELLO, ui));
      EXPECT_FALSE(check(me, frozenOnly, 0, MSG_HELLO, rt));
      EXPECT_FALSE(check(me, frozenOnly, 0, MSG_HELLO, boot));
    }
  }
  for (uint8_t ch = 1; ch < 4; ch++) {
    EXPECT_FALSE(toRt(MSG_HELLO, ui, ch));
    EXPECT_FALSE(toUi(MSG_HELLO, rt, ch));
  }

  // The length belongs to the role
  for (size_t len = 0; len < 30; len++) {
    Bytes u = ui, r = rt;
    u.resize(len);
    r.resize(len);
    EXPECT_EQ(toRt(MSG_HELLO, u, 0), len == 18) << len;
    EXPECT_EQ(toUi(MSG_HELLO, r, 0), len == 23) << len;
  }

  for (uint8_t role : {0, 4, 0xFF}) {
    EXPECT_FALSE(toRt(MSG_HELLO, Bytes{role} + Bytes(17, 1), 0));
    EXPECT_FALSE(toUi(MSG_HELLO, Bytes{role} + Bytes(22, 1), 0));
  }

  EXPECT_FALSE(toRt(MSG_HELLO, helloFrom(UI, 0, 1), 0));
  EXPECT_FALSE(toUi(MSG_HELLO, helloFrom(RT, 0, 1), 0));
  EXPECT_TRUE(toRt(MSG_HELLO, helloFrom(UI, 0x01000000, 1), 0));

  // The tail is only information: a later loader may send new values
  for (int value = 0; value < 256; value++) {
    for (const Bytes& valid : {rt, boot}) {
      Bytes h = valid;
      std::fill(h.begin() + HELLO_UI_LEN, h.end(), value);
      EXPECT_TRUE(toUi(MSG_HELLO, h, 0)) << value;
    }
  }
}

TEST(RtifProto, enumsPastTheirLimit)
{
  EXPECT_FALSE(toRt(MSG_UI_HEARTBEAT, {2, 0, 0, 0, 0, 0}, CH_STATE));
  for (uint8_t op : {0, 6}) {
    EXPECT_FALSE(toUi(MSG_EV_CONFIRM_REQ, {op, 1}));
    EXPECT_FALSE(toUi(MSG_EV_CONFIRM_DONE, {op, 0}));
  }
  EXPECT_FALSE(toUi(MSG_EV_CONFIRM_DONE, {1, 6}));
  EXPECT_FALSE(toUi(MSG_CMD_RESULT, {0, 6}));
  EXPECT_FALSE(toUi(MSG_FW_STATUS, {8}));
  EXPECT_FALSE(toUi(MSG_EV_CONFIG_PATCH, patch(2, 1)));
  EXPECT_FALSE(toRt(MSG_SYNC_BEGIN, syncBegin(2)));
  EXPECT_FALSE(toUi(MSG_SYNC_ACK, syncAck(4)));
  EXPECT_FALSE(toUi(MSG_EV_SENSOR_CREATED, sensorCreated(99)));
  EXPECT_FALSE(toUi(MSG_ST_FAST, fast(9), CH_STATE));
  EXPECT_FALSE(toUi(MSG_ST_SUB, Bytes{8}, CH_STATE));
  EXPECT_FALSE(toUi(MSG_ST_SUB, Bytes{0x81} + Bytes(64, 0), CH_STATE));
}

TEST(RtifProto, slowState)
{
  const Bytes good = moduleStatus(1, 1, 0);
  EXPECT_FALSE(toUi(MSG_ST_SLOW, slow(good, good, 4), CH_STATE));
  for (const Bytes& bad : {moduleStatus(13, 1, 0), moduleStatus(1, 11, 0),
                           moduleStatus(1, 1, 'x')}) {
    EXPECT_FALSE(toUi(MSG_ST_SLOW, slow(bad, good, 0), CH_STATE));
    EXPECT_FALSE(toUi(MSG_ST_SLOW, slow(good, bad, 0), CH_STATE));
  }
}

TEST(RtifProto, events)
{
  EXPECT_FALSE(toUi(MSG_EV_AUDIO, {57}));
  EXPECT_FALSE(toUi(MSG_EV_POPUP, {8}));
  EXPECT_FALSE(toUi(MSG_EV_MODULE, {2}));
  EXPECT_FALSE(toUi(MSG_EV_MULTI_LIST, {2, 0xFF}));
}

TEST(RtifProto, play)
{
  EXPECT_FALSE(toUi(MSG_EV_PLAY, {PLAY_MODEL_EVENT, 1, 0, 0}));
  EXPECT_FALSE(toUi(MSG_EV_PLAY, {PLAY_MODEL_EVENT, 5, 0, 0}));
  EXPECT_FALSE(toUi(MSG_EV_PLAY, {PLAY_COUNTDOWN, 3, 0, 0, 0, 0}));
  // Every length of every kind: 4 to 11, 8, 5, 4, 3 and 6 bytes
  for (int kind = 0; kind < 256; kind++) {
    for (size_t len = 1; len < 20; len++) {
      const size_t fixed[] = {0, 8, 5, 4, 3, 6};
      const bool ok = kind == 0  ? len >= 4 && len <= 11
                      : kind < 6 ? len == fixed[kind]
                                 : false;
      EXPECT_EQ(toUi(MSG_EV_PLAY, Bytes{(uint8_t)kind} + Bytes(len - 1, 2)), ok)
          << "kind " << kind << " len " << len;
    }
  }
}

TEST(RtifProto, cmd)
{
  // Number of argument bytes, and the largest values of the first two
  struct Args {
    size_t len;
    int max0;
    int max1;
  };
  std::map<int, Args> commands = {
      {0x01, {1, 1, 0}},     {0x02, {0, 0, 0}},     {0x10, {6, 1, 2}},
      {0x11, {0, 0, 0}},     {0x12, {1, 4, 0}},     {0x13, {2, 1, 98}},
      {0x14, {1, 1, 0}},     {0x15, {11, 98, 255}}, {0x16, {2, 63, 1}},
      {0x17, {5, 255, 255}}, {0x18, {2, 1, 10}},    {0x19, {2, 3, 31}},
      {0x1A, {0, 0, 0}},     {0x1B, {1, 1, 0}},     {0x1C, {1, 1, 0}},
      {0x1D, {1, 3, 0}},     {0x1E, {1, 1, 0}},     {0x1F, {1, 1, 0}},
      {0x20, {1, 15, 0}},
  };
  for (int id = 0; id < 256; id++) {
    SCOPED_TRACE(id);
    const bool known = commands.count(id);
    for (size_t len = 0; len < 20; len++) {
      const Bytes p = Bytes{(uint8_t)id, 0} + Bytes(len, 0);
      EXPECT_EQ(toRt(MSG_CMD, p), known && len == commands[id].len) << len;
      EXPECT_EQ(check(RT, true, CH_REL, MSG_CMD, p),
                known && len == commands[id].len && id <= 2)
          << len;
    }
    if (!known) continue;
    const Args& args = commands[id];
    Bytes p = Bytes{(uint8_t)id, 0} + Bytes(args.len, 0);
    for (int value = 0; value < 256; value++) {
      if (args.len > 0) {
        p[2] = value;
        EXPECT_EQ(toRt(MSG_CMD, p), value <= args.max0) << value;
        p[2] = 0;
      }
      if (args.len > 1) {
        p[3] = value;
        EXPECT_EQ(toRt(MSG_CMD, p), value <= args.max1) << value;
        p[3] = 0;
      }
    }
  }
}

TEST(RtifProto, startRf)
{
  for (int lua = 0; lua < 256; lua++) {
    const CmdStartRf cmd = {CMD_START_RF, 0, 0xFFFFFFFF, (uint8_t)lua};
    EXPECT_EQ(toRt(MSG_CMD, bytesOf(cmd)), lua <= 1) << lua;
  }
}

TEST(RtifProto, countsPastTheirLimit)
{
  EXPECT_FALSE(toUi(MSG_EV_CONFIG_PATCH, patch(0, 193)));
  EXPECT_FALSE(toUi(MSG_ST_INPUTS, inputs(21, 0), CH_STATE));
  EXPECT_FALSE(toRt(MSG_OWNED_WRITE, ownedList(17, repeat(owned(1), 17))));
  // One entry more would not fit a message, so only the count can be wrong
  EXPECT_FALSE(toUi(MSG_EV_OWNED, ownedList(40, repeat(owned(1), 39))));
  EXPECT_FALSE(toUi(MSG_OWNED_DUMP, ownedDump(39, repeat(owned(1), 38))));
  EXPECT_FALSE(toUi(MSG_OWNED_DUMP, ownedDump(0xFF, repeat(owned(1), 38))));
}

TEST(RtifProto, ownedField)
{
  for (int field = 0; field < 256; field++) {
    const bool valid = field >= 1 && field <= 4;
    const bool validNewer = field >= 0x81 && field <= 0x84;
    // Also behind a valid entry
    const Bytes entries = owned(1) + owned(field);
    EXPECT_EQ(toUi(MSG_OWNED_DUMP, ownedDump(2, entries)), valid || validNewer)
        << field;
    EXPECT_EQ(toUi(MSG_EV_OWNED, ownedList(2, entries)), valid) << field;
    EXPECT_EQ(toRt(MSG_OWNED_WRITE, ownedList(2, entries)), valid) << field;
  }
}

TEST(RtifProto, inputsSwitchValue)
{
  for (int sw = 0; sw < 32; sw++) {
    for (uint64_t value = 0; value < 4; value++) {
      EXPECT_EQ(toUi(MSG_ST_INPUTS, inputs(4, value << (2 * sw)), CH_STATE),
                value != 3)
          << "switch " << sw;
    }
  }
  // Mid and down of neighbours look like 3 only across the switch border
  EXPECT_TRUE(toUi(MSG_ST_INPUTS, inputs(4, 0x6), CH_STATE));
}

TEST(RtifProto, telemItems)
{
  const auto ok = [](const Bytes& p) {
    return toUi(MSG_ST_TELEM, p, CH_STATE);
  };
  EXPECT_FALSE(ok(telem(99, 0)));
  EXPECT_FALSE(ok(telem(0, 5)));
  EXPECT_FALSE(ok(telem(0, 1, Bytes{9} + Bytes(18, 0))));
  EXPECT_FALSE(ok(telem(0, 4, Bytes{17} + Bytes(17, 0))));
  EXPECT_FALSE(ok(telem(0, 1)));
  EXPECT_FALSE(ok(telem(0, 4)));
  // Every way to cut a list of all kinds, except between two items
  const std::vector<Bytes> items = {
      telem(0, 2, Bytes(8, 0)), telem(1, 1, {2, 0, 0, 0, 0}),
      telem(2, 4, {3, 'a', 'b', 'c'}), telem(3, 3, Bytes(7, 0)), telem(4, 0)};
  Bytes list;
  std::vector<size_t> ends;
  for (const Bytes& item : items) {
    list = list + item;
    ends.push_back(list.size());
  }
  for (size_t len = 0; len <= list.size(); len++) {
    const bool atEnd = std::find(ends.begin(), ends.end(), len) != ends.end();
    EXPECT_EQ(ok(Bytes(list.begin(), list.begin() + len)), atEnd) << len;
  }
}

TEST(RtifProto, writeTelemItem)
{
  Bytes tail(255 * 2);
  for (size_t i = 0; i < tail.size(); i++) tail[i] = i + 1;
  const auto part = [&](size_t n) {
    return Bytes(tail.begin(), tail.begin() + n);
  };
  struct Case {
    uint8_t kind;
    uint8_t n;
    Bytes expected;  // after the item
  };
  const Case cases[] = {
      {TELEM_NONE, 9, {}},
      {TELEM_CELLS, 0, {0}},
      {TELEM_CELLS, 3, Bytes{3} + part(6)},
      {TELEM_CELLS, 8, Bytes{8} + part(16)},
      {TELEM_CELLS, 9, Bytes{8} + part(16)},
      {TELEM_CELLS, 255, Bytes{8} + part(16)},
      {TELEM_GPS, 0, part(8)},
      {TELEM_DATETIME, 0, part(7)},
      {TELEM_TEXT, 0, {0}},
      {TELEM_TEXT, 16, Bytes{16} + part(16)},
      {TELEM_TEXT, 17, Bytes{16} + part(16)},
  };
  for (const Case& c : cases) {
    SCOPED_TRACE(testing::Message()
                 << "kind " << (int)c.kind << " n " << (int)c.n);
    const TelemItem item = {98, c.kind, -1, 0x01020304, -5, 6};
    const Bytes expected = bytesOf(item) + c.expected;
    Bytes out(expected.size(), 0xEE);
    ASSERT_EQ(writeTelemItem(out.data(), out.size(), item, tail.data(), c.n),
              expected.size());
    EXPECT_EQ(out, expected);
    EXPECT_TRUE(toUi(MSG_ST_TELEM, out, CH_STATE));

    Bytes small(expected.size() - 1, 0xEE);
    EXPECT_EQ(
        writeTelemItem(small.data(), small.size(), item, tail.data(), c.n), 0u);
    EXPECT_EQ(small, Bytes(small.size(), 0xEE));
  }
  uint8_t out[100];
  const TelemItem unknown = {0, 5, 0, 0, 0, 0};
  EXPECT_EQ(writeTelemItem(out, sizeof(out), unknown, tail.data(), 1), 0u);
}

TEST(RtifProto, ownedValues)
{
  // Bounds of each value
  EXPECT_TRUE(ownedValueOk(OWNED_GVAR, 0, -1024));
  EXPECT_FALSE(ownedValueOk(OWNED_GVAR, 0, -1025));
  EXPECT_TRUE(ownedValueOk(OWNED_GVAR, 0, 1032));
  EXPECT_FALSE(ownedValueOk(OWNED_GVAR, 0, 1033));
  EXPECT_TRUE(ownedValueOk(OWNED_LS_STATE, 0, 0));
  EXPECT_TRUE(ownedValueOk(OWNED_LS_STATE, 0, 1));
  EXPECT_FALSE(ownedValueOk(OWNED_LS_STATE, 0, 2));
  EXPECT_FALSE(ownedValueOk(OWNED_LS_STATE, 0, -1));
  EXPECT_TRUE(ownedValueOk(OWNED_FAILSAFE, 0, -32768));
  EXPECT_FALSE(ownedValueOk(OWNED_FAILSAFE, 0, -32769));
  EXPECT_TRUE(ownedValueOk(OWNED_FAILSAFE, 0, 32767));
  EXPECT_FALSE(ownedValueOk(OWNED_FAILSAFE, 0, 32768));
  EXPECT_FALSE(ownedValueOk(OWNED_TRIM, 0, -1));
  EXPECT_TRUE(ownedValueOk(OWNED_TRIM, 0, 65535));
  EXPECT_FALSE(ownedValueOk(OWNED_TRIM, 0, 65536));
  for (int mode = 0; mode < 32; mode++) {
    for (int low : {0, 0x7FF}) {
      EXPECT_EQ(ownedValueOk(OWNED_TRIM, 0, mode << 11 | low),
                mode <= 18 || mode == 31)
          << mode;
    }
  }

  // The value 0 is valid for each field, so only field and index count
  for (int field = 0; field < 256; field++) {
    for (int idx = 0; idx < 256; idx++) {
      const int mode = idx / 16, low = idx % 16;
      const bool ok = field == 1   ? mode < 9 && low < 8
                      : field == 2 ? mode < 9 && low < 15
                      : field == 3 ? idx < 64
                      : field == 4 ? idx < 32
                                   : false;
      ASSERT_EQ(ownedValueOk(field, idx, 0), ok) << field << " " << idx;
    }
  }
}

TEST(RtifProto, luamixScripts)
{
  const auto ok = [](const Bytes& p) {
    return toRt(MSG_LUAMIX_OUT, p, CH_STATE);
  };
  EXPECT_FALSE(ok({0x00, 0x02}));
  EXPECT_FALSE(ok({0x00, 0x80}));
  EXPECT_FALSE(ok(Bytes{1, 0, 0, 7} + Bytes(14, 0)));
  EXPECT_FALSE(ok({1, 0}));
  EXPECT_FALSE(ok({1, 0, 0}));
  EXPECT_FALSE(ok({3, 0, 0, 1, 0, 0}));
  EXPECT_TRUE(ok({3, 0, 0, 1, 0, 0, 0, 0}));
}

TEST(RtifProto, rangeOk)
{
  EXPECT_TRUE(rangeOk(100, 0, 0));
  EXPECT_TRUE(rangeOk(100, 0, 100));
  EXPECT_TRUE(rangeOk(100, 100, 0));
  EXPECT_TRUE(rangeOk(100, 99, 1));
  EXPECT_FALSE(rangeOk(100, 0, 101));
  EXPECT_FALSE(rangeOk(100, 100, 1));
  EXPECT_FALSE(rangeOk(100, 101, 0));
  for (uint32_t len : {224u, 1000u, 0xFFFFu, 35000000u}) {
    for (uint32_t n = 1; n <= 224; n++) {
      EXPECT_TRUE(rangeOk(len, len - n, n));
      EXPECT_FALSE(rangeOk(len, len - n + 1, n));
      EXPECT_FALSE(rangeOk(len, 0xFFFFFF00, n));
      EXPECT_FALSE(rangeOk(len, 0u - n, n));  // off + n wraps around to 0
    }
  }
  EXPECT_FALSE(rangeOk(1000, 0xFFFF, 1));
  EXPECT_FALSE(rangeOk(100, 0xFFFFFFFF, 0xFFFFFFFF));
  EXPECT_FALSE(rangeOk(100, 1, 0xFFFFFFFF));
  EXPECT_TRUE(rangeOk(0xFFFFFFFF, 0xFFFFFFFF, 0));
}
