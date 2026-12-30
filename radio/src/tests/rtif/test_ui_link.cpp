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

// The UI end of the link, connected to an RT end that the tests drive by hand

#include <map>
#include <memory>

#include "link_pair.h"
#include "linkem.h"
#include "rtif/ui/rtif_ui_link.h"

using namespace rtif;

namespace
{

std::vector<uint8_t> played;  // by playEvent()

struct UiEnd {
  UiLink link;
  UiLinkConfig cfg = {};
  uint32_t bootId = UI_ID;

  void start(uint32_t now) { link.start(cfg, bootId, now); }
  void rxByte(uint8_t byte, uint32_t now) { link.rxByte(byte, now); }
  size_t poll(uint8_t* wire, uint32_t now)
  {
    link.update(now);
    return link.tx(wire, now);
  }
};

struct RtEnd {
  End end{RT, RT_ID};
  Assembler assembler;
  std::deque<Bytes> state;  // state messages to send
  bool mute = false;

  void start(uint32_t now) { end.init(now); }

  void rxByte(uint8_t byte, uint32_t now)
  {
    size_t len;
    const uint8_t* msg = assembler.push(byte, len);
    if (msg) end.link.rx(msg, len, now);
  }

  size_t poll(uint8_t* wire, uint32_t now)
  {
    Bytes msg;
    if (!state.empty()) {
      msg = state.front();
      state.pop_front();
    } else {
      msg = end.tx(now);
    }
    if (msg.empty() || mute) return 0;
    return encodeFrame(msg.data(), msg.size(), wire);
  }
};

Bytes inputs(uint32_t keys, uint32_t trims = 0)
{
  StInputsTail tail = {0, keys, trims};
  return Bytes{0} + bytesOf(tail);
}

Bytes eventPlay(int32_t number)
{
  return bytesOf(EvPlayDuration{PLAY_DURATION, number});
}

// Stands for a LINK_RESET between the numbers of sendNumbers()
constexpr int RESET = -1;

bool isPush(uint8_t type)
{
  return type >= MSG_SYNC_BEGIN && type <= MSG_SYNC_COMMIT;
}

struct UiLinkTest : public testing::Test {
  std::unique_ptr<UiEnd> ui = std::make_unique<UiEnd>();
  RtEnd rt;
  Linkem<UiEnd, RtEnd> line{*ui, rt};
  UiLink& link = ui->link;

  void SetUp() override
  {
    played.clear();
    memcpy(ui->cfg.buildId, rt.end.cfg.buildId, sizeof(ui->cfg.buildId));
    ui->cfg.playEvent = [](uint8_t event) { played.push_back(event); };
  }

  void connect()
  {
    line.runUntil(1000, [this] { return link.peer() == UiLink::PEER_UP; });
    ASSERT_EQ(link.peer(), UiLink::PEER_UP);
    line.run(20);
    link.setTunnelCredit(true);
    if (started_) return;
    started_ = true;
    EXPECT_EQ(takeTypes(), Bytes{UiLink::LINK_RESET});  // of start()
  }

  // The types of all entries, without the numbers of sendNumbers()
  Bytes takeTypes()
  {
    Bytes types;
    UiLink::Entry entry;
    while (link.take(entry)) types.push_back(entry.type);
    return types;
  }

  void state(uint8_t type, const Bytes& payload)
  {
    rt.state.push_back(rt.end.unreliable(type, payload));
    ASSERT_FALSE(rt.state.back().empty());
  }

  // The RT forgets the session, as after a restart
  void resetRt()
  {
    rt.end.cfg.bootId += RESTART;
    rt.end.init(line.now);
  }

  // Sends reliable messages with the numbers first to last
  void sendNumbers(int first, int last)
  {
    for (int i = first; i <= last; i++) {
      line.runUntil(100, [this] { return rt.end.link.room() > 0; });
      ASSERT_TRUE(rt.end.send(MSG_EV_PLAY, eventPlay(i)));
    }
  }

  std::vector<int> takeNumbers(int limit = 1000)
  {
    std::vector<int> numbers;
    UiLink::Entry entry;
    while (limit-- && link.take(entry)) {
      if (entry.type == UiLink::LINK_RESET) {
        numbers.push_back(RESET);
        continue;
      }
      EXPECT_EQ(entry.type, MSG_EV_PLAY);
      EvPlayDuration play;
      memcpy(&play, entry.payload, sizeof(play));
      numbers.push_back(+play.seconds);
    }
    return numbers;
  }

  bool request(uint8_t arg) const
  {
    return ui->link.request(CmdOneArg{CMD_DISCOVER_SENSORS, 0, arg});
  }

  // A script writes a sensor
  bool value(uint8_t idx, int32_t value, uint8_t unit = 0)
  {
    return link.requestLatest(
        {CMD_TELEM_VALUE, 0, idx, 0x100, 0, 0, value, unit, 0});
  }

  // The telemetry values that the RT has received since the last call
  std::vector<int> allValues;
  std::vector<int> values()
  {
    std::vector<int> result;
    for (size_t i = answered_; i < rt.end.msgs.size(); i++) {
      if (rt.end.msgs[i].first != MSG_CMD) continue;
      const Bytes& cmd = rt.end.msgs[i].second;
      if (cmd[0] != CMD_TELEM_VALUE) continue;
      CmdTelemValue c;
      memcpy(&c, cmd.data(), sizeof(c));
      result.push_back(+c.value);
    }
    return result;
  }

  void answerAll()
  {
    for (int i : values()) allValues.push_back(i);
    for (; answered_ < rt.end.msgs.size(); answered_++)
      if (rt.end.msgs[answered_].first == MSG_CMD)
        answer(rt.end.msgs[answered_].second[1]);
  }

  // Answers the values, counts them by sensor and keeps the last ones
  void collect(std::map<int, int>& count, std::map<int, int>& last)
  {
    for (auto& msg : rt.end.msgs) {
      if (msg.first != MSG_CMD) continue;
      CmdTelemValue c;
      memcpy(&c, msg.second.data(), sizeof(c));
      count[c.idx]++;
      last[c.idx] = c.value;
      answer(c.token);
    }
    rt.end.msgs.clear();
  }

  int countOf(uint8_t type) const
  {
    int count = 0;
    for (auto& msg : rt.end.msgs) count += msg.first == type;
    return count;
  }

  // Commands that the RT has received since the last call
  std::vector<CmdOneArg> commands()
  {
    std::vector<CmdOneArg> result;
    for (auto& msg : rt.end.msgs) {
      if (msg.first != MSG_CMD) continue;
      CmdOneArg cmd;
      memcpy(&cmd, msg.second.data(), sizeof(cmd));
      result.push_back(cmd);
    }
    rt.end.msgs.clear();
    return result;
  }

