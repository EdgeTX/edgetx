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
#include <stdlib.h>

#include <algorithm>

#include "linkem.h"
#include "messages.h"
#include "stubs.h"

using namespace rtif;

typedef std::vector<LinkEvent> Events;

constexpr uint32_t IMAGE_SIZE = 1000;
constexpr uint32_t MODEL_SIZE = 6161;  // of the real images
constexpr uint32_t RADIO_SIZE = 918;
constexpr uint32_t FIRMWARE_SIZE = 5000;

// What a stub has seen
struct Observer {
  std::vector<std::pair<uint8_t, Bytes>> rel;
  Events events;

  explicit Observer(Stub& stub)
  {
    stub.observerCtx = this;
    stub.onAccepted = [](void* ctx, const Msg& m) {
      if (m.type >= MSG_EV_CONFIRM_REQ)  // all of them are reliable
        ((Observer*)ctx)->rel.push_back({m.type, Bytes(m.p, m.p + m.len)});
    };
    stub.onEvent = [](void* ctx, LinkEvent event) {
      ((Observer*)ctx)->events.push_back(event);
    };
  }
};

// The buffers have their exact size on the heap, so ASan finds every write
// outside of them
template <class Rt>
struct Bench {
  Bytes patches;
  Bytes image;
  UiStub ui;
  Rt rt;
  Observer uiSeen{ui};
  Observer rtSeen{rt};
  Linkem<UiStub, Rt> net;

  explicit Bench(uint32_t imageSize = IMAGE_SIZE, uint32_t seed = 1) :
      patches(imageSize, 0),
      image(imageSize, 0),
      ui({patches.data(), (uint32_t)patches.size()}),
      rt({image.data(), (uint32_t)image.size()}),
      net(ui, rt, seed)
  {
  }

  void bringUp()
  {
    ASSERT_LT(net.runUntilUp(2000), 1000u);
    net.run(500);  // the last answers of the handshake
  }

  bool send(uint8_t type, const Bytes& p)
  {
    return ui.link.send(type, p.data(), p.size());
  }

  // Sends one of the messages that get an answer, returns the answer
  Bytes ask(uint8_t type, const Bytes& p, uint32_t limitMs = 1000)
  {
    // First wait for room in the FIFO
    const auto sent = [&] { return ui.request(type, p.data(), p.size()); };
    if (net.runUntil(limitMs, sent) == limitMs) return {};
    const uint32_t timeouts = ui.timeouts;
    net.runUntil(limitMs, [this] { return !ui.waiting(); });
    if (ui.waiting() || ui.timeouts != timeouts) return {};
    return Bytes{ui.answer.type} +
           Bytes(ui.answer.payload, ui.answer.payload + ui.answer.len);
  }

  // Queues a message as soon as there is room
  void sendWhenFree(uint8_t type, const Bytes& p)
  {
    ASSERT_LT(net.runUntil(10000, [&] { return send(type, p); }), 10000u);
  }
};

static Bytes pattern(size_t len, uint32_t seed)
{
  Bytes p(len);
  for (uint8_t& b : p) {
    seed = seed * 1664525 + 1013904223;
    b = seed >> 24;
  }
  return p;
}

static Bytes slice(const Bytes& p, size_t from, size_t len)
{
  return Bytes(p.begin() + from, p.begin() + std::min(from + len, p.size()));
}

// ---- Normal operation ----

TEST(RtifLinkem, normalOperation)
{
  for (int first = 0; first < 2; first++) {
    Bench<RtStub> s;
    s.net.startMs[1 - first] = 3000;
    s.net.pipe[UI_TO_RT].cfg.latencyMs = 3;
    s.net.pipe[RT_TO_UI].cfg.latencyMs = 4;
    s.rt.state = {0, 1, 0, 1, 1};
    s.net.run(3000);
    EXPECT_FALSE(s.net.bothUp());
    s.bringUp();
    EXPECT_TRUE(s.ui.link.buildMatch());

    s.net.run(1000);
    const uint32_t inputs = s.ui.inputsCount, state = s.ui.stateCount;
    const uint32_t pongs = s.ui.pongCount;
    for (int ms = 0; ms < 10000; ms++) {
      s.net.step();
      s.rt.uiAlive(s.net.now);
    }
    // 50 Hz, 2 Hz and 1 Hz
    EXPECT_NEAR(s.ui.inputsCount - inputs, 500, 1);
    EXPECT_NEAR(s.ui.stateCount - state, 20, 1);
    EXPECT_NEAR(s.ui.pongCount - pongs, 10, 1);
    EXPECT_LE(s.ui.pingCount - s.ui.pongCount, 1u);
    EXPECT_GE(s.ui.roundTripMs, 7u);
    EXPECT_LE(s.ui.roundTripMs, 12u);
    EXPECT_EQ(bytesOf(s.ui.state), bytesOf(s.rt.state));
    EXPECT_TRUE(s.rt.uiAlive(s.net.now));

    EXPECT_EQ(s.ui.assembler.errors() + s.rt.assembler.errors(), 0u);
    EXPECT_EQ(s.uiSeen.events, Events{LINK_UP});
    EXPECT_EQ(s.rtSeen.events, Events{LINK_UP});
  }
}

TEST(RtifLinkem, inputsFollowTheValuesOfTheCaller)
{
  Bench<RtStub> s;
  s.bringUp();
  std::mt19937 rng(1);
  for (int i = 0; i < 200; i++) {
    Inputs& in = s.rt.inputs;
    in = {};
    in.n = i % (PROTO_MAX_INPUTS + 1);
    for (int a = 0; a < in.n; a++)
      in.values[a] = {(uint16_t)(rng() % 4096),
                      (int16_t)((int)(rng() % 2049) - 1024)};
    for (int sw = 0; sw < 32; sw++)
      in.switches |= (uint64_t)(rng() % 3) << (2 * sw);
    in.keys = rng();
    in.trims = rng();
    s.net.run(25);
    const Inputs& out = s.ui.inputs;
    ASSERT_EQ(out.n, in.n);
    for (int a = 0; a < in.n; a++)
      ASSERT_EQ(bytesOf(out.values[a]), bytesOf(in.values[a]));
    ASSERT_EQ(out.switches, in.switches);
    ASSERT_EQ(out.keys, in.keys);
    ASSERT_EQ(out.trims, in.trims);
    ASSERT_LE(s.net.now - s.ui.inputsMs, 21u);
  }
  // A switch value of 3 does not exist, so nothing is sent
  const uint32_t count = s.ui.inputsCount;
  s.rt.inputs.switches = 3;
  s.net.run(100);
  EXPECT_LE(s.ui.inputsCount - count, 1u);
}

