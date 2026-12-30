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

// Packets, additional bytes and protocols of a Multi module

#include "crossfire_modules.h"
#include "messages.h"
#include "multi_module.h"
#include "rt_link.h"

using namespace rtif;

constexpr int INTERNAL = 0, BAY = 1;
constexpr uint8_t MODE_NORMAL = 0, MODE_SCAN = 2, MODE_BIND = 5,
                  MODE_RANGECHECK = 7;
constexpr uint32_t START_TIME = 3000;  // the module can take this long

struct MultiLink : RtLink {
  MultiModule module;
  int port;

  // Without an image the RT starts from the memory
  explicit MultiLink(int multiPort = BAY, int protocol = MULTI_FRSKYX,
                     const char* image = "basic",
                     const RtMemory* memory = nullptr,
                     int cause = STEP_POWER_ON) :
      RtLink(image, memory, cause),
      module(rt.moduleTx[multiPort], rt.moduleRx[multiPort]),
      port(multiPort)
  {
    rt.afterStep = [this] {
      if (rt.out.modules[port].baudrate == 100000) module.step();
    };
    images.calls = {type(TYPE_MULTI), field(FIELD_MULTI_PROTOCOL, protocol)};
    if (image) rt.calls = images.calls;
    // The period of this module, otherwise two long frames have no pause
    rt.calls.push_back({TestCall::MIXER_PERIOD, 0, 0, 7, {}});
  }

  TestCall type(int value) const
  {
    return {TestCall::MODULE_TYPE, (uint8_t)port, 0, value, {}};
  }
  TestCall field(TestField f, int value) const
  {
    return {TestCall::SET_FIELD, (uint8_t)port, f, value, {}};
  }

  uint8_t mode() const { return rt.out.modules[port].mode; }
  bool scans() const { return mode() == MODE_SCAN; }

  // Connected, and the first scan has ended
  void run()
  {
    connectUi();
    line.runUntil(START_TIME + 1000, [&] { return !scans(); });
    line.run(200);
    EXPECT_FALSE(scans());
    module.frames.clear();
    received.clear();
  }

  // The data of the messages with the list
  std::vector<Bytes> list() const
  {
    std::vector<Bytes> result;
    for (const Received& r : all(MSG_EV_MULTI_LIST)) {
      EXPECT_EQ(r.msg.payload[0], port);
      result.emplace_back(r.msg.payload + 1, r.msg.payload + r.msg.len);
    }
    return result;
  }
  std::vector<Bytes> completeList() const
  {
    std::vector<Bytes> result = module.list;
    result.push_back({0xFF});
    return result;
  }
  const std::vector<Bytes> EMPTY = {{0}, {0xFF}};

  std::vector<Bytes> packets() const
  {
    std::vector<Bytes> result;
    for (const Received& r : all(MSG_TUN_TELEM_RX)) {
      EXPECT_EQ(r.msg.payload[0], port);
      result.emplace_back(r.msg.payload + 1, r.msg.payload + r.msg.len);
    }
    return result;
  }

  void sendBytes(const Bytes& bytes)
  {
    const Bytes payload = Bytes{(uint8_t)port} + bytes;
    ASSERT_TRUE(ui.link.send(MSG_TUN_TELEM_TX, payload.data(), payload.size()));
  }

  int setMode(uint8_t value)
  {
    return command(
        CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, (uint8_t)port, value});
  }

  int framesIn(uint32_t ms)
  {
    const size_t before = module.frames.size();
    line.run(ms);
    return module.frames.size() - before;
  }

  void restartLink()
  {
    ui.cfg.bootId++;
    ui.start(line.now);
  }
};

// ---- Packets for the UI

// All types without a subscription
TEST(RtMulti, ForwardedPackets)
{
  for (int port : {INTERNAL, BAY}) {
    MultiLink l(port);
    l.run();
    l.module.statusFlags = -1;
    l.line.run(50);
    l.received.clear();
    for (int type = 0; type < 256; type++) {
      SCOPED_TRACE(type);
      if (type == PACKET_PROTOCOL) continue;
      const Bytes data(30, 1);
      l.module.send(type, data);
      l.line.run(20);
      const bool forwarded = type == 1 || type == 2 || type == 4 ||
                             type == 14 || type == 16 || type == 18;
      const Bytes packet = Bytes{(uint8_t)type, 30} + data;
      EXPECT_EQ(l.packets(),
                forwarded ? std::vector<Bytes>{packet} : std::vector<Bytes>{});
      l.received.clear();
    }
  }
}