  void answer(uint8_t token, uint8_t status = STATUS_OK)
  {
    ASSERT_TRUE(
        rt.end.reply(MSG_CMD_RESULT, bytesOf(CmdResult{token, status})));
  }

  // An image whose bytes tell its number and their place
  static Bytes image(int number, size_t len = 1000)
  {
    Bytes bytes(len);
    for (size_t i = 0; i < len; i++) bytes[i] = number + i + i / 256;
    return bytes;
  }

  bool push(int number, size_t len = 1000)
  {
    const Bytes data = image(number, len);
    return link.push(
        {0, TARGET_MODEL, (uint32_t)number, 7, (uint16_t)len, 0x55},
        data.data());
  }

  // The frames of the pushes that the RT has received since the last call,
  // without the commands between them
  std::vector<std::pair<uint8_t, Bytes>> pushFrames()
  {
    std::vector<std::pair<uint8_t, Bytes>> frames;
    for (auto& msg : rt.end.msgs)
      if (isPush(msg.first)) frames.push_back(msg);
    rt.end.msgs.clear();
    return frames;
  }

  // The number of the image in the last SYNC_BEGIN, its txn goes to txn
  int beginOf(const std::vector<std::pair<uint8_t, Bytes>>& frames,
              uint16_t& txn)
  {
    int number = 0;
    for (auto& frame : frames) {
      if (frame.first != MSG_SYNC_BEGIN) continue;
      SyncBegin begin;
      memcpy(&begin, frame.second.data(), sizeof(begin));
      number = begin.modelId;
      txn = begin.txn;
    }
    return number;
  }

  void acknowledge(uint16_t txn, uint8_t result = SYNC_OK)
  {
    ASSERT_TRUE(
        rt.end.reply(MSG_SYNC_ACK, bytesOf(SyncAck{txn, result, 0x99, 0})));
    line.run(5);
  }

  // The results of the pushes in the queue, RESET for a LINK_RESET
  std::vector<int> pushEnds()
  {
    std::vector<int> ends;
    UiLink::Entry entry;
    while (link.take(entry)) {
      if (entry.type == UiLink::LINK_RESET) ends.push_back(RESET);
      if (entry.type != MSG_SYNC_ACK) continue;
      SyncAck ack;
      memcpy(&ack, entry.payload, sizeof(ack));
      ends.push_back(ack.result);
    }
    return ends;
  }

  // Nothing gets a sequence number while the RT acknowledges nothing
  void blockWindow()
  {
    line.lose = [](Direction dir, uint8_t) { return dir == RT_TO_UI; };
    for (int i = 0; i < 3; i++) ASSERT_TRUE(request(0));
    const uint8_t frame = 1;
    line.run(TUNNEL_MS);
    ASSERT_TRUE(link.sendTunnel(0, &frame, 1));
    line.run(10);
  }

  std::vector<UiLink::Result> results()
  {
    std::vector<UiLink::Result> all;
    UiLink::Result result;
    while (link.takeResult(result)) all.push_back(result);
    return all;
  }

 private:
  size_t answered_ = 0;
  bool started_ = false;
};

std::vector<int> numbers(int first, int last)
{
  std::vector<int> result;
  for (int i = first; i <= last; i++) result.push_back(i);
  return result;
}

}  // namespace

// ---- Queue

TEST_F(UiLinkTest, StateMin)
{
  StateMin state;
  EXPECT_FALSE(link.stateMin(state));
  connect();
  EXPECT_FALSE(link.stateMin(state));
  this->state(MSG_STATE_MIN, bytesOf(StateMin{0, 1, 0, 0, 0}));
  line.run(20);
  ASSERT_TRUE(link.stateMin(state));
  EXPECT_TRUE(state.telemQuiet);
  this->state(MSG_STATE_MIN, bytesOf(StateMin{1, 0, 0, 0, 0}));
  line.run(20);
  ASSERT_TRUE(link.stateMin(state));
  EXPECT_FALSE(state.telemQuiet);
  EXPECT_TRUE(state.rfActive);
  EXPECT_EQ(takeTypes(), Bytes());  // the main loop does not get it

  // The link stays up, but no RT is there
  line.run(STATE_MIN_MS);
  EXPECT_EQ(link.peer(), UiLink::PEER_UP);
  EXPECT_FALSE(link.stateMin(state));

  this->state(MSG_STATE_MIN, bytesOf(StateMin{0, 1, 0, 0, 0}));
  line.run(20);
  EXPECT_TRUE(link.stateMin(state));
  resetRt();
  line.runUntil(1000, [this] { return link.peer() != UiLink::PEER_UP; });
  EXPECT_FALSE(link.stateMin(state));
}

TEST_F(UiLinkTest, StateMinOfAnotherBuild)
{
  rt.end.cfg.buildId[0]++;
  resetRt();
  line.runUntil(1000,
                [this] { return link.peer() == UiLink::PEER_OTHER_BUILD; });
  state(MSG_STATE_MIN, bytesOf(StateMin{0, 1, 0, 0, 0}));
  line.run(20);
  StateMin state;
  EXPECT_TRUE(link.stateMin(state));
}

TEST_F(UiLinkTest, KeepsTheOrderOfArrival)
{
  connect();
  ASSERT_TRUE(rt.end.send(MSG_EV_PLAY, eventPlay(1)));
  line.run(5);
  state(MSG_ST_INPUTS, inputs(0));
  line.run(5);
  ASSERT_TRUE(rt.end.send(MSG_EV_HAPTIC, {2}));
  line.run(5);
  UiLink::Entry entry;
  for (uint8_t type : {MSG_EV_PLAY, MSG_ST_INPUTS, MSG_EV_HAPTIC}) {
    ASSERT_TRUE(link.take(entry));
    EXPECT_EQ(entry.type, type);
  }
  EXPECT_EQ(entry.len, 1);
  EXPECT_EQ(entry.payload[0], 2);
  EXPECT_LT(line.now - entry.ms, 6u);
  EXPECT_FALSE(link.take(entry));
}