static Bytes syncBegin(uint16_t txn, uint16_t len, uint32_t crc)
{
  const SyncBegin b = {txn, TARGET_MODEL, 1, 0, len, crc};
  return bytesOf(b);
}

static Bytes syncData(uint16_t txn, uint16_t offset, const Bytes& data)
{
  const SyncData d = {txn, offset};
  return bytesOf(d) + data;
}

static Bytes syncAck(uint16_t txn, SyncResult result, uint32_t crc)
{
  const SyncAck a = {txn, result, crc, 0};
  return Bytes{MSG_SYNC_ACK} + bytesOf(a);
}

TEST(RtifLinkem, requests)
{
  Bench<RtStub> s;
  s.bringUp();
  EXPECT_EQ(s.ask(MSG_CMD, {CMD_REBOOT, 7, REBOOT_LOADER}),
            (Bytes{MSG_CMD_RESULT, 7, STATUS_UNSUPPORTED}));
  EXPECT_EQ(s.ask(MSG_CMD, {CMD_CONFIRM_CANCEL, 8}),
            (Bytes{MSG_CMD_RESULT, 8, STATUS_OK}));
  EXPECT_EQ(s.ask(MSG_OWNED_DUMP_REQ, {}),
            (Bytes{MSG_OWNED_DUMP, 0, 0, 0, 0, 0, 1, 0}));
  EXPECT_EQ(s.ask(MSG_FW_BEGIN, Bytes(8, 1)),
            (Bytes{MSG_FW_STATUS, FW_USE_LOADER}));

  // Only valid messages that get an answer
  EXPECT_FALSE(s.ui.request(MSG_SYNC_COMMIT, nullptr, 0));
  const uint8_t sync[] = {1, 0, 0, 0, 0};
  EXPECT_FALSE(s.ui.request(MSG_SYNC_DATA, sync, sizeof(sync)));
  EXPECT_EQ(s.ui.waiting(), 0);
}

// An RT that sends only what the test sends
class ManualRt final : public Stub
{
 public:
  explicit ManualRt(Buffer) : Stub(RT) {}
  void start(uint32_t nowMs) { startLink(nowMs); }

 protected:
  bool handle(const Msg&) override { return true; }
  size_t stateMessage(uint8_t*) override { return 0; }
};

struct UiRequests : public testing::Test {
  Bench<ManualRt> s;

  void SetUp() override { s.bringUp(); }

  void fromRt(uint8_t type, const Bytes& p)
  {
    ASSERT_TRUE(s.rt.link.send(type, p.data(), p.size()));
    s.net.run(20);
  }

  void stateFromRt(uint8_t type, const Bytes& p)
  {
    uint8_t msg[MAX_MSG];
    const size_t len = s.rt.link.unreliable(type, p.data(), p.size(), msg);
    ASSERT_GT(len, 0u);
    s.ui.link.rx(msg, len, s.net.now);
  }

  bool request(uint8_t type, const Bytes& p)
  {
    return s.ui.request(type, p.data(), p.size());
  }

  // Time until the number of open requests changes
  uint32_t timeToEnd()
  {
    const uint8_t before = s.ui.waiting();
    return s.net.runUntil(100000, [&] { return s.ui.waiting() != before; });
  }
};

TEST_F(UiRequests, answersInAnotherOrder)
{
  ASSERT_TRUE(s.ui.subscribe(1, 7));
  ASSERT_TRUE(s.ui.passthruOpen(2, 0, 115200));
  ASSERT_TRUE(s.ui.push(TARGET_MODEL, 1, {s.patches.data(), 10}));
  ASSERT_TRUE(request(MSG_OWNED_DUMP_REQ, {}));
  EXPECT_EQ(s.ui.waiting(), 4);
  EXPECT_FALSE(s.ui.subscribe(5, 7));
  // Needs no entry
  EXPECT_TRUE(s.send(MSG_CMD, {CMD_CONFIRM_CANCEL, 6}));
  s.net.run(20);
  EXPECT_EQ(s.rtSeen.rel.size(), 7u);  // the push has three messages

  // Not the answer to one of them
  fromRt(MSG_CMD_RESULT, {6, STATUS_OK});
  fromRt(MSG_SYNC_ACK, slice(syncAck(2, SYNC_OK, 0), 1, 100));
  fromRt(MSG_FW_STATUS, {FW_OK});
  EXPECT_EQ(s.ui.waiting(), 4);

  const std::pair<uint8_t, Bytes> answers[] = {
      {MSG_OWNED_DUMP, {0, 0, 0, 0, 0, 1, 0}},
      {MSG_CMD_RESULT, {2, STATUS_EBUSY}},
      {MSG_SYNC_ACK, slice(syncAck(1, SYNC_OK, 5), 1, 100)},
      {MSG_CMD_RESULT, {1, STATUS_OK}},
  };
  uint8_t open = 4;
  for (const auto& a : answers) {
    fromRt(a.first, a.second);
    EXPECT_EQ(s.ui.waiting(), --open);
    EXPECT_EQ(s.ui.answer.type, a.first);
    EXPECT_EQ(Bytes(s.ui.answer.payload, s.ui.answer.payload + s.ui.answer.len),
              a.second);
  }
  EXPECT_EQ(s.ui.timeouts, 0u);
}

TEST_F(UiRequests, refused)
{
  // The answers to these would look the same
  ASSERT_TRUE(s.ui.subscribe(1, 7));
  EXPECT_FALSE(s.ui.subscribe(1, 7));
  EXPECT_FALSE(s.ui.passthruOpen(1, 0, 115200));
  ASSERT_TRUE(request(MSG_FW_BEGIN, Bytes(8, 1)));
  EXPECT_FALSE(request(MSG_FW_END, {}));
  ASSERT_TRUE(s.ui.push(TARGET_MODEL, 1, {s.patches.data(), 10}));
  EXPECT_FALSE(s.ui.push(TARGET_RADIO, 1, {s.patches.data(), 10}));
  // A dump request can be repeated
  ASSERT_TRUE(request(MSG_OWNED_DUMP_REQ, {}));
  EXPECT_TRUE(request(MSG_OWNED_DUMP_REQ, {}));
  EXPECT_EQ(s.ui.waiting(), 4);
}