TEST(RtMulti, LongestPacket)
{
  MultiLink l;
  l.run();
  l.module.statusFlags = -1;
  l.line.run(50);
  l.received.clear();
  const Bytes data(126, 7);
  l.module.send(16, data);
  l.line.run(50);
  EXPECT_EQ(l.packets(), std::vector<Bytes>{Bytes({16, 126}) + data});
}

// Without the second letter of the header and the type
TEST(RtMulti, OldFormatOfTheStatus)
{
  MultiLink l;
  l.run();
  l.module.statusFlags = -1;
  l.line.run(50);
  l.received.clear();
  l.rt.moduleRx[BAY] = {'M', 5, 0x07, 1, 3, 4, 0};
  l.line.run(50);
  EXPECT_EQ(l.packets(), std::vector<Bytes>({{1, 5, 0x07, 1, 3, 4, 0}}));
}

// The RT itself still uses them
TEST(RtMulti, SensorsOfTheRt)
{
  MultiLink l;
  l.connectUi();
  l.command(CMD_DISCOVER_SENSORS, 1);
  l.run();
  l.rt.calls.push_back({TestCall::NO_SENSORS, 0, 0, 0, {}});
  l.line.run(100);
  Bytes packet(17);
  packet[0] = 50;    // RSSI
  packet[1] = 0x12;  // I2C_ALTITUDE
  l.module.send(PACKET_SPEKTRUM, packet);
  l.line.run(200);
  EXPECT_FALSE(l.all(MSG_EV_CONFIG_PATCH).empty());
}

// ---- Additional bytes

TEST(RtMulti, BytesOnce)
{
  for (int port : {INTERNAL, BAY}) {
    MultiLink l(port);
    l.run();
    std::vector<Bytes> sent;
    for (uint8_t n = 1; n <= PROTO_MULTI_TX; n++) {
      sent.push_back(Bytes(n, n));
      l.sendBytes(sent.back());
      l.line.run(50);
    }
    EXPECT_EQ(l.module.additional(), sent);
    EXPECT_EQ(l.rt.out.messagesDropped, 0u);
    l.sendBytes(Bytes(PROTO_MULTI_TX + 1, 9));
    l.line.run(200);
    EXPECT_EQ(l.rt.out.messagesDropped, 1u);
    EXPECT_EQ(l.module.additional(), sent);
  }
}

// The UI repeats the message
TEST(RtMulti, LostAcknowledgement)
{
  MultiLink l;
  l.run();
  l.sendBytes({1, 2, 3});
  const uint32_t before = l.ui.link.counters().retransmits;
  const uint32_t end = l.line.now + 200;
  l.line.lose = [&](Direction d, uint8_t) {
    return d == RT_TO_UI && l.line.now < end;
  };
  l.line.run(400);
  EXPECT_GT(l.ui.link.counters().retransmits, before);
  EXPECT_EQ(l.module.additional(), std::vector<Bytes>({{1, 2, 3}}));
}

TEST(RtMulti, FullBufferOfTheModule)
{
  MultiLink l;
  l.run();
  l.module.statusFlags = 0x87;
  l.line.run(400);
  l.sendBytes({1, 2});
  l.line.run(500);
  EXPECT_EQ(l.ui.slow.telemCredit, 0);
  EXPECT_TRUE(l.module.additional().empty());
  l.sendBytes({3, 4});  // no room
  l.line.run(100);
  EXPECT_EQ(l.rt.out.messagesDropped, 1u);
  l.module.statusFlags = 0x07;
  l.line.run(400);
  EXPECT_EQ(l.module.additional(), std::vector<Bytes>({{1, 2}}));

  // Dropped after 2 s
  l.module.statusFlags = 0x87;
  l.line.run(400);
  l.sendBytes({5, 6});
  l.line.run(2200);
  EXPECT_EQ(l.ui.slow.telemCredit, 1);
  l.module.statusFlags = 0x07;
  l.line.run(500);
  EXPECT_EQ(l.module.additional().size(), 1u);
}

