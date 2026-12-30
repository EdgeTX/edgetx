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

#include <random>
#include <set>

#include "link_pair.h"

using namespace rtif;

typedef std::vector<std::pair<uint8_t, uint8_t>> Sent;

// Valid messages from the RT that differ in the value n
static Bytes result(uint8_t n) { return {n, STATUS_OK}; }
static const uint8_t EVENT = MSG_EV_CONFIRM_REQ;
static Bytes event(uint8_t n) { return {OP_REBOOT, n}; }

// Requests from the UI that differ in the value n
static Bytes cancel(uint8_t n) { return {CMD_CONFIRM_CANCEL, n}; }

struct RelByHand : public RtByHand {
  void SetUp() override
  {
    RtByHand::SetUp();
    bringUp();
  }

  void rxRel(uint8_t seq, uint8_t type, const Bytes& payload = {},
             uint8_t ack = 0xFF)
  {
    rt.rx(message(CH_REL, seq, ack, type, payload), now);
  }

  void rxAck(uint8_t ack) { rt.rx(message(CH_LINK, 0, ack, MSG_ACK), now); }

  // The message that the RT sends for event(n)
  Bytes eventMsg(uint8_t seq, uint8_t n, uint8_t ack = 0xFF)
  {
    return message(CH_REL, seq, ack, EVENT, event(n));
  }

  Bytes ackMsg(uint8_t ack) { return message(CH_LINK, 0, ack, MSG_ACK); }
};

// ---- Sending ----

TEST_F(RelByHand, retransmitTimes)
{
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  const uint32_t start = now;
  std::vector<uint32_t> tries;
  for (; now < start + 1410; now++) {
    const Bytes msg = rt.tx(now);
    ASSERT_TRUE(rt.link.up()) << now - start;
    if (msg.empty()) continue;
    EXPECT_EQ(msg, eventMsg(0, 1));
    tries.push_back(now - start);
  }
  EXPECT_EQ(tries,
            (std::vector<uint32_t>{0, 30, 90, 210, 450, 690, 930, 1170}));
  EXPECT_EQ(rt.link.counters().retransmits, 7u);
  EXPECT_TRUE(rt.events.empty());

  // 1410 ms after the first try the link resets and says so
  const Bytes msg = rt.tx(now);
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ(rt.events, Events{LINK_DOWN});
  EXPECT_EQ(rt.link.counters().resets, 1u);
  ASSERT_TRUE(isHello(msg));
  EXPECT_EQ(peerBootIdOf(msg), UI_ID);
  EXPECT_EQ(bootIdOf(msg), RT_ID + 1);
}

// The link resets after the 8th try, but the HELLO has to wait for its
// interval. No reliable message may go out in between.
TEST_F(RelByHand, resetSoonAfterAHello)
{
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  const uint32_t start = now;
  for (; now < start + 1400; now++) rt.tx(now);
  rt.rx(hello(UI_ID, RT_ID), now);
  EXPECT_TRUE(isHello(rt.tx(now)));
  now = start + 1410;
  EXPECT_EQ(rt.tx(now), Bytes());
  EXPECT_FALSE(rt.link.up());
}

TEST_F(RelByHand, ackStopsRetransmits)
{
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  const uint32_t start = now;
  EXPECT_FALSE(rt.tx(now).empty());
  now = start + 1409;
  EXPECT_FALSE(rt.tx(now).empty());
  rxAck(0);
  EXPECT_EQ(rt.link.peerAck(), 0);
  for (; now < start + 5000; now++) ASSERT_TRUE(rt.tx(now).empty());
  EXPECT_TRUE(rt.link.up());
}

TEST_F(RelByHand, windowOfFour)
{
  for (uint8_t n = 0; n < 6; n++) ASSERT_TRUE(rt.send(EVENT, event(n)));
  for (uint8_t n = 0; n < 4; n++) EXPECT_EQ(rt.tx(now), eventMsg(n, n));
  EXPECT_TRUE(rt.tx(now).empty());

  // Each ack makes room for as many messages as it covers
  rxAck(0);
  EXPECT_EQ(rt.tx(now), eventMsg(4, 4));
  EXPECT_TRUE(rt.tx(now).empty());

  // The others keep their own times, and the oldest goes first
  now += 30;
  rxAck(1);
  EXPECT_EQ(rt.tx(now), eventMsg(2, 2));
  EXPECT_EQ(rt.tx(now), eventMsg(3, 3));
  EXPECT_EQ(rt.tx(now), eventMsg(4, 4));
  EXPECT_EQ(rt.tx(now), eventMsg(5, 5));
  EXPECT_TRUE(rt.tx(now).empty());
  rxAck(5);
  now += 30;
  EXPECT_TRUE(rt.tx(now).empty());
}