TEST_F(UiLinkTest, NoSpaceMeansNoAcknowledgement)
{
  connect();
  sendNumbers(1, UiLink::RELIABLE_ENTRIES + 3);
  line.run(100);
  EXPECT_NE(rt.end.link.peerAck(), rt.end.sent.back().second);
  EXPECT_GT(link.counters().refused, 0u);
  // They arrive as soon as there is space, each once
  EXPECT_EQ(takeNumbers(), numbers(1, UiLink::RELIABLE_ENTRIES));
  line.run(200);
  EXPECT_EQ(rt.end.link.peerAck(), rt.end.sent.back().second);
  EXPECT_EQ(takeNumbers(), numbers(UiLink::RELIABLE_ENTRIES + 1,
                                   UiLink::RELIABLE_ENTRIES + 3));
  EXPECT_EQ(rt.end.link.counters().resets, 0u);
}

TEST_F(UiLinkTest, StateMessagesDoNotTakeTheSpaceOfReliableOnes)
{
  connect();
  for (int i = 0; i < UiLink::STATE_ENTRIES + 5; i++)
    state(MSG_ST_INPUTS, inputs(0));
  line.run(200);
  EXPECT_EQ(link.counters().dropped, 5u);
  sendNumbers(1, UiLink::RELIABLE_ENTRIES);
  line.run(20);
  EXPECT_EQ(link.counters().refused, 0u);

  UiLink::Entry entry;
  for (int i = 0; i < UiLink::STATE_ENTRIES; i++) ASSERT_TRUE(link.take(entry));
  EXPECT_EQ(takeNumbers(), numbers(1, UiLink::RELIABLE_ENTRIES));
  // All places are free again
  state(MSG_ST_INPUTS, inputs(0));
  line.run(5);
  EXPECT_TRUE(link.take(entry));
  EXPECT_EQ(link.counters().dropped, 5u);
}

// The packets of a module come more often than the state
TEST_F(UiLinkTest, TunnelMessagesLeavePlacesForTheState)
{
  connect();
  for (int i = 0; i < UiLink::STATE_ENTRIES; i++)
    state(MSG_TUN_TELEM_RX, Bytes{1, 1, 0});
  line.run(200);
  EXPECT_EQ(link.counters().dropped, UiLink::STATE_ENTRIES / 2u);
  for (int i = 0; i < UiLink::STATE_ENTRIES / 2; i++)
    state(MSG_ST_INPUTS, inputs(0));
  line.run(200);
  EXPECT_EQ(link.counters().dropped, UiLink::STATE_ENTRIES / 2u);
  EXPECT_EQ(takeTypes().size(), UiLink::STATE_ENTRIES + 0u);
}

TEST_F(UiLinkTest, MarksTheEntriesOfANewSession)
{
  connect();
  sendNumbers(1, 1);
  line.run(5);
  resetRt();
  line.run(5);
  connect();
  sendNumbers(2, 2);
  line.run(5);
  UiLink::Entry before, reset, after;
  ASSERT_TRUE(link.take(before));
  ASSERT_TRUE(link.take(reset));
  EXPECT_EQ(reset.type, UiLink::LINK_RESET);
  ASSERT_TRUE(link.take(after));
  EXPECT_EQ(reset.session, after.session);
  EXPECT_NE(before.session, after.session);
}

TEST_F(UiLinkTest, AStartEndsTheOldSession)
{
  connect();
  sendNumbers(1, 1);
  line.run(5);
  ASSERT_TRUE(request(0));
  ui->bootId += RESTART;
  ui->start(line.now);
  EXPECT_EQ(link.peer(), UiLink::PEER_NONE);
  EXPECT_FALSE(request(0));
  resetRt();
  connect();
  sendNumbers(2, 2);
  line.run(5);
  EXPECT_EQ(takeNumbers(), (std::vector<int>{1, RESET, 2}));
  EXPECT_EQ(results().size(), 1u);
}

TEST_F(UiLinkTest, MessagesAboutTheSettingsWaitForTheLoad)
{
  connect();
  Bytes patch(sizeof(EvConfigPatch));
  sendNumbers(1, 1);
  ASSERT_TRUE(rt.end.send(MSG_STATE_SUMMARY, bytesOf(StateSummary{})));
  ASSERT_TRUE(rt.end.send(MSG_EV_CONFIG_PATCH, patch));
  line.run(10);
  state(MSG_ST_INPUTS, inputs(0));
  line.run(10);
  resetRt();
  line.run(5);
  connect();
  ASSERT_TRUE(rt.end.send(MSG_EV_POPUP, {1}));
  sendNumbers(2, 2);
  line.run(20);

  UiLink::Entry entry;
  Bytes types;
  while (link.take(entry, true)) types.push_back(entry.type);
  EXPECT_EQ(types, (Bytes{MSG_EV_PLAY, MSG_ST_INPUTS, MSG_EV_PLAY}));
  EXPECT_FALSE(request(0));
  EXPECT_EQ(takeTypes(), (Bytes{MSG_STATE_SUMMARY, MSG_EV_CONFIG_PATCH,
                                UiLink::LINK_RESET, MSG_EV_POPUP}));
  EXPECT_TRUE(request(0));
}

// ---- What does not wait for the main loop

TEST_F(UiLinkTest, PlaysAnEventAtOnceAndOnce)
{
  connect();
  sendNumbers(1, UiLink::RELIABLE_ENTRIES);
  line.run(20);
  // The acknowledgements get lost, so the RT sends it again
  line.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  ASSERT_TRUE(rt.end.send(MSG_EV_AUDIO, {3}));
  line.run(10);
  EXPECT_EQ(played, std::vector<uint8_t>{3});
  line.run(200);
  EXPECT_GT(rt.end.link.counters().retransmits, 0u);
  line.lose = nullptr;
  line.run(200);
  EXPECT_EQ(rt.end.link.peerAck(), rt.end.sent.back().second);
  EXPECT_EQ(played, std::vector<uint8_t>{3});
}

TEST_F(UiLinkTest, KeysDoNotWaitForTheMainLoop)
{
  connect();
  EXPECT_EQ(link.keys(), 0u);
  state(MSG_ST_INPUTS, inputs(5, 9));
  line.run(3);
  EXPECT_EQ(link.keys(), 5u);
  EXPECT_EQ(link.trims(), 9u);
  state(MSG_ST_INPUTS, inputs(4, 0));
  line.run(3);
  EXPECT_EQ(link.keys(), 4u);
  EXPECT_EQ(link.trims(), 0u);
}