TEST_F(UiRequests, timeouts)
{
  const struct {
    uint8_t type;
    Bytes payload;
    uint32_t ms;
  } cases[] = {
      {MSG_CMD, {CMD_SUBSCRIBE, 1, 0}, 2000},
      {MSG_CMD, {CMD_REBOOT, 1, REBOOT_NORMAL}, 2000},
      {MSG_PASSTHRU_OPEN, Bytes(6, 1), 2000},
      {MSG_FW_BEGIN, Bytes(8, 1), 35000},
      {MSG_FW_END, {}, 5000},
  };
  uint32_t timeouts = 0;
  for (const auto& c : cases) {
    ASSERT_TRUE(request(c.type, c.payload));
    EXPECT_NEAR(timeToEnd(), c.ms, 2) << (int)c.type;
    EXPECT_EQ(s.ui.timeouts, ++timeouts);
  }
  ASSERT_TRUE(request(MSG_OWNED_DUMP_REQ, {}));
  EXPECT_EQ(timeToEnd(), 100000u);
  fromRt(MSG_OWNED_DUMP, {0, 0, 0, 0, 0, 1, 0});
  EXPECT_EQ(s.ui.waiting(), 0);
  // The late answer to a request that has ended
  fromRt(MSG_CMD_RESULT, {1, STATUS_OK});
  EXPECT_EQ(s.ui.answer.type, MSG_OWNED_DUMP);
  EXPECT_EQ(s.ui.timeouts, timeouts);
}

// The time starts when the message gets its sequence number
TEST_F(UiRequests, timeoutStartsWhenSent)
{
  s.net.lose = [](Direction, uint8_t type) {
    return type == MSG_ACK || type == MSG_PASSTHRU_DATA;
  };
  for (uint8_t i = 0; i < 3; i++) ASSERT_TRUE(s.send(MSG_PASSTHRU_DATA, {i}));
  ASSERT_TRUE(s.ui.subscribe(1, 0));  // the last one in the window
  ASSERT_TRUE(s.ui.subscribe(2, 0));
  s.net.run(500);
  s.net.lose = nullptr;
  EXPECT_NEAR(timeToEnd(), 1500, 5);
  EXPECT_EQ(s.ui.waiting(), 1);
  EXPECT_GT(timeToEnd(), 490u);
  EXPECT_EQ(s.ui.timeouts, 2u);
}

TEST_F(UiRequests, confirmation)
{
  const struct {
    uint8_t type;
    Bytes payload;
    uint8_t op;
  } cases[] = {
      {MSG_CMD, {CMD_REBOOT, 1, REBOOT_LOADER}, OP_UPDATE},
      {MSG_CMD, {CMD_REBOOT, 1, REBOOT_NORMAL}, OP_REBOOT},
      {MSG_PASSTHRU_OPEN, Bytes(6, 1), OP_PASSTHROUGH},
      {MSG_CMD, {CMD_BRIDGE, 1, 1}, OP_BRIDGE},
      {MSG_CMD, {CMD_MODULE_BOOT, 1, 1}, OP_MODULE_BOOT},
  };
  for (const auto& c : cases) {
    ASSERT_TRUE(request(c.type, c.payload));
    s.net.run(1000);
    fromRt(MSG_EV_CONFIRM_REQ, {c.op, 10});
    EXPECT_NEAR(timeToEnd(), 12000, 21);
    // Of another operation
    ASSERT_TRUE(request(c.type, c.payload));
    fromRt(MSG_EV_CONFIRM_REQ, {(uint8_t)(c.op % 5 + 1), 10});
    EXPECT_NEAR(timeToEnd(), 2000, 21);
  }

  // The loader answers twice
  ASSERT_TRUE(request(MSG_FW_BEGIN, Bytes(8, 1)));
  fromRt(MSG_FW_STATUS, {FW_NEED_PRESS});
  EXPECT_EQ(s.ui.waiting(), 1);
  fromRt(MSG_FW_STATUS, {FW_OK});
  EXPECT_EQ(s.ui.waiting(), 0);
}

TEST_F(UiRequests, linkResetEndsAll)
{
  ASSERT_TRUE(s.ui.subscribe(1, 7));
  ASSERT_TRUE(s.ui.subscribe(2, 7));
  ASSERT_TRUE(s.ui.push(TARGET_MODEL, 1,
                        {s.patches.data(), (uint32_t)s.patches.size()}));
  ASSERT_TRUE(request(MSG_OWNED_DUMP_REQ, {}));
  s.rt.cfg.bootId += 0x100;
  s.rt.start(s.net.now);
  ASSERT_LT(s.net.runUntil(2000, [&] { return !s.ui.link.up(); }), 1500u);
  EXPECT_EQ(s.ui.waiting(), 0);
  EXPECT_EQ(s.ui.timeouts, 0u);
  // Nothing of the push arrives in the new session
  s.bringUp();
  s.rtSeen.rel.clear();
  s.net.run(500);
  EXPECT_TRUE(s.rtSeen.rel.empty());
  EXPECT_TRUE(s.ui.push(TARGET_MODEL, 1, {s.patches.data(), 10}));
}

TEST_F(UiRequests, dump)
{
  Bytes entries;
  for (int i = 0; i < 60; i++)
    entries = entries + bytesOf(OwnedValue{OWNED_LS_STATE, (uint8_t)i, i % 2});
  const auto part = [&](uint8_t number, bool last, size_t from, uint8_t n) {
    const OwnedDump head = {7, number, last, n};
    const size_t size = sizeof(OwnedValue);
    return bytesOf(head) + slice(entries, from * size, n * size);
  };
  ASSERT_TRUE(request(MSG_OWNED_DUMP_REQ, {}));
  // Without its first part, and with a gap
  fromRt(MSG_OWNED_DUMP, part(1, true, 38, 22));
  fromRt(MSG_OWNED_DUMP, part(0, false, 0, 38));
  fromRt(MSG_OWNED_DUMP, part(2, true, 38, 22));
  EXPECT_FALSE(s.ui.dumpComplete);
  EXPECT_EQ(s.ui.waiting(), 1);

  fromRt(MSG_OWNED_DUMP, part(0, false, 0, 38));
  EXPECT_EQ(s.ui.waiting(), 1);
  fromRt(MSG_OWNED_DUMP, part(1, true, 38, 22));
  EXPECT_TRUE(s.ui.dumpComplete);
  EXPECT_EQ(s.ui.waiting(), 0);
  EXPECT_EQ(s.ui.dumpModelId, 7u);
  ASSERT_EQ(s.ui.dumpCount, 60);
  EXPECT_EQ(memcmp(s.ui.dump, entries.data(), entries.size()), 0);

  // More entries than exist
  for (int i = 0; i < 9; i++) fromRt(MSG_OWNED_DUMP, part(i, i == 8, 0, 38));
  EXPECT_FALSE(s.ui.dumpComplete);
}