TEST_F(RelByHand, acksOutsideTheWindow)
{
  // Nothing is in flight
  for (int ack = 0; ack < 256; ack++) {
    rxAck(ack);
    ASSERT_EQ(rt.link.peerAck(), 0xFF);
  }
  for (uint8_t n = 0; n < 3; n++) ASSERT_TRUE(rt.send(EVENT, event(n)));
  for (int n = 0; n < 3; n++) rt.tx(now);
  for (int ack = 3; ack < 256; ack++) {
    rxAck(ack);
    ASSERT_EQ(rt.link.peerAck(), 0xFF) << ack;
  }
  rxAck(1);
  EXPECT_EQ(rt.link.peerAck(), 1);
  // An old one does not move it back
  rxAck(0);
  rxAck(0xFF);
  EXPECT_EQ(rt.link.peerAck(), 1);
  now += 30;
  EXPECT_EQ(rt.tx(now), eventMsg(2, 2));
  EXPECT_TRUE(rt.tx(now).empty());
}

TEST_F(RelByHand, replyBeforeFifo)
{
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  ASSERT_TRUE(rt.send(EVENT, event(2)));
  EXPECT_EQ(rt.tx(now), eventMsg(0, 1));
  ASSERT_TRUE(rt.reply(MSG_CMD_RESULT, result(3)));
  ASSERT_TRUE(rt.reply(MSG_CMD_RESULT, result(4)));
  EXPECT_EQ(rt.tx(now), message(CH_REL, 1, 0xFF, MSG_CMD_RESULT, result(3)));
  EXPECT_EQ(rt.tx(now), message(CH_REL, 2, 0xFF, MSG_CMD_RESULT, result(4)));
  EXPECT_EQ(rt.tx(now), eventMsg(3, 2));
}

TEST_F(RelByHand, sendOrder)
{
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  EXPECT_EQ(rt.tx(now), eventMsg(0, 1));
  now += 500;
  ASSERT_TRUE(rt.send(EVENT, event(2)));
  ASSERT_TRUE(rt.reply(MSG_CMD_RESULT, result(3)));
  rxRel(0, MSG_CMD, cancel(1));
  rxRel(1, MSG_CMD, cancel(2));
  rt.rx(message(CH_LINK, 0, 0xFF, MSG_PING, {1, 2, 3, 4}), now);
  rt.rx(hello(UI_ID, RT_ID), now);
  const uint8_t expected[] = {MSG_HELLO, EVENT, MSG_CMD_RESULT, EVENT,
                              MSG_PONG};
  for (uint8_t type : expected) {
    const Bytes msg = rt.tx(now);
    ASSERT_GE(msg.size(), HEADER_LEN);
    EXPECT_EQ(msg[3], type);
    EXPECT_EQ(msg[2], 1);
  }
  // Every message carried the ack, so it does not go out alone
  now += 10;
  EXPECT_TRUE(rt.tx(now).empty());
}

TEST_F(RelByHand, queueLimits)
{
  for (int n = 0; n < 8; n++) EXPECT_TRUE(rt.send(EVENT, event(n)));
  EXPECT_FALSE(rt.send(EVENT, event(8)));
  EXPECT_EQ(rt.link.replyRoom(), 10);
  for (int n = 0; n < 10; n++) EXPECT_TRUE(rt.reply(MSG_CMD_RESULT, result(n)));
  EXPECT_EQ(rt.link.replyRoom(), 0);
  EXPECT_FALSE(rt.reply(MSG_CMD_RESULT, result(10)));

  // An entry is free as soon as its message has a sequence number
  rt.tx(now);
  EXPECT_EQ(rt.link.replyRoom(), 1);
  EXPECT_FALSE(rt.send(EVENT, event(8)));

  End ui(UI, UI_ID);
  ui.init(now);
  EXPECT_EQ(ui.link.replyRoom(), 0);
  ui.rx(helloMsg(RT, RT_ID, UI_ID, ui.cfg.buildId), now);
  ASSERT_TRUE(ui.link.up());
  EXPECT_FALSE(ui.reply(MSG_CMD, cancel(1)));
  EXPECT_TRUE(ui.send(MSG_CMD, cancel(1)));
}

TEST_F(RelByHand, sendRefusesWhatThePeerWouldDrop)
{
  EXPECT_FALSE(rt.send(MSG_CMD, cancel(1)));
  EXPECT_FALSE(rt.send(EVENT, {OP_REBOOT}));
  EXPECT_FALSE(rt.send(MSG_STATE_MIN, Bytes(5, 0)));
  EXPECT_FALSE(rt.send(MSG_PASSTHRU_DATA, Bytes(241, 0)));
  EXPECT_TRUE(rt.send(MSG_PASSTHRU_DATA, Bytes(240, 0)));
  EXPECT_EQ(rt.tx(now),
            message(CH_REL, 0, 0xFF, MSG_PASSTHRU_DATA, Bytes(240, 0)));

  // Another build: only frozen messages
  Bytes other = hello(UI_ID, RT_ID);
  other[HEADER_LEN + 1] ^= 1;
  rt.init(now);
  rt.rx(other, now);
  ASSERT_TRUE(rt.link.up());
  EXPECT_FALSE(rt.send(MSG_PASSTHRU_DATA, {1}));
  EXPECT_TRUE(rt.send(EVENT, event(1)));
}