// A model can change its protocol or its module while bytes wait
TEST(RtMulti, CommitDropsBytes)
{
  MultiLink l;
  l.run();
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  const auto waits = [&](const Bytes& bytes) {
    l.module.statusFlags = 0x87;
    l.line.run(400);
    l.sendBytes(bytes);
    l.line.run(200);
    EXPECT_EQ(l.ui.slow.telemCredit, 0);
  };
  const auto after = [&] {
    l.module.statusFlags = 0x07;
    l.module.frames.clear();
    l.line.run(600);
    return l.module.additional();
  };
  waits({1});
  l.images.set(FIELD_MIX_WEIGHT, 3, 40);  // something else
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  EXPECT_EQ(after(), std::vector<Bytes>({{1}}));

  waits({2});
  l.images.set(FIELD_MULTI_PROTOCOL, BAY, MULTI_CONFIG);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  EXPECT_TRUE(after().empty());

  waits({3});
  l.module.frames.clear();
  EXPECT_EQ(l.push(TARGET_MODEL, TEST_MODEL_ID + 1), SYNC_OK);
  l.line.run(1000);
  EXPECT_TRUE(l.module.additional().empty());
  EXPECT_TRUE(after().empty());
}

// The previous driver runs until the next period of the mixer
TEST(RtMulti, BytesRightAfterAChangeOfTheType)
{
  constexpr uint32_t MULTI_BAUDRATE = 100000;
  MultiLink l;
  l.run();
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.images.set(FIELD_MULTI_PROTOCOL, BAY, 0);  // it has the same bits
  const auto change = [&](int type, const Bytes& bytes) {
    l.rt.calls.push_back(
        {TestCall::BLOCK_TASK, TestCall::TASK_MIXER, 0, 300, {}});
    l.images.calls.push_back(l.type(type));
    EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
    l.sendBytes(bytes);
    l.line.run(50);
  };
  change(TEST_CROSSFIRE, {1, 2, 3});
  EXPECT_EQ(l.rt.out.modules[BAY].baudrate, MULTI_BAUDRATE);
  EXPECT_EQ(l.rt.out.messagesDropped, 1u);
  l.line.run(500);
  EXPECT_NE(l.rt.out.modules[BAY].baudrate, MULTI_BAUDRATE);
  change(TYPE_MULTI, crossfireFrame(0xEE, 0x2D, {1, 2, 3, 4, 5, 6}));
  EXPECT_NE(l.rt.out.modules[BAY].baudrate, MULTI_BAUDRATE);
  EXPECT_EQ(l.rt.out.messagesDropped, 2u);
}

// ---- The byte for the text pages of HoTT

TEST(RtMulti, HottByteInEachFrame)
{
  MultiLink l(BAY, MULTI_HOTT);
  l.run();
  l.sendBytes({0x8F});
  l.line.run(50);
  l.module.frames.clear();
  for (int i = 0; i < 20; i++) {
    l.sendBytes({(uint8_t)(i < 10 ? 0x8F : 0x8D)});
    l.line.run(50);
  }
  EXPECT_EQ(l.module.additional().size(), l.module.frames.size());
  EXPECT_EQ(l.module.additional().front(), Bytes{0x8F});
  EXPECT_EQ(l.module.additional().back(), Bytes{0x8D});
  EXPECT_EQ(l.ui.slow.telemCredit, 1);

  l.module.frames.clear();
  l.line.run(400);
  const size_t frames = l.module.additional().size();
  EXPECT_GT(frames, 0u);
  l.line.run(400);
  EXPECT_EQ(l.module.additional().size(), frames);
  EXPECT_EQ(l.rt.out.messagesDropped, 0u);
}