TEST_F(UiLinkTest, ReleasesTheKeysWhenTheLinkIsLost)
{
  connect();
  EXPECT_TRUE(link.lost());
  const uint32_t start = line.now;
  state(MSG_ST_FAST, bytesOf(StFast{}));
  state(MSG_ST_INPUTS, inputs(6, 1));
  line.run(3);
  EXPECT_FALSE(link.lost());
  line.runUntil(1000, [&] { return link.lost(); });
  EXPECT_GE(line.now - start, RT_ALIVE_MS);
  EXPECT_LE(line.now - start, RT_ALIVE_MS + 3);
  EXPECT_EQ(link.keys(), 0u);
  EXPECT_EQ(link.trims(), 0u);

  // One press stays one press: the keys are still held
  state(MSG_ST_FAST, bytesOf(StFast{}));
  state(MSG_ST_INPUTS, inputs(6, 1));
  line.run(3);
  EXPECT_FALSE(link.lost());
  EXPECT_EQ(link.keys(), 0u);
  EXPECT_EQ(link.trims(), 0u);
  // One of them is released
  state(MSG_ST_INPUTS, inputs(4, 0));
  state(MSG_ST_INPUTS, inputs(6, 1));
  line.run(4);
  EXPECT_EQ(link.keys(), 2u);
  EXPECT_EQ(link.trims(), 1u);
  // Only ST_FAST keeps the link alive
  for (int i = 0; i < 40; i++) {
    state(MSG_ST_INPUTS, inputs(0));
    line.run(10);
  }
  EXPECT_TRUE(link.lost());
}

TEST_F(UiLinkTest, HeartbeatGoesOnWithoutTheMainLoop)
{
  connect();
  link.setHeartbeat({UI_RUNNING, 2, 77});
  line.run(60);
  rt.end.msgs.clear();
  line.run(500);
  ASSERT_EQ(rt.end.msgs.size(), 10u);
  for (auto& msg : rt.end.msgs) {
    EXPECT_EQ(msg.first, MSG_UI_HEARTBEAT);
    EXPECT_EQ(msg.second, bytesOf(UiHeartbeat{UI_RUNNING, 2, 77}));
  }
}

// ---- Outputs of the Lua mixer scripts

struct UiLinkLuamix : public UiLinkTest {
  UiHeartbeat heartbeat = {UI_RUNNING, 0, 0};
  bool loopRuns = true;

  void runLoop(uint32_t ms)
  {
    for (uint32_t i = 0; i < ms; i++) {
      if (loopRuns && i % 20 == 0) {
        heartbeat.uiLoopCounter++;
        link.setHeartbeat(heartbeat);
      }
      line.run(1);
    }
  }

  void connect()
  {
    UiLinkTest::connect();
    takeAll();
    runLoop(100);
    rt.end.msgs.clear();
  }

  void takeAll()
  {
    UiLink::Entry entry;
    while (link.take(entry)) {
    }
  }

  void set(uint8_t state)
  {
    const Bytes table = {1, 0, state, 0};
    link.setLuamix(table.data(), table.size());
  }

  // The states in the tables since the last call
  Bytes tables()
  {
    Bytes states;
    for (auto& msg : rt.end.msgs)
      if (msg.first == MSG_LUAMIX_OUT) states.push_back(msg.second[2]);
    rt.end.msgs.clear();
    return states;
  }
};

TEST_F(UiLinkLuamix, AtOnceAndWithEachHeartbeat)
{
  connect();
  set(1);
  runLoop(5);
  EXPECT_EQ(tables(), (Bytes{1}));
  runLoop(500);
  EXPECT_EQ(tables(), Bytes(10, 1));
  for (int i = 0; i < 10; i++) {
    set(1);  // the same
    runLoop(5);
  }
  EXPECT_LE(tables().size(), 1u);
  set(2);
  set(3);
  runLoop(5);
  EXPECT_EQ(tables().back(), 3);
  link.setLuamix(nullptr, 0);
  runLoop(500);
  EXPECT_EQ(tables(), Bytes{});
}

TEST_F(UiLinkLuamix, WhileTheMainLoopRuns)
{
  connect();
  set(1);
  runLoop(100);
  tables();
  loopRuns = false;
  runLoop(4900);
  EXPECT_NEAR(tables().size(), 98, 2);
  runLoop(200);
  tables();
  runLoop(3000);
  EXPECT_EQ(tables(), Bytes{});
  // It continues for a moment
  loopRuns = true;
  runLoop(20);
  loopRuns = false;
  runLoop(4900);
  EXPECT_NEAR(tables().size(), 98, 2);
  runLoop(3000);
  tables();
  runLoop(1000);
  EXPECT_EQ(tables(), Bytes{});
}

TEST_F(UiLinkLuamix, ALinkResetEndsIt)
{
  connect();
  set(1);
  runLoop(100);
  tables();
  rt.end.cfg.bootId += RESTART;
  rt.end.init(line.now);
  line.runUntil(1000, [this] { return link.peer() != UiLink::PEER_UP; });
  line.runUntil(1000, [this] { return link.peer() == UiLink::PEER_UP; });
  ASSERT_EQ(link.peer(), UiLink::PEER_UP);
  runLoop(300);
  EXPECT_EQ(tables(), Bytes{});
  // Not before the main loop knows it
  set(2);
  runLoop(300);
  EXPECT_EQ(tables(), Bytes{});
  takeAll();
  runLoop(300);
  EXPECT_EQ(tables(), Bytes{});
  set(2);
  runLoop(5);
  EXPECT_EQ(tables(), (Bytes{2}));
}

// ---- Requests

TEST_F(UiLinkTest, HoldsTheFifthRequest)
{
  connect();
  for (int i = 0; i < 6; i++) ASSERT_TRUE(request(i % 2));
  line.run(50);
  std::vector<CmdOneArg> sent = commands();
  ASSERT_EQ(sent.size(), 4u);
  EXPECT_EQ(sent[0].arg, 0);
  EXPECT_EQ(sent[1].arg, 1);
  for (int i = 1; i < 4; i++) EXPECT_NE(+sent[i].token, +sent[i - 1].token);

  answer(sent[2].token, STATUS_EBUSY);
  line.run(20);
  EXPECT_EQ(commands().size(), 1u);
  std::vector<UiLink::Result> ended = results();
  ASSERT_EQ(ended.size(), 1u);
  EXPECT_EQ(ended[0].cmdId, CMD_DISCOVER_SENSORS);
  EXPECT_EQ(ended[0].status, STATUS_EBUSY);
}

TEST_F(UiLinkTest, EndsARequestWithoutAnAnswer)
{
  connect();
  for (int i = 0; i < 5; i++) ASSERT_TRUE(request(0));
  line.run(REQUEST_TIMEOUT_MS - 10);
  EXPECT_EQ(results().size(), 0u);
  std::vector<CmdOneArg> sent = commands();
  ASSERT_EQ(sent.size(), 4u);
  line.run(30);
  std::vector<UiLink::Result> ended = results();
  ASSERT_EQ(ended.size(), 4u);
  EXPECT_EQ(ended[0].status, UiLink::Result::NO_ANSWER);
  EXPECT_EQ(commands().size(), 1u);
  // A late answer changes nothing
  answer(sent[0].token);
  line.run(20);
  EXPECT_EQ(results().size(), 0u);
}