TEST_F(RelByHand, onSentOncePerMessage)
{
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  ASSERT_TRUE(rt.reply(MSG_CMD_RESULT, result(1)));
  EXPECT_TRUE(rt.sent.empty());
  for (const uint32_t end = now + 1000; now < end; now++) rt.tx(now);
  EXPECT_GE(rt.link.counters().retransmits, 10u);
  EXPECT_EQ(rt.sent, (Sent{{MSG_CMD_RESULT, 0}, {EVENT, 1}}));

  // It may be null
  rt.cfg.onSent = nullptr;
  rt.init(now);
  bringUp();
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  EXPECT_EQ(rt.tx(now), eventMsg(0, 1));
}

TEST_F(RelByHand, dropQueued)
{
  // Turn the ring buffer first, so that the queue wraps around
  for (uint8_t n = 0; n < 6; n++) ASSERT_TRUE(rt.send(EVENT, event(n)));
  for (uint8_t n = 0; n < 6; n++) {
    rt.tx(now);
    rxAck(n);
  }
  // Two messages get a sequence number, six more stay in the queue
  ASSERT_TRUE(rt.send(EVENT, event(101)));
  ASSERT_TRUE(rt.send(EVENT, event(102)));
  rt.tx(now);
  rt.tx(now);
  for (uint8_t n : {103, 4, 105, 106, 7, 108})
    ASSERT_TRUE(rt.send(EVENT, event(n)));
  ASSERT_TRUE(rt.reply(MSG_CMD_RESULT, result(109)));

  rt.link.dropQueued([](const Msg&) { return false; });
  rt.link.dropQueued([](const Msg& m) { return m.p[1] > 100; });

  EXPECT_EQ(rt.tx(now), message(CH_REL, 8, 0xFF, MSG_CMD_RESULT, result(109)));
  EXPECT_EQ(rt.tx(now), eventMsg(9, 4));
  rxAck(9);
  EXPECT_EQ(rt.tx(now), eventMsg(10, 7));
  EXPECT_TRUE(rt.tx(now).empty());

  // The queue has its full size again
  for (uint8_t n = 0; n < 8; n++) EXPECT_TRUE(rt.send(EVENT, event(n)));
  EXPECT_FALSE(rt.send(EVENT, event(8)));
}

TEST_F(RelByHand, dropQueuedKeepsMessagesInFlight)
{
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  EXPECT_EQ(rt.tx(now), eventMsg(0, 1));
  ASSERT_TRUE(rt.send(EVENT, event(2)));
  rt.link.dropQueued([](const Msg&) { return true; });
  EXPECT_TRUE(rt.tx(now).empty());
  now += 30;
  EXPECT_EQ(rt.tx(now), eventMsg(0, 1));
}

// ---- Receiving ----

TEST_F(RelByHand, ackAfterTwoMessagesOr10ms)
{
  rxRel(0, MSG_CMD, cancel(0));
  EXPECT_TRUE(rt.tx(now + 9).empty());
  EXPECT_EQ(rt.tx(now + 10), ackMsg(0));
  EXPECT_TRUE(rt.tx(now + 100).empty());

  now += 100;
  rxRel(1, MSG_CMD, cancel(1));
  EXPECT_TRUE(rt.tx(now).empty());
  rxRel(2, MSG_CMD, cancel(2));
  EXPECT_EQ(rt.tx(now), ackMsg(2));
  EXPECT_TRUE(rt.tx(now + 100).empty());

  // A state message carries the ack as well
  now += 100;
  rxRel(3, MSG_CMD, cancel(3));
  EXPECT_EQ(rt.unreliable(MSG_STATE_MIN, Bytes(5, 0))[2], 3);
  EXPECT_TRUE(rt.tx(now + 100).empty());
}

TEST_F(RelByHand, everySequenceNumber)
{
  // The next one executes, the last four get only another ack, and all
  // others are dropped
  for (uint8_t n = 0; n < 6; n++) rxRel(n, MSG_CMD, cancel(n));
  EXPECT_EQ(rt.tx(now), ackMsg(5));
  EXPECT_EQ(rt.msgs.size(), 6u);
  for (int seq = 0; seq < 256; seq++) {
    if (seq == 6) continue;
    now += 10;
    rxRel(seq, MSG_CMD, cancel(seq));
    EXPECT_EQ(rt.msgs.size(), 6u);
    const Bytes expected = seq >= 2 && seq <= 5 ? ackMsg(5) : Bytes();
    EXPECT_EQ(rt.tx(now + 10), expected) << seq;
  }
  rxRel(6, MSG_CMD, cancel(6));
  EXPECT_EQ(rt.msgs.size(), 7u);
  EXPECT_EQ(rt.link.counters().drops, 0u);
}