TEST(RtMulti, HottByteEndsWithTheUi)
{
  MultiLink l(BAY, MULTI_HOTT);
  l.run();
  l.sendBytes({0x8F});
  l.line.run(50);
  l.restartLink();
  l.line.run(300);
  l.module.frames.clear();
  l.line.run(300);
  EXPECT_FALSE(l.module.frames.empty());
  EXPECT_TRUE(l.module.additional().empty());
}

TEST(RtMulti, HottByteOnlyForHott)
{
  MultiLink l(BAY, MULTI_HOTT);
  l.run();
  l.sendBytes({0x8F});
  l.images.set(FIELD_MULTI_PROTOCOL, BAY, MULTI_FRSKYX);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.images.set(FIELD_MULTI_PROTOCOL, BAY, MULTI_HOTT);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.line.run(20);
  l.module.frames.clear();
  l.line.run(200);
  EXPECT_FALSE(l.module.frames.empty());
  EXPECT_TRUE(l.module.additional().empty());
}

// ---- List of protocols

TEST(RtMulti, ListAfterTheStart)
{
  for (int port : {INTERNAL, BAY}) {
    MultiLink l(port);
    l.connectUi();
    l.line.run(500);
    EXPECT_FALSE(l.scans());
    EXPECT_EQ(l.module.asked, Bytes({0xFF, 0, 1, 2, 3}));
    EXPECT_GT(l.framesIn(500), 50);
    // Again in each session, and not without a reason
    for (int i = 0; i < 2; i++) {
      l.received.clear();
      l.restartLink();
      l.line.run(1000);
      EXPECT_EQ(l.list(), l.completeList());
    }
    EXPECT_EQ(l.module.asked.size(), 5u);
  }
}

// The scan does not stop for the UI or for a restart of the module
TEST(RtMulti, NoScanAfterARestartOfTheModule)
{
  MultiLink l;
  l.run();
  l.module.asked.clear();
  EXPECT_EQ(l.command(CMD_RESTART_MODULE, BAY), STATUS_OK);
  l.line.run(1000);
  EXPECT_TRUE(l.module.asked.empty());
  EXPECT_GT(l.framesIn(500), 50);
  EXPECT_TRUE(l.list().empty());
}

TEST(RtMulti, ScanForEachModel)
{
  MultiLink l;
  l.run();
  for (uint32_t id : {1, 2}) {
    l.module.asked.clear();
    l.received.clear();
    l.module.list.back()[1]++;
    EXPECT_EQ(l.push(TARGET_MODEL, TEST_MODEL_ID + id), SYNC_OK);
    l.line.run(1000);
    EXPECT_EQ(l.module.asked.size(), 5u);
    EXPECT_EQ(l.list(), l.completeList());
    EXPECT_GT(l.framesIn(500), 50);
  }
  // Not for another change
  l.module.asked.clear();
  l.images.set(FIELD_MULTI_PROTOCOL, BAY, MULTI_HOTT);
  EXPECT_EQ(l.push(TARGET_MODEL, TEST_MODEL_ID + 2), SYNC_OK);
  l.line.run(500);
  EXPECT_TRUE(l.module.asked.empty());
}

TEST(RtMulti, NoScanOnTheFastPath)
{
  RtMemory memory;
  {
    MultiLink l(BAY, MULTI_FRSKYX, "basic", &memory);
    l.run();
    l.rt.calls.push_back({TestCall::RESET, 0, 0, 0, {}});
    l.rt.step();
    ASSERT_TRUE(l.rt.ended);
  }
  MultiLink l(BAY, MULTI_FRSKYX, nullptr, &memory, STEP_SOFTWARE);
  l.connectUi();
  l.line.run(1000);
  EXPECT_TRUE(l.module.asked.empty());
  EXPECT_FALSE(l.module.frames.empty());
  l.restartLink();
  l.line.run(500);
  EXPECT_TRUE(l.list().empty());
}

TEST(RtMulti, NoScanDuringAHold)
{
  MultiLink l;
  l.run();
  l.module.asked.clear();
  l.images.calls.push_back({TestCall::THROTTLE_WARNING, 0, 0, 1, {}});
  l.rt.in.analogs[TEST_THROTTLE_INPUT] = 2048;
  EXPECT_EQ(l.push(TARGET_MODEL, TEST_MODEL_ID + 1), SYNC_OK);
  l.line.run(4000);
  EXPECT_TRUE(l.module.asked.empty());
  EXPECT_FALSE(l.scans());
  l.rt.in.analogs[TEST_THROTTLE_INPUT] = 0;
  l.line.run(1000);
  EXPECT_EQ(l.list(), l.completeList());
}