TEST_F(UiLinkTest, TheTimeoutCountsFromTheSending)
{
  connect();
  // The window of the link is full: nothing is acknowledged
  line.lose = [](Direction dir, uint8_t) { return dir == RT_TO_UI; };
  for (int i = 0; i < 4; i++) ASSERT_TRUE(request(0));
  line.run(100);
  EXPECT_EQ(commands().size(), 4u);
  line.lose = nullptr;
  line.run(REQUEST_TIMEOUT_MS - 110);
  EXPECT_EQ(results().size(), 0u);
}

TEST_F(UiLinkTest, EveryAcceptedRequestEndsWithAResult)
{
  connect();
  int accepted = 0;
  for (; accepted < UiLink::OPEN_REQUESTS; accepted++) ASSERT_TRUE(request(0));
  line.run(20);
  while (request(0)) accepted++;
  EXPECT_EQ(accepted, UiLink::REQUESTS);

  // The main loop is stopped, and the link is reset
  resetRt();
  line.run(5);
  connect();
  EXPECT_EQ(takeTypes(), Bytes{UiLink::LINK_RESET});
  EXPECT_FALSE(request(0));  // no place for another result
  std::vector<UiLink::Result> ended = results();
  ASSERT_EQ(ended.size(), (size_t)UiLink::REQUESTS);
  for (UiLink::Result& result : ended)
    EXPECT_EQ(result.status, UiLink::Result::NO_ANSWER);
  EXPECT_TRUE(request(0));
}

TEST_F(UiLinkTest, RefusesRequestsWithoutAnRtOfTheSameBuild)
{
  EXPECT_FALSE(request(0));
  rt.end.cfg.buildId[0]++;
  line.runUntil(1000, [&] { return link.peer() != UiLink::PEER_NONE; });
  EXPECT_EQ(link.peer(), UiLink::PEER_OTHER_BUILD);
  EXPECT_FALSE(request(0));
}

TEST_F(UiLinkTest, EndsARequestThatTheRtWouldDrop)
{
  connect();
  EXPECT_TRUE(request(200));
  EXPECT_TRUE(request(1));
  line.run(20);
  std::vector<UiLink::Result> ended = results();
  ASSERT_EQ(ended.size(), 1u);
  EXPECT_EQ(ended[0].status, STATUS_EINVAL);
  EXPECT_EQ(commands().size(), 1u);
}

TEST_F(UiLinkTest, SubscribesAgainAfterAReset)
{
  link.subscribe(SUB_ANAS);
  connect();
  std::vector<CmdOneArg> sent = commands();
  ASSERT_EQ(sent.size(), 1u);
  EXPECT_EQ(sent[0].cmdId, CMD_SUBSCRIBE);
  EXPECT_EQ(sent[0].arg, SUB_ANAS);
  answer(sent[0].token);
  link.subscribe(SUB_ANAS | SUB_TUN_TELEM_RX);
  line.run(20);
  sent = commands();
  ASSERT_EQ(sent.size(), 1u);
  EXPECT_EQ(sent[0].arg, SUB_ANAS | SUB_TUN_TELEM_RX);
  answer(sent[0].token);
  line.run(20);

  resetRt();
  line.run(5);
  connect();
  sent = commands();
  ASSERT_EQ(sent.size(), 1u);
  EXPECT_EQ(sent[0].arg, SUB_ANAS | SUB_TUN_TELEM_RX);
  // No answer
  line.run(REQUEST_TIMEOUT_MS + 20);
  EXPECT_EQ(commands().size(), 1u);
  EXPECT_EQ(results().size(), 0u);
}

TEST_F(UiLinkTest, AResultWaitsForTheMessagesBeforeIt)
{
  connect();
  ASSERT_TRUE(request(1));
  line.run(10);
  const std::vector<CmdOneArg> sent = commands();
  ASSERT_EQ(sent.size(), 1u);
  sendNumbers(1, 1);
  line.run(5);
  answer(sent[0].token);
  line.run(20);
  sendNumbers(2, 2);
  line.run(20);
  EXPECT_EQ(results().size(), 0u);
  EXPECT_EQ(takeNumbers(1), numbers(1, 1));
  std::vector<UiLink::Result> ended = results();
  ASSERT_EQ(ended.size(), 1u);
  EXPECT_EQ(ended[0].arg, 1);
  EXPECT_EQ(takeNumbers(), numbers(2, 2));
}

TEST_F(UiLinkTest, RefusesRequestsUntilTheMainLoopHasSeenTheReset)
{
  connect();
  sendNumbers(1, 1);
  line.run(5);
  EXPECT_TRUE(request(0));
  const uint32_t session = link.session();
  resetRt();
  line.run(5);
  connect();
  EXPECT_NE(link.session(), session);
  sendNumbers(2, 2);
  line.run(5);
  EXPECT_FALSE(request(0));
  EXPECT_FALSE(value(3, 1));
  EXPECT_FALSE(link.luaMayRequest());
  EXPECT_FALSE(push(1));
  EXPECT_EQ(takeNumbers(1), numbers(1, 1));
  EXPECT_FALSE(request(0));
  EXPECT_EQ(takeNumbers(1), numbers(RESET, RESET));
  EXPECT_TRUE(request(0));
  EXPECT_TRUE(value(3, 1));
  EXPECT_TRUE(link.luaMayRequest());
  EXPECT_TRUE(push(1));
  EXPECT_EQ(takeNumbers(), numbers(2, 2));
}

TEST_F(UiLinkTest, TheResetWaitsForAPlaceAndNothingPassesIt)
{
  connect();
  sendNumbers(1, UiLink::RELIABLE_ENTRIES);
  line.run(20);
  resetRt();
  line.run(5);
  connect();
  // The RT has to send these again, and state messages must not pass either
  sendNumbers(1001, 1002);
  state(MSG_ST_INPUTS, inputs(0));
  const uint32_t dropped = link.counters().dropped;
  line.run(20);
  EXPECT_EQ(link.counters().dropped, dropped + 1);
  EXPECT_GT(link.counters().refused, 0u);
  EXPECT_FALSE(request(0));

  EXPECT_EQ(takeNumbers(1), numbers(1, 1));
  line.run(50);
  EXPECT_EQ(takeNumbers(UiLink::RELIABLE_ENTRIES - 1),
            numbers(2, UiLink::RELIABLE_ENTRIES));
  EXPECT_FALSE(request(0));
  EXPECT_EQ(takeNumbers(1), numbers(RESET, RESET));
  EXPECT_TRUE(request(0));
  line.run(200);
  EXPECT_EQ(takeNumbers(), numbers(1001, 1002));
}