TEST_F(RelByHand, notReceived)
{
  rt.accept = [](const Msg&) { return false; };
  rxRel(0, MSG_CMD, cancel(1));
  EXPECT_TRUE(rt.tx(now + 100).empty());
  EXPECT_EQ(rt.unreliable(MSG_STATE_MIN, Bytes(5, 0))[2], 0xFF);
  // The one behind it is out of order
  rxRel(1, MSG_CMD, cancel(2));
  EXPECT_TRUE(rt.msgs.empty());

  // Its ack counts nevertheless
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  rt.tx(now);
  rxRel(0, MSG_CMD, cancel(1), 0);
  EXPECT_EQ(rt.link.peerAck(), 0);

  rt.accept = nullptr;
  rxRel(0, MSG_CMD, cancel(1));
  rxRel(0, MSG_CMD, cancel(1));
  EXPECT_EQ(rt.msgs.size(), 1u);
  EXPECT_EQ(rt.tx(now), ackMsg(0));
  EXPECT_EQ(rt.link.counters().drops, 0u);
}

TEST_F(RelByHand, notReceivedWhileRepliesAreFull)
{
  rt.accept = [&](const Msg&) {
    return rt.link.replyRoom() > 0 && rt.reply(MSG_CMD_RESULT, result(99));
  };
  for (uint8_t n = 0; n < 10; n++)
    ASSERT_TRUE(rt.reply(MSG_CMD_RESULT, result(n)));
  rxRel(0, MSG_CMD, cancel(1));
  EXPECT_TRUE(rt.msgs.empty());
  EXPECT_EQ(rt.tx(now)[2], 0xFF);
  rxRel(0, MSG_CMD, cancel(1));
  EXPECT_EQ(rt.msgs.size(), 1u);
  EXPECT_EQ(rt.link.replyRoom(), 0);
  EXPECT_EQ(rt.tx(now)[2], 0);
}

TEST_F(RelByHand, invalidMessageUsesItsNumber)
{
  rxRel(0, MSG_CMD, {CMD_REBOOT, 0, 2});           // bad value
  rxRel(1, MSG_CMD_RESULT, result(1));             // wrong direction
  rxRel(2, 0xEE);                                  // unknown
  rxRel(3, MSG_UI_HEARTBEAT, {1, 0, 0, 0, 0, 0});  // wrong channel
  for (int bit = 1; bit < 6; bit++) {              // reserved bits
    Bytes msg = message(CH_REL, 3 + bit, 0xFF, MSG_CMD, cancel(bit));
    msg[0] |= 1 << bit;
    rt.rx(msg, now);
  }
  EXPECT_TRUE(rt.msgs.empty());
  EXPECT_EQ(rt.link.counters().drops, 9u);
  EXPECT_EQ(rt.tx(now), ackMsg(8));
  rxRel(9, MSG_CMD, cancel(9));
  EXPECT_EQ(rt.msgs.size(), 1u);
}

TEST_F(RelByHand, otherBuildAcksWhatItDrops)
{
  Bytes other = hello(UI_ID, RT_ID);
  other[HEADER_LEN + 1] ^= 1;
  rt.init(now);
  rt.rx(other, now);
  ASSERT_TRUE(rt.link.up());
  rt.tx(now);
  rxRel(0, MSG_SYNC_COMMIT, {1, 0});
  rxRel(1, MSG_CMD, cancel(1));
  EXPECT_EQ(rt.msgs.size(), 1u);
  EXPECT_EQ(rt.link.counters().drops, 1u);
  EXPECT_EQ(rt.tx(now), ackMsg(1));

  // CMD is frozen, but not this command. The Link of a UI refuses it, too.
  const CmdTimer timer = {CMD_TIMER, 2, TIMER_OP_SET, 0, 60};
  rxRel(2, MSG_CMD, bytesOf(timer));
  rxRel(3, MSG_CMD, cancel(3));
  EXPECT_EQ(rt.msgs.size(), 2u);
  EXPECT_EQ(rt.link.counters().drops, 2u);
  EXPECT_EQ(rt.tx(now), ackMsg(3));
}

