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

// The link task of the RT: handshake, answers, supervision of the UI

#include <random>

#include "rt_link.h"

using namespace rtif;

TEST(RtLinkTask, SilentUntilTheFirstByte)
{
  RtProcess rt;
  for (int i = 0; i < 3000; i++) {
    rt.step();
    ASSERT_TRUE(rt.tx.empty()) << i;
  }
  rt.step({0});
  rt.run(1);
  EXPECT_FALSE(rt.tx.empty());
}

TEST(RtLinkTask, ComesUp)
{
  RtLink l;
  l.connect();
  EXPECT_LE(l.line.now, 100u);
  EXPECT_TRUE(l.ui.link.buildMatch());
  const Hello& hello = l.ui.link.peer();
  EXPECT_EQ(hello.role, RT);
  EXPECT_EQ(hello.boardId, 0x7F01);
  EXPECT_NE(hello.bootId >> 8, 0u);
  EXPECT_EQ(hello.resetCause, STEP_POWER_ON);
  EXPECT_EQ(hello.imageValid, 0);
  EXPECT_EQ(hello.entry, ENTRY_APP);
}

// The state message with a fixed layout, twice per second
TEST(RtLinkTask, SendsStateMin)
{
  RtLink l;
  l.connect();
  l.line.run(3000);
  l.received.clear();
  l.line.run(5000);
  EXPECT_NEAR(l.all(MSG_STATE_MIN).size(), 10, 1);
  EXPECT_EQ(l.ui.state.reserved, 0);
  EXPECT_TRUE(l.ui.state.telemQuiet);
  EXPECT_EQ(l.ui.state.usbPower, 0);
}

TEST(RtLinkTask, UiLinkComesAfterOneSecond)
{
  RtLink l;
  l.connect();
  const uint32_t ms =
      l.line.runUntil(2000, [&] { return l.rt.out.uiLink != 0; });
  EXPECT_GE(ms, 1000u);
  EXPECT_LE(ms, 1100u);
  l.line.run(5000);
  EXPECT_TRUE(l.rt.out.uiLink);
}

// Returns the time until the RT notices that the UI is gone
static uint32_t untilLost(RtLink& l)
{
  return l.line.runUntil(10000, [&] { return !l.rt.out.uiLink; });
}

TEST(RtLinkTask, UiLinkEndsWithoutHeartbeats)
{
  RtLink l;
  l.connectUi();
  l.line.lose = [](Direction, uint8_t type) {
    return type == MSG_UI_HEARTBEAT;
  };
  const uint32_t ms = untilLost(l);
  EXPECT_GE(ms, 250u);
  EXPECT_LE(ms, 320u);

  l.line.lose = nullptr;
  EXPECT_GE(l.line.runUntil(3000, [&] { return l.rt.out.uiLink != 0; }), 1000u);
  EXPECT_TRUE(l.rt.out.uiLink);
}

TEST(RtLinkTask, UiLinkEndsWhenTheMainLoopHangs)
{
  RtLink l;
  l.connectUi();
  l.ui.loopRuns = false;
  const uint32_t ms = untilLost(l);
  EXPECT_GE(ms, 4900u);
  EXPECT_LE(ms, 5100u);
}

TEST(RtLinkTask, UiLinkEndsWhenTheUiRestarts)
{
  RtLink l;
  l.connectUi();
  l.ui.cfg.bootId += 0x100;
  l.ui.start(l.line.now);
  EXPECT_LE(untilLost(l), 50u);
  EXPECT_GE(l.line.runUntil(3000, [&] { return l.rt.out.uiLink != 0; }), 950u);
  EXPECT_TRUE(l.rt.out.uiLink);
}

TEST(RtLinkTask, AnotherBuildGetsOnlyFrozenMessages)
{
  RtLink l;
  l.ui.cfg.buildId[0] ^= 1;
  l.connectUi(false);
  l.rt.calls.push_back({TestCall::AUDIO_EVENT, 5, 0, 2, {}});
  l.line.run(3000);
  EXPECT_EQ(l.rt.out.eventsDropped, 2u);
  for (const RtLink::Received& r : l.received)
    EXPECT_TRUE(r.msg.type == MSG_STATE_MIN || r.msg.type == MSG_PONG)
        << (int)r.msg.type;
  EXPECT_GE(l.all(MSG_STATE_MIN).size(), 5u);
  l.line.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  EXPECT_LE(untilLost(l), 320u);
}