TEST_F(UiLinkTest, TheSummaryIsNeverDropped)
{
  connect();
  for (int i = 0; i < UiLink::STATE_ENTRIES; i++)
    state(MSG_ST_INPUTS, inputs(0));
  line.run(200);
  ASSERT_TRUE(rt.end.send(MSG_STATE_SUMMARY, bytesOf(StateSummary{})));
  line.run(20);
  const Bytes types = takeTypes();
  EXPECT_EQ(types.size(), UiLink::STATE_ENTRIES + 1u);
  EXPECT_EQ(types.back(), MSG_STATE_SUMMARY);
}

// ---- Pushes

TEST_F(UiLinkTest, SendsAnImage)
{
  EXPECT_FALSE(push(1));  // no link
  connect();
  rt.end.msgs.clear();
  EXPECT_FALSE(push(1, UiLink::IMAGE_SIZE + 1));
  ASSERT_TRUE(push(1, UiLink::IMAGE_SIZE));
  EXPECT_FALSE(push(2));  // one after the other
  const uint32_t ms =
      line.runUntil(1000, [this] { return countOf(MSG_SYNC_COMMIT); });
  EXPECT_LE(ms, 250u);

  const auto frames = pushFrames();
  ASSERT_EQ(frames.size(), 30u);
  ASSERT_EQ(frames[0].first, MSG_SYNC_BEGIN);
  SyncBegin begin;
  memcpy(&begin, frames[0].second.data(), sizeof(begin));
  EXPECT_EQ(begin.target, TARGET_MODEL);
  EXPECT_EQ(+begin.modelId, 1u);
  EXPECT_EQ(+begin.patchSeqSeen, 7);
  EXPECT_EQ(+begin.len, UiLink::IMAGE_SIZE);
  EXPECT_EQ(+begin.crc32, 0x55u);
  Bytes received;
  for (size_t i = 1; i < frames.size() - 1; i++) {
    ASSERT_EQ(frames[i].first, MSG_SYNC_DATA);
    SyncData data;
    memcpy(&data, frames[i].second.data(), sizeof(data));
    EXPECT_EQ(+data.txn, +begin.txn);
    EXPECT_EQ(+data.offset, received.size());
    received.insert(received.end(), frames[i].second.begin() + sizeof(data),
                    frames[i].second.end());
  }
  EXPECT_EQ(received, image(1, UiLink::IMAGE_SIZE));
  EXPECT_EQ(frames.back().first, MSG_SYNC_COMMIT);
  EXPECT_EQ(frames.back().second, bytesOf(SyncCommit{begin.txn}));

  EXPECT_FALSE(push(2));
  EXPECT_EQ(pushEnds(), std::vector<int>{});
  acknowledge(begin.txn, SYNC_STALE);
  EXPECT_EQ(pushEnds(), std::vector<int>{SYNC_STALE});
  EXPECT_TRUE(push(2));
}

TEST_F(UiLinkTest, APushIsOneOfTheOpenRequests)
{
  connect();
  for (int i = 0; i < 6; i++) ASSERT_TRUE(request(0));
  line.run(20);
  const std::vector<CmdOneArg> open = commands();
  ASSERT_EQ(open.size(), 4u);
  ASSERT_TRUE(push(1));
  line.run(100);
  EXPECT_EQ(countOf(MSG_SYNC_BEGIN), 0);
  // It goes before the held requests
  answer(open[0].token);
  line.run(100);
  EXPECT_EQ(countOf(MSG_SYNC_COMMIT), 1);
  EXPECT_EQ(countOf(MSG_CMD), 0);
  // Commands go while it waits for its end
  answer(open[1].token);
  line.run(20);
  EXPECT_EQ(countOf(MSG_CMD), 1);
  uint16_t txn;
  ASSERT_EQ(beginOf(pushFrames(), txn), 1);
  acknowledge(txn);
  line.run(20);
  EXPECT_EQ(countOf(MSG_CMD), 1);
}

TEST_F(UiLinkTest, CommandsGoBetweenTheFramesOfAPush)
{
  connect();
  rt.end.msgs.clear();
  ASSERT_TRUE(push(1, UiLink::IMAGE_SIZE));
  line.run(30);
  ASSERT_TRUE(request(0));
  line.run(30);
  EXPECT_EQ(countOf(MSG_CMD), 1);
  EXPECT_EQ(countOf(MSG_SYNC_COMMIT), 0);
}

TEST_F(UiLinkTest, ALateAnswerIsNotThatOfTheNextPush)
{
  connect();
  ASSERT_TRUE(push(1));
  uint32_t begun = 0;
  line.runUntil(100, [&] { return countOf(MSG_SYNC_BEGIN); });
  begun = line.now;
  uint16_t first, second;
  line.run(100);
  ASSERT_EQ(beginOf(pushFrames(), first), 1);
  // An answer without a push that has this number
  acknowledge(first + 1);
  EXPECT_EQ(pushEnds(), std::vector<int>{});

  line.run(begun + PUSH_TIMEOUT_MS - 10 - line.now);
  EXPECT_EQ(pushEnds(), std::vector<int>{});
  line.run(20);
  EXPECT_EQ(pushEnds(), std::vector<int>{UiLink::PUSH_TIMEOUT});
  acknowledge(first);
  EXPECT_EQ(pushEnds(), std::vector<int>{});
  ASSERT_TRUE(push(2));
  line.run(100);
  ASSERT_EQ(beginOf(pushFrames(), second), 2);
  EXPECT_NE(first, second);
  acknowledge(first);
  EXPECT_EQ(pushEnds(), std::vector<int>{});
  acknowledge(second);
  EXPECT_EQ(pushEnds(), std::vector<int>{SYNC_OK});
}

TEST_F(UiLinkTest, KeepsTheDistanceBetweenPushes)
{
  connect();
  uint32_t lastMs = 0;
  int count = 0;
  uint16_t txn;
  for (int ms = 0; ms < 2000; ms++) {
    push(1, 10);
    line.run(1);
    if (countOf(MSG_SYNC_BEGIN)) {
      if (count++) {
        EXPECT_GE(line.now - lastMs, PUSH_MS - 1);
      }
      lastMs = line.now;
      line.runUntil(50, [this] { return countOf(MSG_SYNC_COMMIT); });
      beginOf(pushFrames(), txn);
      acknowledge(txn);
      pushEnds();
    }
  }
  EXPECT_GE(count, 7);
}

