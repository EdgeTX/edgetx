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

#include <random>

#include "link_pair.h"

using namespace rtif;

static const Bytes HEARTBEAT = {1, 0, 7, 0, 0, 0};
static const Bytes PING_T = {1, 2, 3, 4};

// ---- Handshake ----

TEST_F(RtByHand, helloEvery200msUntilUp)
{
  std::vector<uint32_t> ids;
  EXPECT_EQ(hellosUntil(1601, &ids),
            (std::vector<uint32_t>{1000, 1200, 1400, 1600}));
  EXPECT_EQ(ids, (std::vector<uint32_t>{0, 0, 0, 0}));

  // Reports the boot ID that it has seen
  rt.rx(hello(UI_ID, 0), now);
  EXPECT_FALSE(rt.link.up());
  ids.clear();
  EXPECT_EQ(hellosUntil(2001, &ids), (std::vector<uint32_t>{1800, 2000}));
  EXPECT_EQ(ids, (std::vector<uint32_t>{UI_ID, UI_ID}));

  // Another ID than the own one does not bring it up, the own one does
  rt.rx(hello(UI_ID, RT_ID + 1), now);
  EXPECT_FALSE(rt.link.up());
  rt.rx(hello(UI_ID, RT_ID), now);
  EXPECT_TRUE(rt.link.up());
  EXPECT_EQ(rt.events, Events{LINK_UP});
  EXPECT_TRUE(hellosUntil(5000, nullptr).empty());
}

TEST_F(RtByHand, helloContents)
{
  rt.cfg.debugBuild = 1;
  rt.cfg.boardId = 0x1234;
  rt.cfg.resetCause = 5;
  rt.cfg.imageValid = 1;
  rt.init(now);
  rt.rx(hello(0xA1B2C3D4, 0), now);
  const Bytes expected = {0,    0,    0xFF, MSG_HELLO,  // header
                          RT,   0xB0, 0xB1, 0xB2,      0xB3, 0xB4, 0xB5,
                          0xB6, 0xB7,  // buildId
                          1,    0x00, 0x22, 0,         0,    0xD4, 0xC3,
                          0xB2, 0xA1, 0x34, 0x12,      5,    1,    0};
  EXPECT_EQ(rt.tx(now), expected);

  End ui(UI, UI_ID);
  ui.init(now);
  EXPECT_EQ(ui.tx(now), hello(UI_ID, 0));
}

TEST_F(RtByHand, everyHelloIsAnsweredOncePer200ms)
{
  bringUp();  // 200 ms after the last HELLO
  for (int i = 0; i < 3; i++) {
    // Equal boot IDs on both sides: nothing but the HELLO itself asks for it
    rt.rx(hello(UI_ID, RT_ID), now);
    EXPECT_TRUE(isHello(rt.tx(now)));
    // An answer within the interval is dropped, not delayed
    rt.rx(hello(UI_ID, RT_ID), now + 1);
    rt.rx(hello(UI_ID, RT_ID), now + 199);
    for (uint32_t t = now; t < now + 1000; t++)
      ASSERT_EQ(rt.tx(t), Bytes()) << t - now;
    now += 200 + i;
  }
  EXPECT_TRUE(rt.link.up());
  EXPECT_TRUE(rt.events.empty());
}

TEST_F(RtByHand, resetByPeerBootId0)
{
  bringUp();
  rt.rx(hello(UI_ID, 0), now);
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ(rt.events, Events{LINK_DOWN});
  EXPECT_EQ(rt.link.counters().resets, 1u);

  // The HELLO that caused the reset counts as seen, and the own ID is new
  std::vector<uint32_t> ids, ownIds;
  const uint32_t start = now;
  EXPECT_EQ(hellosUntil(now + 401, &ids, &ownIds),
            (std::vector<uint32_t>{start, start + 200, start + 400}));
  EXPECT_EQ(ids, (std::vector<uint32_t>{UI_ID, UI_ID, UI_ID}));
  EXPECT_EQ(ownIds, (std::vector<uint32_t>{RT_ID + 1, RT_ID + 1, RT_ID + 1}));

  // The same HELLO again is no other reset
  rt.rx(hello(UI_ID, 0), now);
  EXPECT_EQ(rt.link.counters().resets, 1u);
  EXPECT_EQ(rt.events, Events{LINK_DOWN});

  // A HELLO with the ID of the ended session does not bring it up
  rt.rx(hello(UI_ID, RT_ID), now);
  EXPECT_FALSE(rt.link.up());
  rt.rx(hello(UI_ID, RT_ID + 1), now);
  EXPECT_TRUE(rt.link.up());
}