TEST(RtMulti, ModuleDoesNotAnswer)
{
  MultiLink l;
  l.module.answersScan = false;
  l.connectUi();
  const uint32_t startMs = l.line.now;
  EXPECT_TRUE(l.scans());
  EXPECT_TRUE(l.list().empty());
  l.line.runUntil(START_TIME + 500, [&] { return !l.scans(); });
  EXPECT_LE(l.line.now - startMs, START_TIME);
  EXPECT_GT(l.framesIn(500), 50);
  EXPECT_EQ(l.list(), l.EMPTY);
}

TEST(RtMulti, ModuleStopsInTheMiddle)
{
  MultiLink l;
  l.module.list[2] = {};  // an answer without data does not count
  l.connectUi();
  l.line.run(500);
  EXPECT_FALSE(l.scans());
  EXPECT_GT(l.framesIn(500), 50);
  l.received.clear();
  l.restartLink();
  l.line.run(500);
  EXPECT_EQ(l.list(), l.EMPTY);
}

// The answers have one byte, so they need no memory
TEST(RtMulti, ModuleAnswersWithoutAnEnd)
{
  MultiLink l;
  l.module.list.assign(256, {5});
  l.connectUi();
  l.line.runUntil(10000, [&] { return !l.scans(); });
  EXPECT_EQ(l.mode(), MODE_NORMAL);
  EXPECT_EQ(l.module.asked.size(), 256u);
  EXPECT_GT(l.framesIn(500), 50);
  l.received.clear();
  l.restartLink();
  l.line.run(500);
  EXPECT_EQ(l.list(), l.EMPTY);
}

static std::vector<Bytes> longList(int n)
{
  std::vector<Bytes> list = {{(uint8_t)n}};
  for (int i = 1; i <= n; i++)
    list.push_back(Bytes{(uint8_t)i, 'A', 0, 0, 119, 1} + Bytes(119, 'a'));
  return list;
}

// 2 bytes for the number, then 126 with the length
TEST(RtMulti, SizeOfTheList)
{
  for (int n : {32, 33}) {
    SCOPED_TRACE(n);
    MultiLink l;
    l.module.list = longList(n);
    l.connectUi();
    l.line.run(2000);
    EXPECT_FALSE(l.scans());
    EXPECT_GT(l.framesIn(500), 50);
    l.received.clear();
    l.restartLink();
    l.line.run(1000);
    EXPECT_EQ(l.list(), n == 32 ? l.completeList() : l.EMPTY);
    EXPECT_EQ(l.ui.link.counters().resets, 0u);
  }
}

TEST(RtMulti, NoMemory)
{
  MultiLink l;
  const auto other = l.type(0);
  l.rt.calls.insert(l.rt.calls.begin() + l.images.calls.size(), other);
  l.connectUi();
  l.rt.calls.push_back({TestCall::NO_MEMORY, 0, 0, 1, {}});
  EXPECT_EQ(l.push(TARGET_MODEL, TEST_MODEL_ID + 1), SYNC_OK);
  EXPECT_TRUE(l.module.asked.empty());
  EXPECT_GT(l.framesIn(500), 50);
  l.received.clear();
  l.restartLink();
  l.line.run(500);
  EXPECT_EQ(l.list(), l.EMPTY);
}

// Before the first answer
TEST(RtMulti, ModelSwitchDuringTheScan)
{
  MultiLink l;
  l.module.answersScan = false;
  l.connectUi();
  ASSERT_TRUE(l.scans());
  EXPECT_EQ(l.push(TARGET_MODEL, TEST_MODEL_ID + 1), SYNC_OK);
  l.module.asked.clear();
  l.module.answersScan = true;
  l.received.clear();
  l.line.run(1000);
  EXPECT_FALSE(l.scans());
  EXPECT_EQ(l.module.asked.size(), 5u);
  EXPECT_EQ(l.list(), l.completeList());
  EXPECT_GT(l.framesIn(500), 50);
}