// What the UI keeps of the messages of the RT
TEST_F(UiRequests, receivedState)
{
  StateSummary summary = {};
  summary.modelId = 1;
  StFast fast = {};
  fast.flightMode = 2;
  StTimers timers = {};
  timers.sessionTimer = 3;
  StSlow slow = {};
  slow.vbat = 4;
  const Bytes sub = Bytes{SUB_TRAINER} + Bytes(PROTO_SUB_TRAINER * 2, 5);
  fromRt(MSG_STATE_SUMMARY, bytesOf(summary));
  stateFromRt(MSG_ST_FAST, bytesOf(fast));
  stateFromRt(MSG_ST_TIMERS, bytesOf(timers));
  stateFromRt(MSG_ST_SLOW, bytesOf(slow));
  stateFromRt(MSG_ST_SUB, sub);
  EXPECT_EQ(bytesOf(s.ui.summary), bytesOf(summary));
  EXPECT_EQ(bytesOf(s.ui.fast), bytesOf(fast));
  EXPECT_EQ(bytesOf(s.ui.timers), bytesOf(timers));
  EXPECT_EQ(bytesOf(s.ui.slow), bytesOf(slow));
  EXPECT_EQ(Bytes(s.ui.sub.payload, s.ui.sub.payload + s.ui.sub.len), sub);

  // Items with each kind of tail in one message
  uint8_t p[MAX_PAYLOAD];
  const Bytes tail = pattern(16, 1);
  size_t len = 0;
  for (uint8_t kind = 0; kind <= TELEM_TEXT; kind++) {
    const TelemItem item = {(uint8_t)(98 - kind), kind, 1, 2, 3, 4};
    len += writeTelemItem(p + len, sizeof(p) - len, item, tail.data(), 8);
  }
  stateFromRt(MSG_ST_TELEM, Bytes(p, p + len));
  EXPECT_EQ(s.ui.telemCount, 5u);
  const uint8_t sizes[] = {0, 16, 8, 7, 8};
  for (uint8_t kind = 0; kind <= TELEM_TEXT; kind++) {
    const UiStub::Telem& t = s.ui.telem[98 - kind];
    EXPECT_EQ(t.item.kind, kind);
    EXPECT_EQ(+t.item.max, 4);
    EXPECT_EQ(t.n, kind == TELEM_CELLS || kind == TELEM_TEXT ? 8 : 0);
    EXPECT_EQ(Bytes(t.tail, t.tail + sizeof(t.tail)),
              slice(tail, 0, sizes[kind]) + Bytes(16 - sizes[kind], 0));
  }

  for (uint8_t i = 1; i <= 10; i++) fromRt(MSG_EV_AUDIO, {i});
  EXPECT_EQ(s.ui.eventCount, 10u);
  for (uint32_t i = 2; i < 10; i++) {
    const RelEntry& e = s.ui.events[i % UiStub::MAX_EVENTS];
    EXPECT_EQ(e.type, MSG_EV_AUDIO);
    EXPECT_EQ(e.payload[0], i + 1);
  }
}

TEST_F(UiRequests, helpers)
{
  Bytes luamix;
  s.rt.onAccepted = [](void* ctx, const Msg& m) {
    auto& t = *(std::pair<Observer*, Bytes*>*)ctx;
    if (m.type == MSG_LUAMIX_OUT) *t.second = Bytes(m.p, m.p + m.len);
    if (m.type >= MSG_EV_CONFIRM_REQ)
      t.first->rel.push_back({m.type, Bytes(m.p, m.p + m.len)});
  };
  std::pair<Observer*, Bytes*> ctx = {&s.rtSeen, &luamix};
  s.rt.observerCtx = &ctx;

  const OwnedValue values[] = {{OWNED_GVAR, 1, -5}, {OWNED_LS_STATE, 2, 1}};
  EXPECT_TRUE(s.ui.ownedWrite(9, values, 2));
  EXPECT_FALSE(s.ui.ownedWrite(9, values, 255));
  EXPECT_TRUE(s.ui.subscribe(3, SUB_ANAS));
  EXPECT_TRUE(s.ui.passthruOpen(4, 1, 115200));
  const int16_t outputs[] = {1, 2, 3, 4, 5, 6, 7};
  s.ui.luamixOut(8, 1, outputs, 6);
  s.ui.luamixOut(8, 1, outputs, 7);  // no change
  s.net.run(20);
  const std::vector<std::pair<uint8_t, Bytes>> expected = {
      {MSG_OWNED_WRITE,
       bytesOf(OwnedList{9, 2}) + bytesOf(values[0]) + bytesOf(values[1])},
      {MSG_CMD, {CMD_SUBSCRIBE, 3, SUB_ANAS}},
      {MSG_PASSTHRU_OPEN, bytesOf(PassthruOpen{4, 1, 115200})},
  };
  EXPECT_EQ(s.rtSeen.rel, expected);
  EXPECT_EQ(luamix, (Bytes{0, 1, 1, 6, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0}));
}

TEST(RtifLinkem, push)
{
  Bench<RtStub> s;
  s.bringUp();
  for (uint32_t errors : {0, 500}) {
    s.net.pipe[0].cfg.bitErrors = s.net.pipe[1].cfg.bitErrors = errors;
    for (uint16_t txn = 1; txn <= 20; txn++) {
      const Bytes image = pattern(IMAGE_SIZE - txn, txn);
      const uint32_t crc = stubCrc32(image.data(), image.size());
      const uint32_t sentCrc = txn % 4 ? crc : crc + 1;
      s.sendWhenFree(MSG_SYNC_BEGIN, syncBegin(txn, image.size(), sentCrc));
      for (size_t pos = 0; pos < image.size(); pos += 224)
        s.sendWhenFree(MSG_SYNC_DATA,
                       syncData(txn, pos, slice(image, pos, 224)));
      EXPECT_EQ(s.ask(MSG_SYNC_COMMIT, bytesOf(txn), 5000),
                syncAck(txn, txn % 4 ? SYNC_OK : SYNC_CRC, crc));
      EXPECT_EQ(slice(s.image, 0, image.size()), image);
    }
  }
  EXPECT_EQ(s.rt.rangeErrors, 0u);
  // A commit without a transaction gets no answer
  EXPECT_EQ(s.ask(MSG_SYNC_COMMIT, {1, 0}), Bytes());
}