// The first HELLO after a reset goes out at once, but not within 200 ms of the
// last one
TEST_F(RtByHand, helloAfterResetKeepsTheInterval)
{
  bringUp();
  rt.rx(hello(UI_ID, RT_ID), now);
  EXPECT_TRUE(isHello(rt.tx(now)));
  const uint32_t start = now;
  now += 50;
  rt.rx(hello(UI_ID, 0), now);
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ(hellosUntil(start + 401, nullptr),
            (std::vector<uint32_t>{start + 200, start + 400}));
}

TEST_F(RtByHand, invalidHelloDoesNotChangeTheReportedId)
{
  bringUp();
  rt.rx(hello(UI_ID, 0), now);
  rt.rx(hello(0, RT_ID + 1), now);
  rt.rx(helloMsg(RT, RT_ID, 0, rt.cfg.buildId), now);
  EXPECT_FALSE(rt.link.up());
  std::vector<uint32_t> ids;
  hellosUntil(now + 201, &ids);
  EXPECT_EQ(ids, (std::vector<uint32_t>{UI_ID, UI_ID}));
}

TEST_F(RtByHand, peerRestart)
{
  bringUp();
  // Even if the new peer already knows the ID of the ended session
  const uint32_t second = UI_ID + RESTART;
  rt.rx(hello(second, RT_ID), now);
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ(rt.events, (Events{LINK_DOWN, PEER_RESTART}));
  EXPECT_EQ((uint32_t)rt.link.peer().bootId, second);
  const Bytes answer = rt.tx(now);
  ASSERT_TRUE(isHello(answer));
  EXPECT_EQ(peerBootIdOf(answer), second);
  EXPECT_EQ(bootIdOf(answer), RT_ID + 1);

  rt.rx(hello(second, RT_ID + 1), now + 10);
  EXPECT_TRUE(rt.link.up());
  EXPECT_EQ(rt.events, (Events{LINK_DOWN, PEER_RESTART, LINK_UP}));

  // A reset alone is no restart
  rt.events.clear();
  rt.rx(hello(second, 0), now + 20);
  EXPECT_EQ(rt.events, Events{LINK_DOWN});
  // A restart while down is reported, too, and the same HELLO brings the link
  // up. The own ID did not change, because no session ended.
  rt.rx(hello(second + RESTART, RT_ID + 2), now + 30);
  EXPECT_EQ(rt.events, (Events{LINK_DOWN, PEER_RESTART, LINK_UP}));
}

TEST_F(RtByHand, sessionCountOfThePeer)
{
  bringUp();
  // Another low byte only: the peer has reset, but it did not restart
  rt.rx(hello(UI_ID + 1, RT_ID), now);
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ(rt.events, Events{LINK_DOWN});
  const Bytes answer = rt.tx(now);
  ASSERT_TRUE(isHello(answer));
  EXPECT_EQ(peerBootIdOf(answer), UI_ID + 1);
  EXPECT_EQ(bootIdOf(answer), RT_ID + 1);
  rt.rx(hello(UI_ID + 1, RT_ID + 1), now);
  EXPECT_TRUE(rt.link.up());

  // Also when its count wraps around
  rt.rx(hello(UI_ID + 0xFF, RT_ID + 1), now);
  rt.rx(hello(UI_ID, RT_ID + 2), now);
  EXPECT_EQ(rt.events, (Events{LINK_DOWN, LINK_UP, LINK_DOWN, LINK_UP}));
}

TEST_F(RtByHand, sessionCountWrapsWithinTheByte)
{
  const std::vector<std::pair<uint32_t, uint32_t>> next = {
      {RT_ID, RT_ID + 1},
      {RT_ID + 0xFE, RT_ID + 0xFF},
      {RT_ID + 0xFF, RT_ID},
      {0xFFFFFFFF, 0xFFFFFF00},
      {0xFF, 1},  // never 0
  };
  for (const auto& ids : next) {
    rt.cfg.bootId = ids.first;
    rt.init(now);
    rt.rx(hello(UI_ID, ids.first), now);
    ASSERT_TRUE(rt.link.up());
    rt.rx(hello(UI_ID, 0), now);
    EXPECT_EQ(bootIdOf(rt.tx(now)), ids.second);
    rt.rx(hello(UI_ID, ids.first), now);
    EXPECT_FALSE(rt.link.up());
    rt.rx(hello(UI_ID, ids.second), now);
    EXPECT_TRUE(rt.link.up());
  }
}

