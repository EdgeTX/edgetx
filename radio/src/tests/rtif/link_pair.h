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

#pragma once

#include <gtest/gtest.h>
#include <string.h>

#include <deque>
#include <functional>
#include <utility>

#include "messages.h"
#include "rtif/rtif_link.h"

typedef std::vector<rtif::LinkEvent> Events;

// Boot IDs. The low byte counts sessions, a restart changes the bits above it.
constexpr uint32_t UI_ID = 0x1100;
constexpr uint32_t RT_ID = 0x2200;
constexpr uint32_t RESTART = 0x100;

// One end of a link with a record of its callbacks
struct End {
  rtif::Link link = {};  // zero before init(), like a static object
  rtif::LinkConfig cfg = {};
  std::vector<rtif::LinkEvent> events;
  std::vector<std::pair<uint8_t, Bytes>> msgs;
  std::vector<std::pair<uint8_t, uint8_t>> sent;  // type, seq from onSent
  std::function<bool(const rtif::Msg&)> accept;   // false: not received
  std::vector<rtif::RelEntry> fifo;
  std::vector<rtif::RelEntry> replies;

  explicit End(rtif::Role role, uint32_t bootId) :
      fifo(8), replies(role == rtif::UI ? 0 : 10)
  {
    cfg.role = role;
    cfg.bootId = bootId;
    for (uint8_t i = 0; i < sizeof(cfg.buildId); i++) cfg.buildId[i] = 0xB0 + i;
    if (role == rtif::RT_BOOT) cfg.entry = rtif::ENTRY_UPDATE_CMD;
    cfg.ctx = this;
    cfg.onMsg = [](void* ctx, const rtif::Msg& m) {
      End& end = *(End*)ctx;
      if (end.accept && !end.accept(m)) return false;
      end.msgs.push_back({m.type, Bytes(m.p, m.p + m.len)});
      return true;
    };
    cfg.onLink = [](void* ctx, rtif::LinkEvent event) {
      ((End*)ctx)->events.push_back(event);
    };
    cfg.onSent = [](void* ctx, const rtif::Msg& m, uint8_t seq) {
      ((End*)ctx)->sent.push_back({m.type, seq});
    };
    cfg.fifo = fifo.data();
    cfg.fifoSize = fifo.size();
    cfg.reply = replies.data();
    cfg.replySize = replies.size();
  }
  End(const End&) = delete;  // cfg.ctx points to this object

  void init(uint32_t now) { link.init(cfg, now); }

  void rx(const Bytes& msg, uint32_t now)
  {
    link.rx(msg.data(), msg.size(), now);
  }

  Bytes tx(uint32_t now)
  {
    uint8_t msg[rtif::MAX_MSG];
    const size_t len = link.tx(msg, now);
    return Bytes(msg, msg + len);
  }

  bool send(uint8_t type, const Bytes& payload)
  {
    return link.send(type, payload.data(), payload.size());
  }

  bool reply(uint8_t type, const Bytes& payload)
  {
    return link.reply(type, payload.data(), payload.size());
  }

  Bytes unreliable(uint8_t type, const Bytes& payload)
  {
    uint8_t msg[rtif::MAX_MSG];
    const size_t len =
        link.unreliable(type, payload.data(), payload.size(), msg);
    return Bytes(msg, msg + len);
  }
};

// From a side that is up, so the ack is valid
inline Bytes message(uint8_t ch, uint8_t seq, uint8_t ack, uint8_t type,
                     const Bytes& payload = {})
{
  return Bytes{(uint8_t)(ch << 6 | 1), seq, ack, type} + payload;
}

// The same message from a side that is not up
inline Bytes fromDown(Bytes msg)
{
  msg[0] &= ~1;
  return msg;
}

inline Bytes helloMsg(uint8_t role, uint32_t bootId, uint32_t peerBootId,
                      const uint8_t (&buildId)[8])
{
  Bytes p = helloFrom(role, bootId, peerBootId);
  for (int i = 0; i < 8; i++)
    p[offsetof(rtif::Hello, buildId) + i] = buildId[i];
  return fromDown(message(rtif::CH_LINK, 0, 0xFF, rtif::MSG_HELLO, p));
}

inline bool isHello(const Bytes& msg)
{
  return !msg.empty() && msg[3] == rtif::MSG_HELLO;
}

inline rtif::Hello helloOf(const Bytes& msg)
{
  rtif::Hello h = {};
  memcpy(&h, msg.data() + rtif::HEADER_LEN, msg.size() - rtif::HEADER_LEN);
  return h;
}