TEST_F(UiLinkTest, APushThatEndsDropsItsOtherFrames)
{
  connect();
  ASSERT_TRUE(push(1, UiLink::IMAGE_SIZE));
  std::vector<int> ends;
  // The RT is busy and takes a frame only every 100 ms
  uint32_t takenMs = 0;
  rt.end.accept = [&](const Msg& m) {
    if (!isPush(m.type)) return true;
    if (line.now - takenMs < 100) return false;
    takenMs = line.now;
    return true;
  };
  line.runUntil(PUSH_TIMEOUT_MS + 500, [&] {
    ends = pushEnds();
    return !ends.empty();
  });
  EXPECT_EQ(ends, std::vector<int>{UiLink::PUSH_TIMEOUT});
  EXPECT_LT(countOf(MSG_SYNC_DATA), 25);
  rt.end.msgs.clear();
  rt.end.accept = nullptr;
  line.run(300);
  // Only those that had a sequence number
  EXPECT_EQ(countOf(MSG_SYNC_COMMIT), 0);
  EXPECT_LE(pushFrames().size(), 4u);
  EXPECT_EQ(rt.end.link.counters().resets, 0u);
}

TEST_F(UiLinkTest, ALinkResetEndsAPush)
{
  connect();
  struct {
    const char* name;
    uint8_t reached;  // the reset comes after this frame
  } const cases[] = {{"held", 0},
                     {"transfer", MSG_SYNC_DATA},
                     {"answer missing", MSG_SYNC_COMMIT}};
  for (auto& c : cases) {
    SCOPED_TRACE(c.name);
    line.run(PUSH_MS);
    rt.end.msgs.clear();
    for (int i = 0; !c.reached && i < UiLink::OPEN_REQUESTS; i++)
      ASSERT_TRUE(request(0));
    line.run(10);
    ASSERT_TRUE(push(1, UiLink::IMAGE_SIZE));
    line.runUntil(500, [&] { return !c.reached || countOf(c.reached); });
    ASSERT_EQ(countOf(MSG_SYNC_BEGIN), c.reached ? 1 : 0);
    ASSERT_EQ(countOf(MSG_SYNC_COMMIT), c.reached == MSG_SYNC_COMMIT);

    resetRt();
    rt.end.msgs.clear();
    line.run(5);
    connect();
    line.run(500);
    EXPECT_EQ(pushFrames().size(), 0u);
    EXPECT_FALSE(push(2));
    EXPECT_EQ(pushEnds(), std::vector<int>{RESET});
    ASSERT_TRUE(push(2));
    line.run(100);
    uint16_t txn;
    ASSERT_EQ(beginOf(pushFrames(), txn), 2);
    acknowledge(txn);
    EXPECT_EQ(pushEnds(), std::vector<int>{SYNC_OK});
    results();
  }
}

// ---- Another model

static bool isTimer(const uint8_t* cmd)
{
  return cmd[offsetof(Cmd, cmdId)] == CMD_TIMER;
}

TEST_F(UiLinkTest, AnotherModelEndsWhatIsHeldForTheOldOne)
{
  connect();
  auto timer = [this](uint8_t idx) {
    return link.request(CmdTimer{CMD_TIMER, 0, TIMER_OP_RESET, idx, 0});
  };
  EXPECT_FALSE(link.endForOldModel(isTimer));
  ASSERT_TRUE(timer(0));
  for (int i = 0; i < 3; i++) ASSERT_TRUE(request(0));
  line.run(20);
  const std::vector<CmdOneArg> open = commands();
  ASSERT_EQ(open.size(), 4u);
  ASSERT_TRUE(timer(1));
  ASSERT_TRUE(request(1));
  ASSERT_TRUE(timer(2));
  ASSERT_TRUE(push(1));
  EXPECT_TRUE(link.endForOldModel(isTimer));
  EXPECT_FALSE(link.endForOldModel(isTimer));
  EXPECT_EQ(results().size(), 2u);
  // The place is free again
  ASSERT_TRUE(push(2));
  for (auto& cmd : open) answer(cmd.token);
  line.run(100);
  int others = 0;
  for (auto& msg : rt.end.msgs) {
    if (msg.first != MSG_CMD) continue;
    EXPECT_FALSE(isTimer(msg.second.data()));
    others++;
  }
  EXPECT_EQ(others, 1);
  uint16_t txn;
  ASSERT_EQ(beginOf(pushFrames(), txn), 2);

  // This one goes to its end
  EXPECT_FALSE(link.endForOldModel(isTimer));
  EXPECT_FALSE(push(3));
  acknowledge(txn);
  EXPECT_EQ(pushEnds(), std::vector<int>{SYNC_OK});
}

TEST_F(UiLinkTest, AnotherModelEndsAPushThatWaitsInTheLink)
{
  connect();
  blockWindow();
  ASSERT_TRUE(push(1));
  line.run(10);
  EXPECT_TRUE(link.endForOldModel(isTimer));
  ASSERT_TRUE(push(2));
  line.lose = nullptr;
  line.run(200);
  ASSERT_EQ(link.peer(), UiLink::PEER_UP);
  EXPECT_EQ(countOf(MSG_SYNC_BEGIN), 1);
  uint16_t txn;
  EXPECT_EQ(beginOf(pushFrames(), txn), 2);
}

// ---- Telemetry values of scripts

TEST_F(UiLinkTest, ALaterValueTakesThePlaceOfAHeldOne)
{
  connect();
  for (int i = 0; i < UiLink::OPEN_REQUESTS; i++) ASSERT_TRUE(request(0));
  line.run(20);
  const std::vector<CmdOneArg> open = commands();
  ASSERT_TRUE(value(1, 10));
  ASSERT_TRUE(value(2, 20));
  ASSERT_TRUE(value(1, 11, 5));  // another unit: part of the same item
  ASSERT_TRUE(value(1, 12));
  ASSERT_TRUE(link.request(CmdTelem{CMD_TELEM, 0, TELEM_OP_CLEAR, 1}));
  ASSERT_TRUE(value(1, 13));  // must not pass the command
  ASSERT_TRUE(value(1, 14));
  ASSERT_TRUE(link.request(Cmd{CMD_FLIGHT_RESET, 0}));  // nor this one
  ASSERT_TRUE(value(1, 15));
  ASSERT_TRUE(value(2, 21));
  for (auto& cmd : open) answer(cmd.token);
  line.run(20);
  EXPECT_EQ(values(), (std::vector<int>{12, 20, 11}));
  for (int i = 0; i < 4; i++) {
    answerAll();
    line.run(20);
  }
  EXPECT_EQ(allValues, (std::vector<int>{12, 20, 11, 14, 15, 21}));
  // Each accepted command that was not replaced has one result
  EXPECT_EQ(results().size(), 4u + 8u);
}