TEST_F(RtByHand, ownHelloEchoed)
{
  for (; now < 3000; now++) {
    const Bytes msg = rt.tx(now);
    if (!msg.empty()) {
      EXPECT_EQ(peerBootIdOf(msg), 0u);
      rt.rx(msg, now);
    }
  }
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ((uint32_t)rt.link.peer().bootId, 0u);
  EXPECT_EQ(rt.link.counters().drops, 10u);
  // Not even if the echo carried the own ID
  rt.rx(helloMsg(RT, RT_ID, RT_ID, rt.cfg.buildId), now);
  EXPECT_FALSE(rt.link.up());
}

TEST_F(RtByHand, bootId0)
{
  rt.cfg.bootId = 0;
  rt.init(now);
  Hello h;
  const Bytes msg = rt.tx(now);
  memcpy(&h, msg.data() + HEADER_LEN, sizeof(h));
  EXPECT_EQ((uint32_t)h.bootId, 1u);

  rt.rx(hello(0, 1), now);
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ(rt.link.counters().drops, 1u);
  EXPECT_EQ((uint32_t)rt.link.peer().bootId, 0u);
  rt.rx(hello(UI_ID, 1), now);
  EXPECT_TRUE(rt.link.up());
}

TEST_F(RtByHand, badHeader)
{
  bringUp();
  const Bytes good = message(CH_STATE, 0, 0xFF, MSG_UI_HEARTBEAT, HEARTBEAT);
  rt.rx(good, now);
  EXPECT_EQ(rt.msgs.size(), 1u);
  for (int bit = 1; bit < 6; bit++) {
    Bytes bad = good;
    bad[0] |= 1 << bit;
    rt.rx(bad, now);
  }
  rt.rx(message(3, 0, 0xFF, MSG_UI_HEARTBEAT, HEARTBEAT), now);
  rt.rx(Bytes(HEADER_LEN - 1, 0), now);
  rt.rx({}, now);
  rt.rx(Bytes(MAX_MSG + 1, 0), now);
  EXPECT_EQ(rt.msgs.size(), 1u);
  EXPECT_EQ(rt.link.counters().drops, 9u);
}

// ---- Both ends ----

TEST(RtifSession, everyStartOffset)
{
  for (uint32_t latency : {0, 20, 99}) {
    for (int offset = -199; offset < 200; offset++) {
      Pair p(0xFFFFFF80);  // the clock wraps around during the handshake
      p.startMs[offset < 0 ? 0 : 1] = abs(offset);
      p.latencyMs[0] = p.latencyMs[1] = latency;
      EXPECT_LT(p.runUntilUp(2000), 1000u) << latency << " " << offset;
      p.run(1000);
      EXPECT_TRUE(p.bothUp());
      EXPECT_EQ(p.ui.events, Events{LINK_UP});
      EXPECT_EQ(p.rt.events, Events{LINK_UP});
      EXPECT_TRUE(p.ui.link.buildMatch());
      EXPECT_TRUE(p.rt.link.buildMatch());
    }
  }
}

TEST(RtifSession, idleLinkStaysSilent)
{
  for (uint32_t up : {0, 50, 99}) {
    for (uint32_t down : {0, 50, 99}) {
      for (uint32_t offset : {0, 1, 100, 199}) {
        Pair p;
        p.startMs[1] = offset;
        p.latencyMs[0] = up;
        p.latencyMs[1] = down;
        ASSERT_LT(p.runUntilUp(2000), 2000u);
        p.run(1000);  // the last answers of the handshake
        int sent = 0;
        p.onTx = [&](Pair::Dir, const Bytes&) { sent++; };
        p.run(60000);
        EXPECT_EQ(sent, 0) << up << " " << down << " " << offset;
        EXPECT_TRUE(p.bothUp());
      }
    }
  }
}

// The answer to a HELLO makes up for any one that was lost, so the link never
// hangs with one side up and the other one down
TEST(RtifSession, randomHelloLoss)
{
  std::mt19937 rng(1);
  for (int i = 0; i < 1000; i++) {
    Pair p;
    p.startMs[i % 2] = rng() % 200;
    p.latencyMs[0] = p.latencyMs[1] = rng() % 30;
    p.lose = [&](Pair::Dir, const Bytes&) { return rng() % 2 == 0; };
    ASSERT_LT(p.runUntilUp(20000), 20000u) << "run " << i;
  }
}