TEST_F(RelByHand, ackIsProcessedFirst)
{
  int seenAck = -1;
  rt.accept = [&](const Msg&) {
    seenAck = rt.link.peerAck();
    return true;
  };
  for (uint8_t n = 0; n < 4; n++) ASSERT_TRUE(rt.send(EVENT, event(n)));
  for (int n = 0; n < 4; n++) rt.tx(now);

  rxRel(0, MSG_CMD, cancel(0), 0);
  EXPECT_EQ(seenAck, 0);

  // Also for messages that are dropped: no rule, and out of order
  rt.rx(message(CH_STATE, 0, 1, 0xEE), now);
  EXPECT_EQ(rt.link.peerAck(), 1);
  rxRel(77, MSG_CMD, cancel(1), 2);
  EXPECT_EQ(rt.link.peerAck(), 2);
  // Not without bit 0 of the header, even if the message itself is executed
  rt.rx(fromDown(message(CH_REL, 1, 3, MSG_CMD, cancel(1))), now);
  EXPECT_EQ(rt.msgs.size(), 2u);
  EXPECT_EQ(rt.link.peerAck(), 2);
  rt.rx(message(3, 0, 3, 0xEE), now);
  EXPECT_EQ(rt.link.peerAck(), 3);
  now += 30;
  EXPECT_EQ(rt.tx(now), ackMsg(1));
  EXPECT_TRUE(rt.tx(now).empty());
}

TEST(RtifRel, loaderIgnoresHeartbeats)
{
  End boot(RT_BOOT, RT_ID);
  boot.init(0);
  boot.rx(helloMsg(UI, UI_ID, RT_ID, boot.cfg.buildId), 0);
  ASSERT_TRUE(boot.link.up());
  ASSERT_TRUE(boot.reply(MSG_FW_STATUS, {FW_OK}));
  while (!boot.tx(0).empty()) {
  }
  EXPECT_EQ(boot.sent, (Sent{{MSG_FW_STATUS, 0}}));
  boot.rx(message(CH_STATE, 0, 0, MSG_UI_HEARTBEAT, {1, 0, 7, 0, 0, 0}), 1);
  EXPECT_EQ(boot.link.peerAck(), 0);
  EXPECT_TRUE(boot.msgs.empty());
  EXPECT_EQ(boot.link.counters().drops, 0u);

  // Everything else that is not for the loader counts, but uses its number
  boot.rx(message(CH_REL, 0, 0, MSG_CMD, cancel(1)), 1);
  EXPECT_EQ(boot.link.counters().drops, 1u);
  EXPECT_TRUE(boot.msgs.empty());
  // Also a heartbeat on the wrong channel
  boot.rx(message(CH_REL, 1, 0, MSG_UI_HEARTBEAT, {1, 0, 7, 0, 0, 0}), 1);
  EXPECT_EQ(boot.link.counters().drops, 2u);
  EXPECT_TRUE(boot.msgs.empty());
  boot.rx(message(CH_REL, 2, 0, MSG_FW_END), 1);
  EXPECT_EQ(boot.msgs.size(), 1u);
}

TEST(RtifRel, uiSendsHeartbeatsToTheLoader)
{
  Pair p(1000, RT_BOOT);
  p.runUntilUp(2000);
  p.run(500);
  ASSERT_TRUE(p.rt.reply(MSG_FW_STATUS, {FW_OK}));
  p.rt.accept = [](const Msg&) { return false; };
  const Bytes status = p.rt.tx(p.now);
  p.ui.rx(status, p.now);
  const Bytes beat = p.ui.unreliable(MSG_UI_HEARTBEAT, {1, 0, 7, 0, 0, 0});
  ASSERT_FALSE(beat.empty());
  p.rt.rx(beat, p.now);
  EXPECT_EQ(p.rt.link.peerAck(), 0);
}

// ---- Sessions ----

TEST_F(RelByHand, resetDropsEveryQueue)
{
  for (uint8_t n = 0; n < 8; n++) ASSERT_TRUE(rt.send(EVENT, event(n)));
  for (int n = 0; n < 4; n++) rt.tx(now);
  for (uint8_t n = 0; n < 5; n++)
    ASSERT_TRUE(rt.reply(MSG_CMD_RESULT, result(n)));
  rxRel(0, MSG_CMD, cancel(0), 1);
  EXPECT_EQ(rt.link.peerAck(), 1);

  rt.rx(hello(UI_ID, 0), now);
  EXPECT_FALSE(rt.link.up());
  EXPECT_EQ(rt.link.replyRoom(), 10);
  EXPECT_EQ(rt.link.peerAck(), 0xFF);
  EXPECT_FALSE(rt.send(EVENT, event(1)));
  EXPECT_FALSE(rt.reply(MSG_CMD_RESULT, result(1)));

  // Reliable messages are dropped while down, without an ack
  rxRel(0, MSG_CMD, cancel(1));
  EXPECT_EQ(rt.msgs.size(), 1u);
  Bytes msg = rt.tx(now);
  EXPECT_TRUE(isHello(msg));
  EXPECT_EQ(msg[2], 0xFF);
  EXPECT_TRUE(rt.tx(now + 100).empty());

  // Both streams start again at 0
  rt.rx(hello(UI_ID, RT_ID + 1), now + 100);
  ASSERT_TRUE(rt.link.up());
  EXPECT_TRUE(rt.tx(now + 100).empty());
  ASSERT_TRUE(rt.send(EVENT, event(20)));
  EXPECT_EQ(rt.tx(now + 100), eventMsg(0, 20));
  rxRel(0, MSG_CMD, cancel(2));
  EXPECT_EQ(rt.msgs.size(), 2u);
}