static void sendCmd(RtLink& l, uint8_t cmdId, uint8_t token)
{
  const CmdOneArg cmd = {cmdId, token, 0};
  EXPECT_TRUE(l.ui.request(MSG_CMD, &cmd, sizeof(cmd)));
}

TEST(RtLinkTask, AnswersRequests)
{
  RtLink l;
  l.connectUi();

  sendCmd(l, CMD_RESTART_MODULE, 7);
  EXPECT_TRUE(l.ui.passthruOpen(8, 0, 57600));
  EXPECT_TRUE(l.ui.request(MSG_OWNED_DUMP_REQ, nullptr, 0));
  const FwBegin begin = {1000, 0};
  EXPECT_TRUE(l.ui.request(MSG_FW_BEGIN, &begin, sizeof(begin)));
  l.line.run(100);

  EXPECT_EQ(l.ui.waiting(), 0);
  EXPECT_EQ(l.ui.timeouts, 0u);
  EXPECT_EQ(l.result(7), STATUS_PRECONDITION);  // the pulses are off
  EXPECT_EQ(l.result(8), STATUS_EINVAL);        // not a baud rate of the board
  EXPECT_TRUE(l.ui.dumpComplete);
  EXPECT_EQ(l.ui.dumpCount, 0);
  ASSERT_EQ(l.all(MSG_FW_STATUS).size(), 1u);
  EXPECT_EQ(RtLink::as<FwStatus>(l.all(MSG_FW_STATUS)[0]).code, FW_USE_LOADER);
}

// The UI recognises a new start of the RT only by it
TEST(RtLinkTask, BootIdDependsOnTheNoiseOfTheInputs)
{
  uint32_t ids[2];
  for (int i = 0; i < 2; i++) {
    RtLink l;
    l.line.startMs[0] = 100;
    l.rt.in.analogs[3] = 2048 + i;
    l.connect();
    ids[i] = l.ui.link.peer().bootId >> 8;
  }
  EXPECT_NE(ids[0], ids[1]);
}

// 4 replies are in flight and 10 in the queue, the rest waits on the UI. The
// commands from FIRST_POSSIBLE on are carried out, also those that find it
// full.
TEST(RtLinkTask, RepeatsRequestsWhenItsReplyQueueIsFull)
{
  constexpr uint8_t COMMANDS = 20, FIRST_POSSIBLE = 10;
  RtLink l;
  l.connectUi();
  l.line.lose = [](Direction dir, uint8_t type) {
    return dir == RT_TO_UI && type == MSG_CMD_RESULT;
  };
  uint8_t sent = 0;
  for (int ms = 0; ms < 500; ms++) {
    const uint8_t id =
        sent < FIRST_POSSIBLE ? CMD_RESTART_MODULE : CMD_SUBSCRIBE;
    CmdOneArg cmd = {id, sent, 0};
    if (sent < COMMANDS && l.ui.link.send(MSG_CMD, &cmd, sizeof(cmd))) sent++;
    l.line.step();
  }
  EXPECT_EQ(sent, COMMANDS);
  EXPECT_TRUE(l.ui.link.send(MSG_OWNED_DUMP_REQ, nullptr, 0));
  EXPECT_TRUE(l.ui.link.up());
  EXPECT_GT(l.ui.link.counters().retransmits, 0u);

  l.line.lose = nullptr;
  l.line.run(1000);
  EXPECT_EQ(l.all(MSG_CMD_RESULT).size(), COMMANDS);
  for (uint8_t i = 0; i < COMMANDS; i++)
    EXPECT_EQ(l.result(i),
              i < FIRST_POSSIBLE ? STATUS_PRECONDITION : STATUS_OK);
  EXPECT_EQ(l.all(MSG_OWNED_DUMP).size(), 1u);
  EXPECT_EQ(l.ui.link.counters().resets, 0u);
}

TEST(RtLinkTask, SurvivesABurstOfGarbage)
{
  RtLink l;
  l.connectUi();
  std::mt19937 rng(1);
  for (int i = 0; i < 4096; i++) l.rt.rxByte(rng(), l.line.now);
  l.line.run(100);
  EXPECT_TRUE(l.rt.out.uiLink);
  EXPECT_TRUE(l.ui.link.up());
  sendCmd(l, CMD_RESTART_MODULE, 1);
  l.line.run(100);
  EXPECT_EQ(l.ui.waiting(), 0);
}