TEST(RtifSession, uiRestart)
{
  Pair p;
  p.latencyMs[0] = p.latencyMs[1] = 3;
  p.runUntilUp(2000);
  p.run(500);
  p.ui.cfg.bootId += RESTART;
  p.ui.init(p.now);
  EXPECT_FALSE(p.ui.link.up());
  p.run(4);
  EXPECT_FALSE(p.rt.link.up());
  EXPECT_LT(p.runUntilUp(2000), 1000u);
  EXPECT_EQ(p.rt.events, (Events{LINK_UP, LINK_DOWN, PEER_RESTART, LINK_UP}));
  EXPECT_EQ(p.ui.events, (Events{LINK_UP, LINK_UP}));
  p.run(1000);
  EXPECT_TRUE(p.bothUp());
}

// ---- Frozen messages only ----

static void expectFrozenOnly(Pair& p)
{
  p.runUntilUp(2000);
  p.run(500);
  ASSERT_TRUE(p.bothUp());
  EXPECT_FALSE(p.ui.link.buildMatch());
  EXPECT_FALSE(p.rt.link.buildMatch());

  // Not sent
  EXPECT_TRUE(p.ui.unreliable(MSG_UI_ACTIVITY, {}).empty());
  EXPECT_TRUE(p.ui.unreliable(MSG_PING, PING_T).empty());
  EXPECT_TRUE(p.rt.unreliable(MSG_ST_TIMERS, bytesOf(StTimers{})).empty());
  EXPECT_FALSE(p.ui.unreliable(MSG_UI_HEARTBEAT, HEARTBEAT).empty());
  EXPECT_FALSE(p.rt.unreliable(MSG_STATE_MIN, Bytes(5, 0)).empty());

  // Not accepted
  p.ui.rx(message(CH_STATE, 0, 0xFF, MSG_ST_TIMERS, bytesOf(StTimers{})),
          p.now);
  p.ui.rx(message(CH_LINK, 0, 0xFF, MSG_PING, PING_T), p.now);
  p.rt.rx(message(CH_STATE, 0, 0xFF, MSG_UI_ACTIVITY), p.now);
  EXPECT_TRUE(p.ui.msgs.empty());
  EXPECT_TRUE(p.rt.msgs.empty());
  EXPECT_EQ(p.ui.link.counters().drops, 2u);
  EXPECT_EQ(p.rt.link.counters().drops, 1u);
  EXPECT_TRUE(p.ui.tx(p.now).empty());
  p.ui.rx(message(CH_LINK, 0, 0xFF, MSG_STATE_MIN, Bytes(5, 0)), p.now);
  EXPECT_EQ(p.ui.msgs.size(), 1u);
}

TEST(RtifSession, otherBuild)
{
  for (int byte = 0; byte < 8; byte++) {
    Pair p;
    p.rt.cfg.buildId[byte] ^= 0x80;
    expectFrozenOnly(p);
  }
}

TEST(RtifSession, loaderWithTheSameBuildId)
{
  Pair p(1000, RT_BOOT);
  expectFrozenOnly(p);
  EXPECT_EQ(p.ui.link.peer().role, RT_BOOT);
}

TEST_F(RtByHand, unreliableMessagesByLinkState)
{
  const Bytes heartbeat =
      message(CH_STATE, 0, 0xFF, MSG_UI_HEARTBEAT, HEARTBEAT);
  const Bytes activity = message(CH_STATE, 0, 0xFF, MSG_UI_ACTIVITY);
  const Bytes timers(sizeof(StTimers), 0);
  const Bytes stateMin(5, 1);

  // Down: only frozen messages
  rt.rx(heartbeat, now);
  rt.rx(activity, now);
  EXPECT_EQ(rt.msgs.size(), 1u);
  EXPECT_EQ(rt.unreliable(MSG_STATE_MIN, stateMin),
            fromDown(message(CH_LINK, 0, 0xFF, MSG_STATE_MIN, stateMin)));
  EXPECT_TRUE(rt.unreliable(MSG_ST_TIMERS, timers).empty());

  bringUp();
  rt.rx(heartbeat, now);
  rt.rx(activity, now);
  EXPECT_EQ(rt.msgs.size(), 3u);
  EXPECT_EQ(rt.msgs[1].second, HEARTBEAT);
  EXPECT_EQ(rt.msgs[2].first, MSG_UI_ACTIVITY);
  EXPECT_EQ(rt.unreliable(MSG_ST_TIMERS, timers),
            message(CH_STATE, 0, 0xFF, MSG_ST_TIMERS, timers));

  // Never: a wrong direction, a wrong length, a reliable or unknown type
  EXPECT_TRUE(rt.unreliable(MSG_UI_HEARTBEAT, HEARTBEAT).empty());
  EXPECT_TRUE(rt.unreliable(MSG_STATE_MIN, Bytes(4, 0)).empty());
  EXPECT_TRUE(rt.unreliable(MSG_CMD_RESULT, {0, 0}).empty());
  EXPECT_TRUE(rt.unreliable(0xFF, {}).empty());

  rt.rx(hello(UI_ID, 0), now);
  rt.rx(activity, now);
  EXPECT_EQ(rt.msgs.size(), 3u);
}

