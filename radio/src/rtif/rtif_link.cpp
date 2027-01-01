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

#include "rtif/rtif_link.h"

#include <string.h>

namespace rtif
{

namespace
{

constexpr uint32_t HELLO_INTERVAL_MS = 200;
constexpr uint32_t PING_INTERVAL_MS = 500;

constexpr uint8_t MAX_TRIES = 8;
constexpr uint8_t ACK_COUNT = 2;
constexpr uint32_t ACK_DELAY_MS = 10;

constexpr uint32_t UI_ALIVE_MS = 300;
constexpr uint32_t UI_LOOP_MS = 5000;
constexpr uint32_t UI_LINK_ON_MS = 1000;
constexpr uint32_t UI_LINK_ON_GAP_MS = 300;

// Time from a try to the next one, or to the link reset after the last one:
// 30, 60, 120, then always 240 ms
uint32_t retryDelay(uint8_t tries)
{
  return 30u << (tries < 4 ? tries - 1 : 3);
}

// Also for len 0 with a null pointer, which memcpy() does not allow
void copy(void* to, const void* from, size_t len)
{
  if (len) memcpy(to, from, len);
}

}  // namespace

void Link::init(const LinkConfig& cfg, uint32_t nowMs)
{
  cfg_ = cfg;
  if (cfg_.bootId == 0) cfg_.bootId = 1;
  counters_ = {};
  peer_ = {};
  up_ = false;
  buildMatch_ = false;
  helloDue_ = false;
  helloMs_ = nowMs - HELLO_INTERVAL_MS;  // the first HELLO is due now
  pingMs_ = nowMs - PING_INTERVAL_MS;
  fifo_ = {cfg.fifo, cfg.fifoSize, 0, 0};
  replies_ = {cfg.reply, cfg.replySize, 0, 0};
  reset();
}

// Clears the session with everything in the queues, so both streams start
// again at sequence number 0. The next session gets another boot ID, so that an
// old HELLO, which names the ended session, cannot bring this side up.
void Link::reset()
{
  const bool wasUp = up_;
  up_ = false;
  pongDue_ = false;
  fifo_.count = 0;
  replies_.count = 0;
  inFlight_ = 0;
  acked_ = 0xFF;
  rxNext_ = 0;
  ackOwed_ = 0;
  if (wasUp) {
    cfg_.bootId = (cfg_.bootId & ~0xFFu) | ((cfg_.bootId + 1) & 0xFF);
    if (cfg_.bootId == 0) cfg_.bootId = 1;
    counters_.resets++;
    cfg_.onLink(cfg_.ctx, LINK_DOWN);
  }
}

void Link::rx(const uint8_t* msg, size_t len, uint32_t nowMs)
{
  if (len < HEADER_LEN || len > MAX_MSG) {
    counters_.drops++;
    return;
  }

  // The ack counts in every message, also in one that is dropped below. A peer
  // that is not up has none: its 0xFF is not the ack of message 255.
  if (msg[0] & 1) onAck(msg[2]);

  const uint8_t ch = msg[0] >> 6;
  const Msg m = {msg[3], msg + HEADER_LEN, (uint8_t)(len - HEADER_LEN)};

  // Sent in every link state. The loader needs only the ack.
  if (cfg_.role == RT_BOOT && ch == CH_STATE && m.type == MSG_UI_HEARTBEAT)
    return;

  const bool valid =
      (msg[0] & 0x3E) == 0 && checkMsg(cfg_.role, frozenOnly(), ch, m);
  if (ch == CH_REL) {
    onRel(msg[1], m, valid, nowMs);
    return;
  }
  if (!valid) {
    counters_.drops++;
    return;
  }

  switch (m.type) {
    case MSG_HELLO:
      onHello(m, nowMs);
      break;
    case MSG_ACK:
      break;
    case MSG_PING:
      onPing(m, nowMs);
      break;
    default:
      cfg_.onMsg(cfg_.ctx, m);
  }
}

void Link::onAck(uint8_t ack)
{
  // Anything but the sequence numbers in flight is old or wrong
  const uint8_t count = ack - acked_;
  if (count > inFlight_) return;
  inFlight_ -= count;
  acked_ = ack;
}

void Link::onRel(uint8_t seq, const Msg& m, bool valid, uint32_t nowMs)
{
  if (!up_) return;

  const uint8_t behind = rxNext_ - seq;
  if (behind > WINDOW) return;  // a message before it is missing
  if (behind == 0) {
    // An invalid message uses its sequence number, else the peer would repeat
    // it until the link resets
    if (!valid)
      counters_.drops++;
    else if (!cfg_.onMsg(cfg_.ctx, m))
      return;
    rxNext_++;
  }
  // else a duplicate: our ack was lost, so send it again

  ackMs_ = nowMs;
  if (ackOwed_ < ACK_COUNT) ackOwed_++;
}

void Link::onHello(const Msg& m, uint32_t nowMs)
{
  const uint32_t lastBootId = peer_.bootId;
  // Every HELLO that this side accepts has the same length
  copy(&peer_, m.p, m.len);

  // A loader can have the same build ID as the UI, but has only the frozen
  // messages
  buildMatch_ = cfg_.role != RT_BOOT && peer_.role != RT_BOOT &&
                memcmp(peer_.buildId, cfg_.buildId, sizeof(cfg_.buildId)) == 0;

  const bool changed = lastBootId != 0 && peer_.bootId != lastBootId;
  const bool restarted = changed && (peer_.bootId ^ lastBootId) >> 8 != 0;
  if (changed || (up_ && peer_.peerBootId == 0)) {
    reset();
    if (restarted) cfg_.onLink(cfg_.ctx, PEER_RESTART);
  }
  // Also after a reset by this HELLO: cfg_.bootId is then the new one
  if (!up_ && peer_.peerBootId == cfg_.bootId) {
    up_ = true;
    cfg_.onLink(cfg_.ctx, LINK_UP);
  }

  // Every HELLO gets an answer, also while up: the peer may have lost the one
  // it needs to come up. An answer within the interval is dropped and not
  // delayed, so two sides that are up fall silent if the round trip is shorter
  // than the interval.
  if (nowMs - helloMs_ >= HELLO_INTERVAL_MS) helloDue_ = true;
}

void Link::onPing(const Msg& m, uint32_t nowMs)
{
  if (nowMs - pingMs_ < PING_INTERVAL_MS) return;
  pingMs_ = nowMs;
  copy(&pongT_, m.p, sizeof(pongT_));
  pongDue_ = true;
}

size_t Link::build(uint8_t* msg, uint8_t ch, uint8_t seq, uint8_t type,
                   const void* payload, uint8_t len)
{
  ackOwed_ = 0;  // every message carries the ack
  msg[0] = ch << 6 | up_;
  msg[1] = seq;
  msg[2] = rxNext_ - 1;
  msg[3] = type;
  copy(msg + HEADER_LEN, payload, len);
  return HEADER_LEN + len;
}

size_t Link::buildHello(uint8_t* msg, uint32_t nowMs)
{
  helloDue_ = false;
  helloMs_ = nowMs;

  Hello h;
  h.role = cfg_.role;
  copy(h.buildId, cfg_.buildId, sizeof(h.buildId));
  h.debugBuild = cfg_.debugBuild;
  h.bootId = cfg_.bootId;
  h.peerBootId = peer_.bootId;
  h.boardId = cfg_.boardId;
  h.resetCause = cfg_.resetCause;
  h.imageValid = cfg_.imageValid;
  h.entry = cfg_.entry;
  return build(msg, CH_LINK, 0, MSG_HELLO, &h,
               cfg_.role == UI ? HELLO_UI_LEN : sizeof(h));
}

// The oldest message in flight whose next try, or link reset, is due
bool Link::findDue(uint32_t nowMs, uint8_t& seq)
{
  for (uint8_t i = 1; i <= inFlight_; i++) {
    seq = acked_ + i;
    const Slot& s = slot(seq);
    if (nowMs - s.sentMs >= retryDelay(s.tries)) return true;
  }
  return false;
}

size_t Link::buildRel(uint8_t* msg, uint8_t seq, uint32_t nowMs)
{
  Slot& s = slot(seq);
  s.tries++;
  s.sentMs = nowMs;
  return build(msg, CH_REL, seq, s.entry.type, s.entry.payload, s.entry.len);
}

// Moves the first message of the queue into the window
size_t Link::buildNew(uint8_t* msg, Queue& q, uint32_t nowMs)
{
  inFlight_++;
  const uint8_t seq = acked_ + inFlight_;
  Slot& s = slot(seq);
  s.entry = q.at(0);
  s.tries = 0;
  q.head = (q.head + 1) % q.size;
  q.count--;
  const size_t len = buildRel(msg, seq, nowMs);
  if (cfg_.onSent)
    cfg_.onSent(cfg_.ctx, {s.entry.type, s.entry.payload, s.entry.len}, seq);
  return len;
}

size_t Link::tx(uint8_t* msg, uint32_t nowMs)
{
  uint8_t seq;
  bool due = findDue(nowMs, seq);
  if (due && slot(seq).tries >= MAX_TRIES) {
    reset();
    due = false;
  }

  if (helloDue_ || (!up_ && nowMs - helloMs_ >= HELLO_INTERVAL_MS))
    return buildHello(msg, nowMs);

  if (due) {
    counters_.retransmits++;
    return buildRel(msg, seq, nowMs);
  }
  if (inFlight_ < WINDOW) {
    if (replies_.count > 0) return buildNew(msg, replies_, nowMs);
    if (fifo_.count > 0) return buildNew(msg, fifo_, nowMs);
  }

  if (pongDue_) {
    pongDue_ = false;
    return build(msg, CH_LINK, 0, MSG_PONG, &pongT_, sizeof(pongT_));
  }
  if (ackOwed_ >= ACK_COUNT || (ackOwed_ > 0 && nowMs - ackMs_ >= ACK_DELAY_MS))
    return build(msg, CH_LINK, 0, MSG_ACK, nullptr, 0);
  return 0;
}

// A loader is checked like the RT: it ignores the heartbeats of the UI, but
// needs the acknowledgement in their header
bool Link::peerAccepts(uint8_t ch, const Msg& m) const
{
  return checkMsg(cfg_.role == UI ? RT : UI, frozenOnly(), ch, m);
}

size_t Link::unreliable(uint8_t type, const void* payload, uint8_t len,
                        uint8_t* msg)
{
  const Msg m = {type, (const uint8_t*)payload, len};
  for (uint8_t ch = CH_LINK; ch <= CH_STATE; ch++)
    if (peerAccepts(ch, m)) return build(msg, ch, 0, type, payload, len);
  return 0;
}

bool Link::push(Queue& q, uint8_t type, const void* payload, uint8_t len)
{
  if (!up_ || q.count >= q.size ||
      !peerAccepts(CH_REL, {type, (const uint8_t*)payload, len}))
    return false;
  RelEntry& e = q.at(q.count++);
  e.type = type;
  e.len = len;
  copy(e.payload, payload, len);
  return true;
}

bool Link::send(uint8_t type, const void* payload, uint8_t len)
{
  return push(fifo_, type, payload, len);
}

bool Link::reply(uint8_t type, const void* payload, uint8_t len)
{
  return push(replies_, type, payload, len);
}

void Link::dropQueued(bool (*pred)(const Msg& m))
{
  uint8_t kept = 0;
  for (uint8_t i = 0; i < fifo_.count; i++) {
    const RelEntry& e = fifo_.at(i);
    if (pred({e.type, e.payload, e.len})) continue;
    if (kept != i) fifo_.at(kept) = e;
    kept++;
  }
  fifo_.count = kept;
}

bool UiMonitor::isLost(uint32_t nowMs) const
{
  return nowMs - heartbeatMs_ >= UI_ALIVE_MS ||
         nowMs - advanceMs_ >= UI_LOOP_MS;
}

void UiMonitor::heartbeat(uint8_t uiState, uint32_t loopCounter, uint32_t nowMs)
{
  // A gap must not go unseen if eval() did not run during it
  if (isLost(nowMs)) lost_ = true;
  heartbeatMs_ = nowMs;

  // The UI never goes back to starting, so a later "starting" counts as
  // "running"
  if (uiState == UI_RUNNING) running_ = true;

  if (loopCounter == counter_) return;
  if (running_ && (!steady_ || nowMs - advanceMs_ >= UI_LINK_ON_GAP_MS)) {
    steady_ = true;
    steadyMs_ = nowMs;
  }
  counter_ = loopCounter;
  advanceMs_ = nowMs;
}

void UiMonitor::newBootId()
{
  running_ = false;
  steady_ = false;
  lost_ = true;
}

bool UiMonitor::eval(uint32_t nowMs)
{
  if (nowMs - advanceMs_ >= UI_LINK_ON_GAP_MS) steady_ = false;

  if (lost_ || isLost(nowMs))
    alive_ = false;
  else if (steady_ && nowMs - steadyMs_ >= UI_LINK_ON_MS)
    alive_ = true;
  lost_ = false;
  return alive_;
}

}  // namespace rtif