TEST(RtifLinkem, pushOfRealImages)
{
  Bench<RtStub> s(MODEL_SIZE);
  s.bringUp();
  for (uint32_t errors : {0, 100}) {
    s.net.pipe[0].cfg.bitErrors = s.net.pipe[1].cfg.bitErrors = errors;
    for (uint32_t size : {MODEL_SIZE, RADIO_SIZE, 224u, 1u}) {
      Bytes image = pattern(size, size);
      const uint8_t target = size == RADIO_SIZE ? TARGET_RADIO : TARGET_MODEL;
      ASSERT_TRUE(s.ui.push(target, 1, {image.data(), size}));
      ASSERT_LT(s.net.runUntil(2500, [&] { return !s.ui.waiting(); }), 2000u);
      ASSERT_EQ(s.ui.answer.type, MSG_SYNC_ACK);
      SyncAck ack;
      memcpy(&ack, s.ui.answer.payload, sizeof(ack));
      EXPECT_EQ(ack.result, SYNC_OK);
      EXPECT_EQ(+ack.crc, stubCrc32(image.data(), size));
      EXPECT_EQ(slice(s.image, 0, size), image);
    }
  }
  EXPECT_EQ(s.ui.timeouts, 0u);
  EXPECT_EQ(s.rt.rangeErrors, 0u);

  // The RT does not answer: the push ends, its queued data is dropped
  Bytes image = pattern(MODEL_SIZE, 3);
  s.net.pipe[0].cfg.bytesPerMs = 1;
  ASSERT_TRUE(s.ui.push(TARGET_MODEL, 1, {image.data(), MODEL_SIZE}));
  const uint32_t ms = s.net.runUntil(2500, [&] { return !s.ui.waiting(); });
  EXPECT_GE(ms, 2000u);
  EXPECT_LT(ms, 2300u);  // poll() waits for the end of a frame
  EXPECT_EQ(s.ui.timeouts, 1u);
  s.net.pipe[0].cfg.bytesPerMs = PipeConfig().bytesPerMs;
  s.net.run(2000);
  EXPECT_NE(slice(s.image, 0, MODEL_SIZE), image);
}

// The link task goes on while the main loop hangs
TEST(RtifLinkem, mainLoopHangs)
{
  Bench<RtStub> s;
  std::vector<UiHeartbeat> beats;
  s.rt.observerCtx = &beats;
  s.rt.onEvent = nullptr;
  s.rt.onAccepted = [](void* ctx, const Msg& m) {
    if (m.type != MSG_UI_HEARTBEAT) return;
    UiHeartbeat h;
    memcpy(&h, m.p, sizeof(h));
    ((std::vector<UiHeartbeat>*)ctx)->push_back(h);
  };
  s.bringUp();
  s.ui.luaState = 1;
  s.net.run(1500);
  ASSERT_TRUE(s.rt.uiAlive(s.net.now));
  EXPECT_NE(+beats.end()[-1].uiLoopCounter, +beats.end()[-2].uiLoopCounter);
  EXPECT_EQ(beats.back().luaState, 1);

  s.ui.loopRuns = false;
  s.ui.uiState = UI_STARTING;
  s.net.run(100);
  beats.clear();
  s.net.run(1000);
  EXPECT_NEAR(beats.size(), 20, 1);
  for (const UiHeartbeat& h : beats) {
    EXPECT_EQ(+h.uiLoopCounter, +beats[0].uiLoopCounter);
    EXPECT_EQ(h.uiState, UI_STARTING);
  }
  EXPECT_EQ(s.ui.link.counters().resets, 0u);
}

static Bytes fwBegin(uint32_t size, uint32_t crc)
{
  const FwBegin b = {size, crc};
  return bytesOf(b);
}

static Bytes fwData(uint32_t offset, const Bytes& data)
{
  return bytesOf(offset) + data;
}

static Bytes fwStatus(FwCode code) { return {MSG_FW_STATUS, code}; }

TEST(RtifLinkem, loader)
{
  Bench<LoaderStub> s(FIRMWARE_SIZE);
  s.bringUp();
  EXPECT_FALSE(s.ui.link.buildMatch());
  EXPECT_EQ(s.ui.link.peer().role, RT_BOOT);
  for (auto& pipe : s.net.pipe) pipe.cfg.bitErrors = 300;

  for (int round = 0; round < 4; round++) {
    const Bytes fw = pattern(FIRMWARE_SIZE - round, round);
    const uint32_t crc = stubCrc32(fw.data(), fw.size());
    const bool badCrc = round == 1, incomplete = round == 2;
    ASSERT_EQ(s.ask(MSG_FW_BEGIN, fwBegin(fw.size(), crc + badCrc), 5000),
              fwStatus(FW_OK));
    for (size_t pos = 0; pos < fw.size() - incomplete * 224; pos += 224)
      s.sendWhenFree(MSG_FW_DATA, fwData(pos, slice(fw, pos, 224)));
    EXPECT_EQ(s.ask(MSG_FW_END, {}, 5000), fwStatus(badCrc       ? FW_CRC
                                                    : incomplete ? FW_BOUNDS
                                                                 : FW_OK));
    if (!incomplete) {
      EXPECT_EQ(slice(s.image, 0, fw.size()), fw);
    }
  }
  // The heartbeats of the UI are not errors
  EXPECT_EQ(s.rt.link.counters().drops, 0u);
}

// ---- Handshake with losses ----

TEST(RtifLinkem, everySecondHelloLost)
{
  uint32_t worst = 0;
  // Bit 0 and 1: whether the first HELLO of each direction gets lost
  for (int phase = 0; phase < 4; phase++) {
    for (int offset = -199; offset < 200; offset++) {
      Bench<RtStub> s;
      s.net.startMs[offset < 0 ? 0 : 1] = abs(offset);
      s.net.pipe[0].cfg.latencyMs = s.net.pipe[1].cfg.latencyMs = 5;
      int count[2] = {phase & 1, phase >> 1};
      s.net.lose = [&](Direction dir, uint8_t type) {
        return type == MSG_HELLO && count[dir]++ % 2;
      };
      const uint32_t ms = s.net.runUntilUp(5000);
      ASSERT_LE(ms, 2000u) << "phase " << phase << " offset " << offset;
      worst = std::max(worst, ms);
    }
  }
  RecordProperty("worst_ms", worst);
}