// ---- PING ----

TEST_F(RtByHand, pingIsAnsweredTwicePerSecond)
{
  bringUp();
  const auto ping = [&](uint8_t t) {
    rt.rx(message(CH_LINK, 0, 0xFF, MSG_PING, {t, 2, 3, 4}), now);
  };
  const auto pong = [](uint8_t t) {
    return message(CH_LINK, 0, 0xFF, MSG_PONG, {t, 2, 3, 4});
  };
  ping(1);
  EXPECT_EQ(rt.tx(now), pong(1));
  EXPECT_TRUE(rt.tx(now).empty());
  now += 499;
  ping(2);
  EXPECT_TRUE(rt.tx(now).empty());
  now += 1;
  ping(3);
  EXPECT_EQ(rt.tx(now), pong(3));

  // PONG goes to the caller, a HELLO goes out first, a reset drops the PONG
  rt.rx(message(CH_LINK, 0, 0xFF, MSG_PONG, PING_T), now);
  EXPECT_EQ(rt.msgs.size(), 1u);
  now += 500;
  ping(4);
  rt.rx(hello(UI_ID, RT_ID), now);
  EXPECT_TRUE(isHello(rt.tx(now)));
  EXPECT_EQ(rt.tx(now), pong(4));
  now += 500;
  ping(5);
  rt.rx(hello(UI_ID, 0), now);
  EXPECT_TRUE(isHello(rt.tx(now)));
  EXPECT_TRUE(rt.tx(now).empty());
}

// ---- UiMonitor ----

struct RtifUiMonitor : public testing::Test {
  UiMonitor mon;
  uint32_t now = 100000;
  uint32_t loop = 1;

  // Heartbeats every 50 ms, the first one now. Returns the time of the first.
  uint32_t beat(uint32_t ms, uint8_t uiState = UI_RUNNING, bool advance = true)
  {
    const uint32_t start = now;
    for (; now - start < ms; now += 10) {
      if ((now - start) % 50 == 0) {
        mon.heartbeat(uiState, loop, now);
        if (advance) loop++;
      }
      last = mon.eval(now);
    }
    return start;
  }

  void turnOn()
  {
    beat(1100);
    ASSERT_TRUE(last);
  }

  bool last = false;
};

TEST_F(RtifUiMonitor, offAtStart)
{
  EXPECT_FALSE(mon.eval(0));
  EXPECT_FALSE(mon.eval(now));
}

TEST_F(RtifUiMonitor, onAfterOneSecond)
{
  const uint32_t start = beat(1000);
  EXPECT_FALSE(last);
  EXPECT_FALSE(mon.eval(start + 999));
  EXPECT_TRUE(mon.eval(start + 1000));
}

TEST_F(RtifUiMonitor, onAcrossClockWrap)
{
  now = 0xFFFFFE00;
  beat(1000);
  EXPECT_FALSE(last);
  EXPECT_TRUE(mon.eval(now));
  beat(1000);
  EXPECT_TRUE(last);
}

TEST_F(RtifUiMonitor, startingDoesNotTurnOn)
{
  beat(5000, UI_STARTING);
  EXPECT_FALSE(last);
  const uint32_t start = beat(1000);
  EXPECT_FALSE(last);
  EXPECT_FALSE(mon.eval(start + 999));
  EXPECT_TRUE(mon.eval(start + 1000));
}