TEST_F(RelByHand, peerHoldsEveryHelloField)
{
  End ui(UI, UI_ID);
  ui.init(now);
  rt.cfg.debugBuild = 1;
  rt.cfg.boardId = 0xABCD;
  rt.cfg.resetCause = 3;
  rt.cfg.imageValid = 1;
  rt.init(now);
  rt.rx(hello(UI_ID, 0), now);
  ui.rx(rt.tx(now), now);
  const Hello expected = {
      RT,       {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7},
      1,        RT_ID,
      UI_ID,    0xABCD,
      3,        1,
      ENTRY_APP};
  EXPECT_EQ(bytesOf(ui.link.peer()), bytesOf(expected));

  // An invalid one does not replace it
  ui.rx(helloMsg(RT, 0, 0, rt.cfg.buildId), now);
  EXPECT_EQ(bytesOf(ui.link.peer()), bytesOf(expected));
  // A UI does not send the fields after peerBootId
  EXPECT_EQ(rt.link.peer().boardId, 0);
}

TEST(RtifRel, thousandMessagesBothWays)
{
  Pair p;
  p.latencyMs[0] = p.latencyMs[1] = 2;
  p.runUntilUp(2000);
  p.run(500);
  std::vector<std::pair<uint8_t, Bytes>> toRt, toUi;
  while (toRt.size() < 1000 || toUi.size() < 1000) {
    const uint8_t a = toRt.size(), b = toUi.size();
    if (toRt.size() < 1000 && p.ui.send(MSG_CMD, cancel(a)))
      toRt.push_back({MSG_CMD, cancel(a)});
    if (toUi.size() < 1000 && p.rt.send(EVENT, event(b)))
      toUi.push_back({EVENT, event(b)});
    p.step();
  }
  p.run(100);
  EXPECT_EQ(p.rt.msgs, toRt);
  EXPECT_EQ(p.ui.msgs, toUi);
  EXPECT_EQ(p.ui.link.counters().retransmits, 0u);
  EXPECT_EQ(p.rt.link.counters().retransmits, 0u);
  for (size_t i = 0; i < 1000; i++) ASSERT_EQ(p.ui.sent[i].second, (uint8_t)i);
}

// A HELLO of the RT waits while the task of the UI is blocked, and the RT
// resets in the meantime. The old HELLO brings the UI up in the ended session.
// The answer names that session, so it must not bring the RT up: the next
// message of the RT would be a duplicate for the UI, acknowledged but not
// executed.
TEST(RtifRel, oldHelloAfterReset)
{
  uint32_t now = 1000;
  End ui(UI, UI_ID);
  End rt(RT, RT_ID);
  ui.init(now);
  rt.init(now);

  // The RT is up, the UI is not yet. Its task blocks.
  ui.rx(rt.tx(now), now);
  now += 200;
  rt.rx(ui.tx(now), now);
  ASSERT_TRUE(rt.link.up());
  std::vector<Bytes> waiting = {rt.tx(now)};
  ASSERT_TRUE(isHello(waiting[0]));
  EXPECT_EQ(peerBootIdOf(waiting[0]), UI_ID);

  // The RT sends a message until it resets. Its next HELLO gets lost.
  ASSERT_TRUE(rt.send(EVENT, event(1)));
  for (;; now++) {
    const Bytes msg = rt.tx(now);
    if (!rt.link.up()) {
      EXPECT_TRUE(isHello(msg));
      break;
    }
    if (!msg.empty()) waiting.push_back(msg);
  }
  EXPECT_EQ(waiting.size(), 9u);

  // The UI goes on, and its answer arrives
  for (const Bytes& msg : waiting) ui.rx(msg, now);
  ASSERT_TRUE(ui.link.up());
  EXPECT_EQ(ui.msgs.size(), 1u);
  const Bytes answer = ui.tx(now);
  ASSERT_TRUE(isHello(answer));
  EXPECT_EQ(peerBootIdOf(answer), RT_ID);
  rt.rx(answer, now);
  EXPECT_FALSE(rt.link.up());

  // Both come up in the same new session
  const auto exchange = [&](uint32_t ms) {
    for (; ms > 0; ms--, now++) {
      const Bytes a = ui.tx(now), b = rt.tx(now);
      if (!a.empty()) rt.rx(a, now);
      if (!b.empty()) ui.rx(b, now);
    }
  };
  exchange(1000);
  ASSERT_TRUE(ui.link.up() && rt.link.up());

  // The next message of the RT has number 0 again. It is executed.
  rt.sent.clear();
  ASSERT_TRUE(rt.send(EVENT, event(2)));
  exchange(20);
  EXPECT_EQ(rt.sent, (Sent{{EVENT, 0}}));
  EXPECT_EQ(rt.link.peerAck(), 0);
  ASSERT_EQ(ui.msgs.size(), 2u);
  EXPECT_EQ(ui.msgs[1].second, event(2));
}