TEST(RtifLinkem, randomHelloLoss)
{
  for (int run = 0; run < 300; run++) {
    std::mt19937 rng(run);
    Bench<RtStub> s;
    s.net.startMs[run % 2] = rng() % 200;
    for (auto& pipe : s.net.pipe) pipe.cfg.latencyMs = rng() % 30;
    s.net.lose = [&](Direction, uint8_t type) {
      return type == MSG_HELLO && rng() % 2;
    };
    ASSERT_LT(s.net.runUntilUp(30000), 30000u) << "run " << run;
  }
}

// ---- Link reset ----

// One side gets no ack any more until its link resets
TEST(RtifLinkem, resetFromEachSide)
{
  for (int side = 0; side < 2; side++) {
    for (uint32_t latency : {0, 5, 30}) {
      Bench<RtStub> s;
      for (auto& pipe : s.net.pipe) pipe.cfg.latencyMs = latency;
      s.bringUp();
      Stub& a = side == 0 ? (Stub&)s.ui : (Stub&)s.rt;
      Stub& b = side == 0 ? (Stub&)s.rt : (Stub&)s.ui;
      Observer& seen = side == 0 ? s.rtSeen : s.uiSeen;
      const auto send = [&](Stub& from, uint8_t n) {
        return from.link.send(MSG_PASSTHRU_DATA, &n, 1);
      };
      // Move both streams away from 0
      for (uint8_t n = 0; n < 3; n++) {
        ASSERT_TRUE(send(a, n));
        ASSERT_TRUE(send(b, n));
      }
      s.net.run(200);
      EXPECT_EQ(a.link.peerAck(), 2);
      EXPECT_EQ(b.link.peerAck(), 2);

      s.net.lose = [&](Direction dir, uint8_t) { return dir != side; };
      ASSERT_TRUE(send(a, 3));
      ASSERT_LT(s.net.runUntil(2000, [&] { return !a.link.up(); }), 1500u);
      s.net.lose = nullptr;
      EXPECT_LE(
          s.net.runUntil(
              5000,
              [&] { return s.net.bothUp() && b.link.counters().resets == 1; }),
          1000u)
          << "side " << side << " latency " << latency;
      EXPECT_EQ(a.link.peerAck(), 0xFF);
      EXPECT_EQ(b.link.peerAck(), 0xFF);

      // Everything that is queued from now on arrives, and nothing else
      seen.rel.clear();
      std::vector<std::pair<uint8_t, Bytes>> expected;
      for (uint8_t n = 10; n < 40; n++) {
        ASSERT_LT(s.net.runUntil(1000, [&] { return send(a, n); }), 1000u);
        expected.push_back({MSG_PASSTHRU_DATA, {n}});
      }
      s.net.run(300);
      EXPECT_EQ(seen.rel, expected);
      EXPECT_EQ(a.link.peerAck(), 29);  // the sequence began at 0
      EXPECT_EQ(a.link.counters().resets, 1u);
      EXPECT_EQ(b.link.counters().resets, 1u);
    }
  }
}

TEST(RtifLinkem, resetWithHelloLoss)
{
  for (int phase = 0; phase < 4; phase++) {
    Bench<RtStub> s;
    s.bringUp();
    ASSERT_NE(s.ask(MSG_OWNED_DUMP_REQ, {}), Bytes());
    s.net.lose = [](Direction, uint8_t) { return true; };
    ASSERT_TRUE(s.ui.request(MSG_OWNED_DUMP_REQ, nullptr, 0));
    ASSERT_LT(s.net.runUntil(2000, [&] { return !s.ui.link.up(); }), 1500u);
    EXPECT_FALSE(s.ui.waiting());  // the reset ends the request
    int count[2] = {phase & 1, phase >> 1};
    s.net.lose = [&](Direction dir, uint8_t type) {
      return type == MSG_HELLO && count[dir]++ % 2;
    };
    EXPECT_LE(
        s.net.runUntil(
            5000,
            [&] { return s.net.bothUp() && s.rt.link.counters().resets == 1; }),
        2000u);
    // No message queued after both sides are up is lost
    EXPECT_NE(s.ask(MSG_OWNED_DUMP_REQ, {}), Bytes()) << "phase " << phase;
  }
}

TEST(RtifLinkem, uiRestart)
{
  Bench<RtStub> s;
  s.bringUp();
  s.net.run(1500);
  ASSERT_TRUE(s.rt.uiAlive(s.net.now));

  // Restart without a gap in the heartbeats
  s.ui.cfg.bootId += 0x100;
  s.ui.start(s.net.now);
  s.net.run(10);
  EXPECT_FALSE(s.rt.uiAlive(s.net.now));
  EXPECT_EQ(s.rtSeen.events, (Events{LINK_UP, LINK_DOWN, PEER_RESTART}));
  EXPECT_LT(s.net.runUntilUp(2000), 1000u);
  s.net.run(1500);
  EXPECT_TRUE(s.rt.uiAlive(s.net.now));

  // The UI is killed: loss after 300 ms, at most 50 ms after its heartbeat
  s.net.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  const uint32_t ms =
      s.net.runUntil(1000, [&] { return !s.rt.uiAlive(s.net.now); });
  EXPECT_GE(ms, 249u);
  EXPECT_LE(ms, 310u);
}

// The heartbeats go on, so a link reset alone is no loss of the UI
TEST(RtifLinkem, sessionResetKeepsTheUiAlive)
{
  for (int side = 0; side < 2; side++) {
    Bench<RtStub> s;
    s.bringUp();
    s.net.run(1500);
    ASSERT_TRUE(s.rt.uiAlive(s.net.now));

    // Only the messages of one side get lost, until it resets
    s.net.lose = [](Direction, uint8_t type) {
      return type == MSG_PASSTHRU_DATA;
    };
    Stub& from = side == 0 ? (Stub&)s.ui : (Stub&)s.rt;
    const uint8_t data = 1;
    ASSERT_TRUE(from.link.send(MSG_PASSTHRU_DATA, &data, 1));
    for (int ms = 0; ms < 3000; ms++) {
      s.net.step();
      ASSERT_TRUE(s.rt.uiAlive(s.net.now)) << "side " << side << " ms " << ms;
    }
    const Events expected = {LINK_UP, LINK_DOWN, LINK_UP};
    EXPECT_EQ(s.uiSeen.events, expected);
    EXPECT_EQ(s.rtSeen.events, expected);
  }
}