TEST_F(RtifUiMonitor, frozenLoopDoesNotTurnOn)
{
  beat(5000, UI_RUNNING, false);
  EXPECT_FALSE(last);
}

TEST_F(RtifUiMonitor, gapRestartsTheSecond)
{
  for (uint32_t gap : {299, 300}) {
    mon = UiMonitor();
    const uint32_t start = now;
    mon.heartbeat(UI_RUNNING, loop++, now);
    now += gap;
    mon.heartbeat(UI_RUNNING, loop++, now);
    // Then without a gap
    while (now - start < 990) {
      now += 10;
      mon.heartbeat(UI_RUNNING, loop++, now);
      ASSERT_FALSE(mon.eval(now) && now - start < 1000);
    }
    EXPECT_EQ(mon.eval(start + 1000), gap == 299);
    now += 10000;
  }
}

TEST_F(RtifUiMonitor, heartbeatTimeout)
{
  turnOn();
  mon.heartbeat(UI_RUNNING, loop++, now);
  EXPECT_TRUE(mon.eval(now + 299));
  EXPECT_FALSE(mon.eval(now + 300));
  // Only another second of heartbeats ends the loss
  now += 300;
  const uint32_t start = beat(1000);
  EXPECT_FALSE(last);
  EXPECT_TRUE(mon.eval(start + 1000));
}

TEST_F(RtifUiMonitor, heartbeatGapWithoutEval)
{
  turnOn();
  mon.heartbeat(UI_RUNNING, loop++, now);
  mon.heartbeat(UI_RUNNING, loop++, now + 299);
  EXPECT_TRUE(mon.eval(now + 299));
  mon.heartbeat(UI_RUNNING, loop++, now + 599);
  EXPECT_FALSE(mon.eval(now + 599));
}

TEST_F(RtifUiMonitor, loopTimeoutWithoutEval)
{
  turnOn();
  // The counter stands still for 5 s and then goes on
  const uint32_t end = now + 5000;
  for (; now < end; now += 50) mon.heartbeat(UI_RUNNING, loop, now);
  mon.heartbeat(UI_RUNNING, loop + 1, now);
  EXPECT_FALSE(mon.eval(now));
}

TEST_F(RtifUiMonitor, loopTimeout)
{
  for (uint8_t state : {UI_RUNNING, UI_STARTING}) {
    // "starting" after "running" counts as "running"
    turnOn();
    const uint32_t frozen = loop++;
    mon.heartbeat(state, frozen, now);
    const uint32_t start = now;
    while (now - start < 4950) {
      now += 50;
      mon.heartbeat(state, frozen, now);
      ASSERT_TRUE(mon.eval(now));
    }
    EXPECT_TRUE(mon.eval(start + 4999));
    EXPECT_FALSE(mon.eval(start + 5000));
    now = start + 5000;
  }
}

TEST_F(RtifUiMonitor, slowLoopStaysOn)
{
  turnOn();
  beat(4900, UI_RUNNING, false);
  EXPECT_TRUE(last);
  loop++;
  beat(4900, UI_RUNNING, false);
  EXPECT_TRUE(last);
}

TEST_F(RtifUiMonitor, startingAfterRunningTurnsOn)
{
  mon.heartbeat(UI_RUNNING, loop++, now);
  now += 400;  // the second starts again, now only with "starting"
  const uint32_t start = beat(1000, UI_STARTING);
  EXPECT_FALSE(last);
  EXPECT_TRUE(mon.eval(start + 1000));
}

TEST_F(RtifUiMonitor, newBootId)
{
  turnOn();
  mon.newBootId();
  // Heartbeats go on without a gap, but "running" must be seen again
  beat(3000, UI_STARTING);
  EXPECT_FALSE(last);
  const uint32_t start = beat(1000);
  EXPECT_FALSE(mon.eval(start + 999));
  EXPECT_TRUE(mon.eval(start + 1000));

  // The record alone changes nothing, the next eval() does
  mon.newBootId();
  mon.heartbeat(UI_RUNNING, loop++, now);
  EXPECT_FALSE(mon.eval(now));
}

TEST_F(RtifUiMonitor, offForWeeks)
{
  turnOn();
  const uint32_t last = now;
  EXPECT_FALSE(mon.eval(last + 300));
  // Nothing turns it on again when the age of the last heartbeat wraps around
  for (uint32_t age = 0u - 2000; age != 2000; age++)
    ASSERT_FALSE(mon.eval(last + age)) << age;
}