TEST(RtMulti, OtherTypeDuringTheScan)
{
  constexpr int PXX1 = 2;  // MODULE_TYPE_XJT_PXX1
  constexpr int PXX2 = 3;  // MODULE_TYPE_ISRM_PXX2
  for (int type : {TEST_CROSSFIRE, PXX1, PXX2}) {
    SCOPED_TRACE(type);
    MultiLink l;
    l.module.answersScan = false;
    l.connectUi();
    ASSERT_TRUE(l.scans());
    l.images.set(FIELD_MULTI_PROTOCOL, BAY, 0);  // it has the same bits
    l.images.calls.push_back(l.type(type));
    EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
    EXPECT_EQ(l.mode(), MODE_NORMAL);
    l.line.run(4000);
    EXPECT_EQ(l.mode(), MODE_NORMAL);
    EXPECT_TRUE(l.module.frames.empty());
  }
}

TEST(RtMulti, LinkResetInTheMiddleOfTheList)
{
  MultiLink l;
  l.module.list = longList(30);
  l.run();
  for (size_t part : {1, 10, 30}) {
    SCOPED_TRACE(part);
    l.received.clear();
    l.restartLink();
    l.line.runUntil(1000, [&] { return l.list().size() == part; });
    ASSERT_EQ(l.list().size(), part);
    l.restartLink();
    l.received.clear();
    l.line.run(1000);
    EXPECT_EQ(l.list(), l.completeList());
  }
}

TEST(RtMulti, NewScanWhileTheListIsSent)
{
  MultiLink l;
  l.module.list = longList(30);
  l.run();
  l.startPush(TARGET_MODEL, TEST_MODEL_ID + 1);
  l.line.run(50);
  l.restartLink();
  l.line.runUntil(1000, [&] { return !l.list().empty(); });
  l.line.run(3000);
  // The last list is complete, whatever came before
  std::vector<Bytes> list = l.list();
  const size_t size = l.completeList().size();
  ASSERT_GE(list.size(), size);
  list.erase(list.begin(), list.end() - size);
  EXPECT_EQ(list, l.completeList());
}

// Other messages do not wait for it
TEST(RtMulti, CommandsWhileTheListIsSent)
{
  MultiLink l;
  l.module.list = longList(30);
  l.run();
  l.restartLink();
  l.line.runUntil(1000, [&] { return !l.list().empty(); });
  const uint32_t startMs = l.line.now;
  EXPECT_EQ(l.setMode(MODE_RANGECHECK), STATUS_OK);
  EXPECT_LE(l.line.now - startMs, 50u);
  EXPECT_LT(l.list().size(), 31u);
}

// The list takes half of the 8 places at most
TEST(RtMulti, EventWhileTheListIsSent)
{
  MultiLink l;
  l.module.list = longList(30);
  l.run();
  l.restartLink();
  l.line.runUntil(1000, [&] { return l.list().size() == 5; });
  l.rt.calls.push_back({TestCall::AUDIO_EVENT, 1, 0, 1, {}});
  l.line.runUntil(1000, [&] { return !l.all(MSG_EV_AUDIO).empty(); });
  ASSERT_EQ(l.all(MSG_EV_AUDIO).size(), 1u);
  EXPECT_LE(l.list().size(), 5u + 4);
}

TEST(RtMulti, NoBindDuringTheScan)
{
  MultiLink l;
  l.module.answersScan = false;
  l.connectUi();
  ASSERT_TRUE(l.scans());
  EXPECT_EQ(l.setMode(MODE_BIND), STATUS_EBUSY);
  EXPECT_EQ(l.setMode(MODE_RANGECHECK), STATUS_EBUSY);
  EXPECT_EQ(l.setMode(MODE_NORMAL), STATUS_OK);
  EXPECT_TRUE(l.scans());
  l.line.run(START_TIME);
  EXPECT_EQ(l.setMode(MODE_BIND), STATUS_OK);
  EXPECT_EQ(l.mode(), MODE_BIND);
}