// ---- Full window and full reply queue ----

// The frames of the RT fill its window because their acks are lost. Requests
// are still executed and acknowledged on arrival, and the answers go first.
TEST(RtifLinkem, windowFullOfUnsolicitedFrames)
{
  Bench<RtStub> s;
  s.bringUp();
  const uint8_t event[] = {OP_REBOOT, 10};
  const auto sendEvent = [&] {
    return s.rt.link.send(MSG_EV_CONFIRM_REQ, event, sizeof(event));
  };
  int events = 0;
  while (sendEvent()) events++;
  ASSERT_EQ(events, 8);

  // Without its ACKs, the UI acknowledges with the b2 of heartbeats only
  s.net.lose = [&](Direction dir, uint8_t) { return dir == RT_TO_UI; };
  s.net.run(5);
  while (sendEvent()) events++;
  ASSERT_EQ(events, 12);  // 4 in the window, 8 in the FIFO

  for (uint8_t token = 0; token < 4; token++)
    ASSERT_TRUE(s.send(MSG_CMD, {CMD_CONFIRM_CANCEL, token}));
  s.net.run(20);
  // Executed on arrival, the answers wait for the window
  EXPECT_EQ(s.rtSeen.rel.size(), 4u);
  EXPECT_EQ(s.rt.link.replyRoom(), 6);
  EXPECT_TRUE(s.uiSeen.rel.empty());

  s.net.lose = nullptr;
  s.net.run(1000);
  ASSERT_EQ(s.uiSeen.rel.size(), 16u);
  for (int i = 0; i < 16; i++) {
    const bool isAnswer = i >= 4 && i < 8;
    EXPECT_EQ(s.uiSeen.rel[i].first,
              isAnswer ? MSG_CMD_RESULT : MSG_EV_CONFIRM_REQ)
        << i;
    if (isAnswer) {
      EXPECT_EQ(s.uiSeen.rel[i].second[0], i - 4);
    }
  }
  EXPECT_EQ(s.uiSeen.events, Events{LINK_UP});
  EXPECT_EQ(s.rtSeen.events, Events{LINK_UP});
}

TEST(RtifLinkem, replyQueueFull)
{
  Bench<RtStub> s;
  s.bringUp();
  s.net.lose = [&](Direction dir, uint8_t) { return dir == RT_TO_UI; };
  // 4 in the window, 10 in the queue
  int replies = 0;
  for (int i = 0; i < 2; i++) {
    for (;; replies++) {
      const uint8_t result[] = {(uint8_t)(100 + replies), STATUS_OK};
      if (!s.rt.link.reply(MSG_CMD_RESULT, result, sizeof(result))) break;
    }
    s.net.run(5);
  }
  ASSERT_EQ(replies, 14);

  ASSERT_TRUE(s.send(MSG_CMD, {CMD_CONFIRM_CANCEL, 1}));
  s.net.run(200);
  EXPECT_TRUE(s.rtSeen.rel.empty());  // not executed
  EXPECT_EQ(s.ui.link.peerAck(), 0xFF);
  EXPECT_GT(s.ui.link.counters().retransmits, 0u);

  // Executed once when an entry is free
  s.net.lose = nullptr;
  s.net.run(1000);
  EXPECT_EQ(s.rtSeen.rel.size(), 1u);
  EXPECT_EQ(s.ui.link.peerAck(), 0);
  ASSERT_EQ(s.uiSeen.rel.size(), 15u);
  for (int i = 0; i < 14; i++) EXPECT_EQ(s.uiSeen.rel[i].second[0], 100 + i);
  EXPECT_EQ(s.uiSeen.rel[14].second[0], 1);
  EXPECT_EQ(s.uiSeen.events, Events{LINK_UP});
}

// ---- Offsets outside of the buffer ----

TEST(RtifLinkem, syncDataOffsets)
{
  for (uint32_t size : {IMAGE_SIZE, MODEL_SIZE, RADIO_SIZE}) {
    SCOPED_TRACE(size);
    Bench<RtStub> s(size);
    s.bringUp();
    const Bytes before = s.image;
    ASSERT_TRUE(s.send(MSG_SYNC_BEGIN, syncBegin(1, size, 0)));
    uint32_t errors = 0;
    for (uint32_t n : {1, 2, 224}) {
      for (uint32_t offset :
           {size - n + 1, size, size + 1, 0x10000 - n, 0xFFFFu}) {
        s.sendWhenFree(MSG_SYNC_DATA, syncData(1, offset, Bytes(n, 0xAA)));
        errors++;
      }
    }
    s.net.run(100);
    EXPECT_EQ(s.rt.rangeErrors, errors);
    EXPECT_EQ(s.image, before);
    s.sendWhenFree(MSG_SYNC_DATA, syncData(1, size - 224, Bytes(224, 0xAA)));
    s.net.run(100);
    EXPECT_EQ(s.rt.rangeErrors, errors);
    EXPECT_EQ(s.image, Bytes(size - 224, 0) + Bytes(224, 0xAA));

    // An image that is larger than the buffer opens no transaction
    ASSERT_TRUE(s.send(MSG_SYNC_BEGIN, syncBegin(2, size + 1, 0)));
    s.sendWhenFree(MSG_SYNC_DATA, syncData(2, 0, Bytes(224, 0xBB)));
    EXPECT_EQ(s.ask(MSG_SYNC_COMMIT, {2, 0}), Bytes());
    EXPECT_EQ(s.image[0], 0);
  }
}