inline uint32_t bootIdOf(const Bytes& hello) { return helloOf(hello).bootId; }

inline uint32_t peerBootIdOf(const Bytes& hello)
{
  return helloOf(hello).peerBootId;
}

// An RT end, driven by hand with the messages of a UI
struct RtByHand : public testing::Test {
  End rt{rtif::RT, RT_ID};
  uint32_t now = 1000;

  void SetUp() override { rt.init(now); }

  Bytes hello(uint32_t bootId, uint32_t peerBootId)
  {
    return helloMsg(rtif::UI, bootId, peerBootId, rt.cfg.buildId);
  }

  void bringUp()
  {
    rt.tx(now);
    rt.rx(hello(UI_ID, RT_ID), now);
    ASSERT_TRUE(rt.link.up());
    now += 200;
    rt.events.clear();
  }

  // Runs tx() every ms, returns the times at which a HELLO was sent
  std::vector<uint32_t> hellosUntil(uint32_t end, std::vector<uint32_t>* ids,
                                    std::vector<uint32_t>* ownIds = nullptr)
  {
    std::vector<uint32_t> times;
    for (; now < end; now++) {
      const Bytes msg = rt.tx(now);
      if (!isHello(msg)) continue;
      times.push_back(now);
      if (ids) ids->push_back(peerBootIdOf(msg));
      if (ownIds) ownIds->push_back(bootIdOf(msg));
    }
    return times;
  }
};

// Two ends, connected by a message queue with a latency for each direction.
// Every step is 1 ms, in which each end sends at most one message of its Link.
struct Pair {
  enum Dir { UP_LINK = 0, DOWN_LINK = 1 };  // UI to RT, RT to UI

  End ui;
  End rt;
  uint32_t now;
  uint32_t startMs[2] = {0, 0};  // an end is off until then
  uint32_t latencyMs[2] = {0, 0};
  // The task of an end is blocked until then. Its messages wait.
  uint32_t blockedUntil[2];
  std::function<bool(Dir, const Bytes&)> lose;  // true: message gets lost
  std::function<void(Dir, const Bytes&)> onTx;

  explicit Pair(uint32_t start = 1000, rtif::Role rtRole = rtif::RT) :
      ui(rtif::UI, UI_ID),
      rt(rtRole, RT_ID),
      now(start),
      blockedUntil{start, start},
      start_(start)
  {
  }

  bool bothUp() const { return ui.link.up() && rt.link.up(); }

  void step()
  {
    receive(DOWN_LINK, ui);
    receive(UP_LINK, rt);
    if (runs(UP_LINK)) put(UP_LINK, ui.tx(now));
    if (runs(DOWN_LINK)) put(DOWN_LINK, rt.tx(now));
    now++;
  }

  bool runs(Dir sender)
  {
    return isOn(sender) && (int32_t)(now - blockedUntil[sender]) >= 0;
  }

  // Sends a message, does nothing if it is empty
  void put(Dir dir, const Bytes& msg)
  {
    if (msg.empty()) return;
    if (onTx) onTx(dir, msg);
    if (lose && lose(dir, msg)) return;
    queue_[dir].push_back({now + latencyMs[dir], msg});
  }

  void run(uint32_t ms)
  {
    while (ms--) step();
  }

  // Returns the time until both ends are up, or limitMs
  uint32_t runUntilUp(uint32_t limitMs)
  {
    uint32_t ms = 0;
    while (ms < limitMs && !bothUp()) {
      step();
      ms++;
    }
    return ms;
  }

 private:
  struct InFlight {
    uint32_t atMs;
    Bytes msg;
  };

  uint32_t start_;
  bool started_[2] = {false, false};
  std::deque<InFlight> queue_[2];

  bool isOn(Dir sender)
  {
    if (!started_[sender] && now - start_ >= startMs[sender]) {
      started_[sender] = true;
      (sender == UP_LINK ? ui : rt).init(now);
    }
    return started_[sender];
  }

  void receive(Dir dir, End& to)
  {
    const Dir receiver = dir == UP_LINK ? DOWN_LINK : UP_LINK;
    const bool on = isOn(receiver);
    if (on && !runs(receiver)) return;
    auto& q = queue_[dir];
    while (!q.empty() && (int32_t)(now - q.front().atMs) >= 0) {
      const Bytes msg = q.front().msg;
      q.pop_front();
      if (on) to.rx(msg, now);
    }
  }
};