// A UI that has just started has received nothing: b2 is 0xFF. That must not
// acknowledge the message 255 of the session before.
TEST_F(RelByHand, heartbeatOfARestartedUi)
{
  for (int n = 0; n < 254; n++) {
    ASSERT_TRUE(rt.send(EVENT, event(n)));
    ASSERT_EQ(rt.tx(now)[1], n);
    rxAck(n);
  }
  for (uint8_t seq : {254, 255, 0, 1}) {
    ASSERT_TRUE(rt.send(EVENT, event(1)));
    ASSERT_EQ(rt.tx(now)[1], seq);
  }
  ASSERT_EQ(rt.link.peerAck(), 253);

  End ui(UI, UI_ID + RESTART);
  ui.init(now);
  const Bytes beat = ui.unreliable(MSG_UI_HEARTBEAT, {0, 0, 0, 0, 0, 0});
  EXPECT_EQ(beat[2], 0xFF);
  rt.rx(beat, now);
  EXPECT_EQ(rt.msgs.back().first, MSG_UI_HEARTBEAT);
  EXPECT_EQ(rt.link.peerAck(), 253);

  // The same number from a side that is up is an ack
  rxAck(255);
  EXPECT_EQ(rt.link.peerAck(), 255);
}

// One direction of a link, and what its messages must do. Each message carries
// its number.
struct Side {
  End* from;
  End* to;
  uint8_t type;
  uint32_t next = 0;                // number of the next message to queue
  std::deque<uint32_t> queue = {};  // queued, no sequence number yet
  std::deque<uint32_t> inFlight = {};
  std::set<uint32_t> executed = {};
  size_t seen = 0;
  size_t sentSeen = 0;
  uint8_t ack = 0xFF;
  uint32_t resetsSeen = 0;
  uint32_t resets = 0;  // of the sender, also before a restart

  Bytes payload(uint32_t n) const
  {
    const uint8_t lo = n, hi = n >> 8;
    return type == MSG_SYNC_COMMIT ? Bytes{lo, hi} : Bytes{lo, hi, 0};
  }

  void send()
  {
    if (from->send(type, payload(next))) queue.push_back(next++);
  }

  // The sender has restarted or reset, which drops its messages
  void dropped()
  {
    queue.clear();
    inFlight.clear();
    sentSeen = from->sent.size();
    ack = 0xFF;
    resetsSeen = from->link.counters().resets;
  }

  void restart(uint32_t now)
  {
    from->cfg.bootId += RESTART;
    from->init(now);
    dropped();
  }

  // In order, and at most once
  void checkExecuted()
  {
    for (; seen < to->msgs.size(); seen++) {
      if (to->msgs[seen].first != type) continue;
      const Bytes& m = to->msgs[seen].second;
      const uint32_t n = m[0] | m[1] << 8;
      ASSERT_TRUE(executed.empty() || n > *executed.rbegin());
      executed.insert(n);
    }
  }

  // Only messages that were executed. Call it after checkExecuted().
  void checkAcked()
  {
    const uint32_t newResets = from->link.counters().resets - resetsSeen;
    if (newResets) {
      resets += newResets;
      dropped();
      return;
    }
    for (; ack != from->link.peerAck(); ack++) {
      ASSERT_FALSE(inFlight.empty());
      ASSERT_TRUE(executed.count(inFlight.front())) << inFlight.front();
      inFlight.pop_front();
    }
    for (; sentSeen < from->sent.size(); sentSeen++) {
      inFlight.push_back(queue.front());
      queue.pop_front();
    }
  }
};

// Random loss, interruptions long enough for link resets, restarts of both
// ends, and blocked tasks
struct RandomFaults {
  Pair p;
  std::mt19937 rng;
  Side sides[2] = {{&p.ui, &p.rt, MSG_SYNC_COMMIT},
                   {&p.rt, &p.ui, MSG_PASSTHRU_DATA}};
  bool dead[2] = {false, false};
  uint32_t restarts = 0;

