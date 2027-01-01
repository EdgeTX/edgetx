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

// Telemetry between a Crossfire module and the Lua scripts of the UI

#include "crossfire_modules.h"
#include "messages.h"
#include "rt_link.h"

using namespace rtif;

static constexpr uint8_t MODULE = 0xEE;  // addresses
static constexpr uint8_t RADIO = 0xEA;
static constexpr uint8_t PARAMETER = 0x2D;  // type of a frame of Lua tools
static constexpr uint8_t ALL_SUBS =
    SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER | SUB_TUN_TELEM_RX;

struct TunnelTest : RtLink {
  CrossfireModules modules{rt};

  TunnelTest() : RtLink("basic")
  {
    connectUi();
    line.run(500);
    for (Bytes& bytes : modules.other) bytes.clear();
    dropped0 = rt.out.messagesDropped;
  }

  uint32_t dropped0;
  uint32_t dropped() const { return rt.out.messagesDropped - dropped0; }

  void send(uint8_t module, const Bytes& frame)
  {
    Bytes payload = {module};
    payload = payload + frame;
    ASSERT_TRUE(ui.link.send(MSG_TUN_TELEM_TX, payload.data(), payload.size()));
  }

  // Module and data of the received frames
  std::vector<Bytes> frames() const
  {
    std::vector<Bytes> result;
    for (const Received& r : all(MSG_TUN_TELEM_RX))
      result.push_back(Bytes(r.msg.payload, r.msg.payload + r.msg.len));
    return result;
  }
};

// ---- To the module

TEST(RtTunnel, FrameToEachModule)
{
  for (uint8_t module : {0, 1}) {
    TunnelTest l;
    const Bytes shortest = crossfireFrame(MODULE, PARAMETER, {});
    const Bytes longest = crossfireFrame(MODULE, PARAMETER, Bytes(60, 0x5A));
    ASSERT_EQ(longest.size(), PROTO_TUNNEL_TX);
    for (const Bytes& frame : {shortest, longest}) {
      l.send(module, frame);
      l.line.run(100);
      EXPECT_EQ(l.modules.other[module], frame);
      EXPECT_TRUE(l.modules.other[1 - module].empty());
      l.modules.other[module].clear();
    }
    EXPECT_EQ(l.dropped(), 0u);
  }
}

// Wrong checksum, length or address
TEST(RtTunnel, WrongFramesAreDropped)
{
  TunnelTest l;
  const Bytes good = crossfireFrame(MODULE, PARAMETER, {1, 2, 3});
  Bytes crc = good, longer = good, shorter = good, address = good;
  crc.back() ^= 1;
  longer[1]++;
  shorter[1]--;
  address[0] = RADIO;
  uint32_t count = 0;
  for (const Bytes& frame :
       {crc, longer, shorter, address, Bytes{MODULE}, Bytes{MODULE, 0},
        Bytes{MODULE, 1, 0}, good + Bytes{0}}) {
    l.send(0, frame);
    l.line.run(100);
    EXPECT_EQ(l.dropped(), ++count);
  }
  EXPECT_TRUE(l.modules.other[0].empty());
  EXPECT_TRUE(l.modules.other[1].empty());
}

TEST(RtTunnel, OnlyToACrossfireModule)
{
  constexpr int MULTI = 6;  // MODULE_TYPE_MULTIMODULE
  TunnelTest l;
  l.rt.calls.push_back({TestCall::MODULE_TYPE, 1, 0, MULTI, {}});
  l.line.run(100);
  l.modules.other[1].clear();
  // Longer than the bytes that a Multi module takes
  const Bytes frame = crossfireFrame(MODULE, PARAMETER, {1, 2, 3, 4, 5, 6});
  l.send(1, frame);
  l.line.run(50);
  EXPECT_EQ(l.dropped(), 1u);
  l.send(0, frame);
  l.line.run(50);
  EXPECT_EQ(l.dropped(), 1u);
  EXPECT_EQ(l.modules.other[0], frame);
}

// The second frame arrives before the mixer has sent the first one
TEST(RtTunnel, OnlyWithACredit)
{
  TunnelTest l;
  EXPECT_EQ(l.ui.slow.telemCredit, 1);
  l.rt.calls.push_back(
      {TestCall::BLOCK_TASK, TestCall::TASK_MIXER, 0, 200, {}});
  const Bytes first = crossfireFrame(MODULE, PARAMETER, {1});
  l.send(0, first);
  l.line.run(50);
  l.send(0, crossfireFrame(MODULE, PARAMETER, {2}));
  l.line.run(100);
  EXPECT_EQ(l.dropped(), 1u);
  EXPECT_EQ(l.ui.slow.telemCredit, 0);
  l.line.run(700);
  EXPECT_EQ(l.modules.other[0], first);
  EXPECT_EQ(l.ui.slow.telemCredit, 1);
}