TEST_F(UiLinkTest, AScriptThatWritesTooFast)
{
  connect();
  // 99 sensors in each cycle of 50 ms, the RT answers every 10 ms
  std::map<int, int> count, last;
  int written = 0;
  const uint8_t frame[] = {1, 2, 3};
  int frames = 0;
  for (int cycle = 0; cycle < 200; cycle++) {
    written = cycle;
    for (int i = 0; i < PROTO_SENSORS; i++) ASSERT_TRUE(value(i, cycle));
    for (int i = 0; i < 5; i++) {
      frames += link.sendTunnel(1, frame, sizeof(frame));
      line.run(10);
      collect(count, last);
      results();
    }
  }
  for (int i = 0; i < 100; i++) {
    line.run(10);
    collect(count, last);
    results();
  }
  int least = 200;
  for (int i = 0; i < PROTO_SENSORS; i++) {
    EXPECT_EQ(last[i], written) << i;
    least = std::min(least, count[i]);
  }
  // Fair: none of them waits for the others for ever
  EXPECT_GE(least, 200 * 20 / PROTO_SENSORS * 9 / 10);
  // Nor the frames for a module: 15 to 20 per second in these 10 s
  EXPECT_GE(frames, 150);
}

TEST_F(UiLinkTest, ScriptsLeavePlacesForTheMenus)
{
  connect();
  int accepted = 0;
  while (link.luaMayRequest()) {
    ASSERT_TRUE(request(0));
    accepted++;
  }
  EXPECT_EQ(accepted, UiLink::LUA_REQUESTS);
  // Results that the main loop has not taken count too
  line.run(REQUEST_TIMEOUT_MS + 50);
  EXPECT_FALSE(link.luaMayRequest());
  for (int i = 0; i < 16; i++) EXPECT_TRUE(request(1));
  EXPECT_FALSE(link.luaMayRequest());
}

// A script asks again as soon as it has an answer, and does not look at the
// result of the call
TEST_F(UiLinkTest, ATunnelFrameWaitsForDistanceAndCredit)
{
  const uint8_t frame[] = {1, 2, 3};
  auto send = [&] { return link.sendTunnel(1, frame, sizeof(frame)); };
  connect();
  ASSERT_TRUE(send());
  line.run(10);
  ASSERT_EQ(countOf(MSG_TUN_TELEM_TX), 1);
  EXPECT_TRUE(link.tunnelReady());
  EXPECT_TRUE(send());
  EXPECT_FALSE(link.tunnelReady());
  EXPECT_FALSE(send());
  line.run(TUNNEL_MS - 20);
  EXPECT_EQ(countOf(MSG_TUN_TELEM_TX), 1);
  line.run(20);
  EXPECT_EQ(countOf(MSG_TUN_TELEM_TX), 2);

  link.setTunnelCredit(false);
  EXPECT_TRUE(send());
  line.run(2 * TUNNEL_MS);
  EXPECT_EQ(countOf(MSG_TUN_TELEM_TX), 2);
  link.setTunnelCredit(true);
  line.run(10);
  EXPECT_EQ(countOf(MSG_TUN_TELEM_TX), 3);

  // Another model: the waiting one is not for its module
  EXPECT_TRUE(send());
  link.resetTunnel();
  link.setTunnelCredit(true);
  line.run(2 * TUNNEL_MS);
  EXPECT_EQ(countOf(MSG_TUN_TELEM_TX), 3);
  EXPECT_TRUE(link.tunnelReady());
}

// ---- Messages without an acknowledgement

TEST_F(UiLinkTest, ReportsActivityTwicePerSecondAtMost)
{
  connect();
  line.run(ACTIVITY_MS);
  rt.end.msgs.clear();
  line.run(ACTIVITY_MS);
  EXPECT_EQ(countOf(MSG_UI_ACTIVITY), 0);
  link.reportActivity();
  line.run(3);
  EXPECT_EQ(countOf(MSG_UI_ACTIVITY), 1);
  for (int i = 0; i < 99; i++) {
    link.reportActivity();
    line.run(20);
  }
  EXPECT_GE(countOf(MSG_UI_ACTIVITY), 4);
  EXPECT_LE(countOf(MSG_UI_ACTIVITY), 5);
}

TEST_F(UiLinkTest, KeepsTheDistanceBetweenTunnelFrames)
{
  const Bytes frame = {1, 2, 3};
  auto send = [&] { return link.sendTunnel(1, frame.data(), frame.size()); };
  EXPECT_FALSE(send());  // no link
  connect();
  line.run(TUNNEL_MS);
  rt.end.msgs.clear();
  EXPECT_TRUE(link.tunnelReady());
  uint8_t tooLong[PROTO_TUNNEL_TX + 1] = {};
  EXPECT_FALSE(link.sendTunnel(1, tooLong, sizeof(tooLong)));
  EXPECT_TRUE(send());
  EXPECT_FALSE(send());  // not sent yet
  line.run(10);
  ASSERT_EQ(countOf(MSG_TUN_TELEM_TX), 1);
  for (auto& msg : rt.end.msgs) {
    if (msg.first != MSG_TUN_TELEM_TX) continue;
    EXPECT_EQ(msg.second, Bytes{1} + frame);
  }
  int sent = 0;
  uint32_t lastMs = line.now - TUNNEL_MS;
  rt.end.msgs.clear();
  for (int ms = 0; ms < 1000; ms++) {
    send();
    line.run(1);
    if (!countOf(MSG_TUN_TELEM_TX)) continue;
    rt.end.msgs.clear();
    // The bytes of the line can move it by 1 ms
    EXPECT_GE(line.now - lastMs, TUNNEL_MS - 1);
    sent++;
    lastMs = line.now;
  }
  EXPECT_GE(sent, 18);
  // The link reset drops a waiting one
  line.run(TUNNEL_MS);
  ASSERT_TRUE(send());
  resetRt();
  ui->bootId += RESTART;
  ui->start(line.now);
  rt.end.msgs.clear();
  connect();
  line.run(20);
  EXPECT_EQ(countOf(MSG_TUN_TELEM_TX), 0);
}