  RandomFaults(uint32_t seed, uint32_t lossPercent) : rng(seed)
  {
    p.latencyMs[0] = rng() % 25;
    p.latencyMs[1] = rng() % 25;
    p.lose = [this, lossPercent](Pair::Dir dir, const Bytes&) {
      return dead[dir] || rng() % 100 < lossPercent;
    };
  }

  void interrupt(int ms)
  {
    if (ms % 2500 == 0) dead[0] = rng() % 2, dead[1] = rng() % 2;
    if (ms % 2500 == 1600) dead[0] = dead[1] = false;
  }

  void blockOrRestart(int i)
  {
    if (rng() % 3000 == 0) p.blockedUntil[i] = p.now + rng() % 2500;
    if (rng() % 5000 == 0) {
      sides[i].restart(p.now);
      restarts++;
    }
  }

  void send(int i, int ms)
  {
    const Pair::Dir dir = (Pair::Dir)i;
    if (!p.runs(dir)) return;
    if (rng() % 8 == 0) sides[i].send();
    if (ms % 50 == 0)
      p.put(dir, i == 0 ? p.ui.unreliable(MSG_UI_HEARTBEAT,
                                          {UI_RUNNING, 0, 0, 0, 0, 0})
                        : p.rt.unreliable(MSG_STATE_MIN, Bytes(5, 0)));
  }

  void run(int duration)
  {
    for (int ms = 0; ms < duration; ms++) {
      interrupt(ms);
      for (int i = 0; i < 2; i++) {
        blockOrRestart(i);
        send(i, ms);
      }
      p.step();
      for (Side& s : sides) {
        s.checkExecuted();
        s.checkAcked();
      }
      ASSERT_FALSE(testing::Test::HasFatalFailure()) << "at " << ms << " ms";
    }
  }

  // Without faults the link recovers, and everything queued then arrives
  void recover()
  {
    p.lose = nullptr;
    p.blockedUntil[0] = p.blockedUntil[1] = p.now;
    p.run(3000);
    ASSERT_TRUE(p.bothUp());
    for (Side& s : sides) {
      const Bytes last = s.payload(s.next);
      ASSERT_TRUE(s.from->send(s.type, last));
      p.run(200);
      ASSERT_EQ(s.to->msgs.back().second, last);
    }
  }
};

// Messages arrive in order, at most once, and no message is acknowledged that
// was not executed
TEST(RtifRel, randomLossAndResets)
{
  uint32_t resets = 0, restarts = 0, retransmits = 0, executed = 0;
  for (int run = 0; run < 120; run++) {
    SCOPED_TRACE(run);
    RandomFaults t(run, 10 * (run % 6));
    ASSERT_NO_FATAL_FAILURE(t.run(10000));
    ASSERT_NO_FATAL_FAILURE(t.recover());
    for (const Side& s : t.sides) {
      resets += s.resets;
      executed += s.executed.size();
    }
    restarts += t.restarts;
    retransmits += t.p.ui.link.counters().retransmits;
  }
  // The test did cover what it is for
  EXPECT_GT(resets, 100u);
  EXPECT_GT(restarts, 100u);
  EXPECT_GT(retransmits, 1000u);
  EXPECT_GT(executed, 10000u);
}

TEST(RtifRel, resetFromEachSide)
{
  for (int side = 0; side < 2; side++) {
    Pair p;
    p.latencyMs[0] = p.latencyMs[1] = 5;
    p.runUntilUp(2000);
    p.run(500);
    End& a = side == 0 ? p.ui : p.rt;
    End& b = side == 0 ? p.rt : p.ui;
    const uint8_t type = side == 0 ? (uint8_t)MSG_CMD : EVENT;
    const auto body = side == 0 ? cancel : event;
    ASSERT_TRUE(a.send(type, body(1)));
    p.run(50);
    EXPECT_EQ(b.msgs.size(), 1u);

    // The other side stops taking messages until the link resets
    b.accept = [](const Msg&) { return false; };
    ASSERT_TRUE(a.send(type, body(2)));
    uint32_t ms = 0;
    for (; a.link.up() && ms < 3000; ms++) p.step();
    EXPECT_NEAR(ms, 1411, 1);
    b.accept = nullptr;
    EXPECT_LT(p.runUntilUp(2000), 1000u);
    EXPECT_EQ(a.link.counters().resets, 1u);
    EXPECT_EQ(b.link.counters().resets, 1u);
    p.run(500);
    EXPECT_EQ(b.msgs.size(), 1u);  // the old message was dropped

    a.sent.clear();
    ASSERT_TRUE(a.send(type, body(3)));
    p.run(50);
    EXPECT_EQ(a.sent, (Sent{{type, 0}}));
    ASSERT_EQ(b.msgs.size(), 2u);
    EXPECT_EQ(b.msgs[1].second, body(3));
  }
}