// Whenever ST_SLOW is built
TEST(RtTunnel, CreditWhileAFrameWaitsShortly)
{
  for (int phase = 0; phase < 100; phase += 20) {
    SCOPED_TRACE(phase);
    TunnelTest l;
    l.line.run(phase);
    l.rt.calls.push_back(
        {TestCall::BLOCK_TASK, TestCall::TASK_MIXER, 0, 30, {}});
    const Bytes frame = crossfireFrame(MODULE, PARAMETER, {1});
    l.send(0, frame);
    for (int ms = 0; ms < 200; ms++) {
      l.line.step();
      ASSERT_EQ(l.ui.slow.telemCredit, 1) << ms;
    }
    EXPECT_EQ(l.modules.other[0], frame);
  }
}

TEST(RtTunnel, DistanceOfFrames)
{
  for (int period : {4, 20}) {
    for (int distance : {10, 50}) {
      SCOPED_TRACE(testing::Message() << period << " " << distance);
      TunnelTest l;
      l.rt.calls.push_back({TestCall::MIXER_PERIOD, 0, 0, period, {}});
      l.line.run(500);
      const Bytes frame = crossfireFrame(MODULE, PARAMETER, {1});
      int channelFrames = l.modules.channelFrames[0];
      int gap = 0, maxGap = 0;
      for (int ms = 0; ms < 1050; ms++) {
        if (ms < 1000 && ms % distance == 0) l.send(0, frame);
        l.line.step();
        gap++;
        if (l.modules.channelFrames[0] == channelFrames) continue;
        channelFrames = l.modules.channelFrames[0];
        maxGap = std::max(maxGap, gap);
        gap = 0;
      }
      // At most one frame with channels in a row is missing
      EXPECT_EQ(maxGap, 2 * period);
      const size_t received = l.modules.other[0].size() / frame.size();
      EXPECT_EQ(received + l.dropped(), 1000u / distance);
      EXPECT_GE(received, 20u);
      if (distance == 10)
        EXPECT_LE(received, 26u);
      else
        EXPECT_EQ(l.dropped(), 0u);
    }
  }
}

// ---- From the module

TEST(RtTunnel, FramesOnlyWhileSubscribed)
{
  TunnelTest l;
  const auto fromModules = [&] {
    l.received.clear();
    l.rt.moduleRx[0] = crossfireFrame(RADIO, PARAMETER, {1, 2, 3});
    l.line.run(100);
    l.rt.moduleRx[1] = crossfireFrame(RADIO, PARAMETER, {4});
    l.line.run(100);
  };
  EXPECT_EQ(l.command(CMD_SUBSCRIBE, ALL_SUBS & ~SUB_TUN_TELEM_RX), STATUS_OK);
  fromModules();
  EXPECT_TRUE(l.frames().empty());
  EXPECT_EQ(l.command(CMD_SUBSCRIBE, ALL_SUBS), STATUS_OK);
  l.received.clear();
  l.line.run(100);
  EXPECT_TRUE(l.frames().empty());
  fromModules();
  // Module, length, type, data
  EXPECT_EQ(l.frames(), std::vector<Bytes>({{0, 5, PARAMETER, 1, 2, 3},
                                            {1, 3, PARAMETER, 4}}));
  EXPECT_EQ(l.command(CMD_SUBSCRIBE, 0), STATUS_OK);
  fromModules();
  EXPECT_TRUE(l.frames().empty());

  // A new session begins without a subscription
  EXPECT_EQ(l.command(CMD_SUBSCRIBE, ALL_SUBS), STATUS_OK);
  l.ui.cfg.bootId += 0x100;
  l.ui.start(l.line.now);
  l.line.run(1000);
  ASSERT_TRUE(l.ui.link.up());
  fromModules();
  EXPECT_TRUE(l.frames().empty());
}

// The link task does not run: what fits is kept complete and in order
TEST(RtTunnel, FullRing)
{
  TunnelTest l;
  EXPECT_EQ(l.command(CMD_SUBSCRIBE, ALL_SUBS), STATUS_OK);
  for (int round = 0; round < 3; round++) {
    l.received.clear();
    l.rt.calls.push_back(
        {TestCall::BLOCK_TASK, TestCall::TASK_LINK, 0, 150, {}});
    std::vector<Bytes> sent;
    for (uint8_t i = 0; i < 6; i++) {
      const Bytes data(50, i);
      l.rt.moduleRx[0] = crossfireFrame(RADIO, PARAMETER, data);
      sent.push_back(Bytes{0, 52, PARAMETER} + data);
      l.line.run(20);
    }
    l.line.run(200);
    sent.resize(4);  // 54 bytes each in the 256
    EXPECT_EQ(l.frames(), sent);
  }
}