TEST(RtifLinkem, fwDataOffsets)
{
  Bench<LoaderStub> s(FIRMWARE_SIZE);
  s.bringUp();
  const Bytes before = s.image;
  EXPECT_EQ(s.ask(MSG_FW_BEGIN, fwBegin(FIRMWARE_SIZE + 1, 0)),
            fwStatus(FW_BOUNDS));
  EXPECT_EQ(s.ask(MSG_FW_BEGIN, fwBegin(0xFFFFFFFF, 0)), fwStatus(FW_BOUNDS));
  for (uint32_t n : {1, 224}) {
    for (uint32_t offset :
         {FIRMWARE_SIZE - n + 1, 0xFFFFu, 0xFFFFFF00u, 0u - n}) {
      ASSERT_EQ(s.ask(MSG_FW_BEGIN, fwBegin(FIRMWARE_SIZE, 0)),
                fwStatus(FW_OK));
      s.uiSeen.rel.clear();
      ASSERT_TRUE(s.send(MSG_FW_DATA, fwData(offset, Bytes(n, 0xAA))));
      // Dropped without another answer
      ASSERT_TRUE(s.send(MSG_FW_DATA, fwData(0, Bytes(n, 0xAA))));
      s.net.run(100);
      ASSERT_EQ(s.uiSeen.rel.size(), 1u);
      EXPECT_EQ(s.uiSeen.rel[0].second, Bytes{FW_BOUNDS});
    }
  }
  EXPECT_EQ(s.image, before);

  // In sequence, but across the end
  ASSERT_EQ(s.ask(MSG_FW_BEGIN, fwBegin(300, 0)), fwStatus(FW_OK));
  ASSERT_TRUE(s.send(MSG_FW_DATA, fwData(0, Bytes(224, 1))));
  ASSERT_TRUE(s.send(MSG_FW_DATA, fwData(224, Bytes(77, 2))));
  s.net.run(100);
  EXPECT_EQ(s.uiSeen.rel.back().second, Bytes{FW_BOUNDS});
  EXPECT_EQ(s.image, Bytes(224, 1) + Bytes(FIRMWARE_SIZE - 224, 0));
}

TEST(RtifLinkem, configPatchOffsets)
{
  for (uint32_t size : {IMAGE_SIZE, MODEL_SIZE, RADIO_SIZE}) {
    SCOPED_TRACE(size);
    Bench<RtStub> s(size);
    s.bringUp();
    const auto patch = [&](uint16_t offset, uint8_t n) {
      const EvConfigPatch p = {TARGET_MODEL, 1, 1, offset, n};
      const Bytes msg = bytesOf(p) + Bytes(n, 0xAA);
      ASSERT_TRUE(s.rt.link.send(MSG_EV_CONFIG_PATCH, msg.data(), msg.size()));
      s.net.run(50);
    };
    uint32_t errors = 0;
    for (uint32_t n : {1, 192}) {
      for (uint32_t offset : {size - n + 1, 0x10000 - n, 0xFFFFu}) {
        patch(offset, n);
        EXPECT_EQ(s.ui.rangeErrors, ++errors);
      }
    }
    EXPECT_EQ(s.patches, Bytes(size, 0));
    patch(size - 192, 192);
    patch(size, 0);
    EXPECT_EQ(s.ui.rangeErrors, errors);
    EXPECT_EQ(s.patches, Bytes(size - 192, 0) + Bytes(192, 0xAA));
  }
}

// ---- Noise ----

// Numbered messages of random length in both directions. Each arrives at most
// once and unchanged, and without a gap within a session of the receiver.
struct NoiseTest {
  struct Flow {
    Stub* from;
    uint32_t next = 0;      // number of the next message to queue
    uint32_t expected = 0;  // number of the next message to arrive
    uint32_t received = 0;
    uint32_t sessions = 0;
    bool newSession = true;
    bool ok = true;
  };

  Bench<RtStub> s;
  std::mt19937 rng;
  Flow flows[2];  // UI to RT, RT to UI

  explicit NoiseTest(uint32_t seed) : s(IMAGE_SIZE, seed), rng(seed)
  {
    flows[0].from = &s.ui;
    flows[1].from = &s.rt;
    watch(s.rt, flows[0]);
    watch(s.ui, flows[1]);
  }

  static Bytes payload(uint32_t n)
  {
    return bytesOf(n) + pattern(n * 7 % 237, n);
  }

  static void watch(Stub& receiver, Flow& flow)
  {
    receiver.observerCtx = &flow;
    receiver.onAccepted = [](void* ctx, const Msg& m) {
      if (m.type != MSG_PASSTHRU_DATA) return;
      Flow& f = *(Flow*)ctx;
      uint32_t n = 0;
      memcpy(&n, m.p, std::min<size_t>(m.len, 4));
      f.ok &= f.newSession ? n >= f.expected : n == f.expected;
      f.ok &= n < f.next && Bytes(m.p, m.p + m.len) == payload(n);
      f.newSession = false;
      f.expected = n + 1;
      f.received++;
    };
    receiver.onEvent = [](void* ctx, LinkEvent event) {
      if (event != LINK_UP) return;
      ((Flow*)ctx)->newSession = true;
      ((Flow*)ctx)->sessions++;
    };
  }

  void queue(Flow& f)
  {
    const Bytes p = payload(f.next);
    if (f.from->link.send(MSG_PASSTHRU_DATA, p.data(), p.size())) f.next++;
  }

  void run(uint32_t ms, const PipeConfig& noise)
  {
    s.net.pipe[0].cfg = s.net.pipe[1].cfg = noise;
    for (uint32_t i = 0; i < ms; i++) {
      for (Flow& f : flows)
        if (rng() % 16 == 0) queue(f);
      s.net.step();
      ASSERT_TRUE(flows[0].ok && flows[1].ok) << "at " << s.net.now << " ms";
    }

    // Everything arrives once the noise stops
    s.net.pipe[0].cfg = s.net.pipe[1].cfg = PipeConfig();
    s.net.run(3000);
    ASSERT_TRUE(s.net.bothUp());
    for (Flow& f : flows) queue(f);
    s.net.run(500);
    for (const Flow& f : flows) {
      EXPECT_TRUE(f.ok);
      EXPECT_EQ(f.expected, f.next);
    }
  }
};

TEST(RtifLinkem, tenMinutesOfNoise)
{
  NoiseTest t(1);
  PipeConfig noise;
  noise.latencyMs = 2;
  noise.bytesPerMs = 50;
  noise.bitErrors = 100;
  noise.drops = 20;
  noise.garbage = 20;
  t.run(600000, noise);
  EXPECT_GT(t.s.ui.assembler.errors(), 500u);
  EXPECT_GT(t.s.rt.assembler.errors(), 500u);
  for (const auto& f : t.flows) {
    EXPECT_GT(f.next, 30000u);
    EXPECT_EQ(f.sessions, 1u);
    EXPECT_EQ(f.received, f.next);  // no link reset, so nothing was dropped
  }
}

TEST(RtifLinkem, noiseWithLinkResets)
{
  uint32_t sessions = 0;
  for (uint32_t seed = 1; seed <= 5; seed++) {
    NoiseTest t(seed);
    PipeConfig noise;
    noise.latencyMs = 10;
    noise.bytesPerMs = 50;
    noise.bitErrors = 3000;
    noise.drops = 1000;
    noise.garbage = 1000;
    t.run(60000, noise);
    sessions += t.flows[0].sessions;
  }
  EXPECT_GT(sessions, 20u);
}
