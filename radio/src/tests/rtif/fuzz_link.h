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

// One end of a link for the fuzz targets, with checks of the link rules. A
// violation ends the process.

#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <memory>
#include <set>

#include "messages.h"
#include "stubs.h"

#define FUZZ_CHECK(condition)                                         \
  do {                                                                \
    if (!(condition)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
      abort();                                                        \
    }                                                                 \
  } while (0)

int fuzzStream(const uint8_t* data, size_t size);
int fuzzFrames(const uint8_t* data, size_t size);

class FuzzInput
{
 public:
  FuzzInput(const uint8_t* data, size_t size) : p_(data), end_(data + size) {}

  bool empty() const { return p_ == end_; }
  uint8_t next() { return empty() ? 0 : *p_++; }

  Bytes bytes(size_t n)
  {
    n = std::min(n, (size_t)(end_ - p_));
    const Bytes result(p_, p_ + n);
    p_ += n;
    return result;
  }

 private:
  const uint8_t* p_;
  const uint8_t* end_;
};

class FuzzEnd
{
 public:
  // Bits of setup: 0-1 role, 2 link up, 3 other build, 4 the peer is a loader
  explicit FuzzEnd(uint8_t setup) : buffer_(500)
  {
    const rtif::Buffer buffer = {buffer_.data(), (uint32_t)buffer_.size()};
    switch (setup & 3) {
      case 0:
        rt_ = std::make_unique<rtif::RtStub>(buffer);
        start(*rt_);
        break;
      case 1:
        loader_ = std::make_unique<rtif::LoaderStub>(buffer);
        start(*loader_);
        break;
      default:
        ui_ = std::make_unique<rtif::UiStub>(buffer);
        start(*ui_);
    }
    if (ui_)
      peerRole_ = setup & 0x10 ? rtif::RT_BOOT : rtif::RT;
    else
      peerRole_ = rtif::UI;
    if (setup & 8) peerBuildId_ = 1;
    poll();
    if (setup & 4) {
      hello(0);
      FUZZ_CHECK(stub_->link.up());
    }
  }

  // Received bytes
  void rx(uint8_t byte)
  {
    size_t len;
    const uint8_t* msg = shadow_.push(byte, len);
    if (msg) before(Bytes(msg, msg + len));
    executed_ = 0;
    stub_->rxByte(byte, now_);
    if (msg)
      after();
    else
      FUZZ_CHECK(executed_ == 0);
  }

  // A received message with valid framing
  void rxMessage(const Bytes& msg)
  {
    uint8_t wire[rtif::MAX_WIRE];
    const size_t len = rtif::encodeFrame(msg.data(), msg.size(), wire);
    for (size_t i = 0; i < len; i++) rx(wire[i]);
  }

  // Sends all that is due
  void poll()
  {
    uint8_t wire[rtif::MAX_WIRE];
    for (int n = 0;; n++) {
      FUZZ_CHECK(n < 64);
      const size_t len = stub_->poll(wire, now_);
      if (!stub_->link.up()) memset(tries_, 0, sizeof(tries_));
      if (len == 0) break;
      lastSent_ = Bytes(wire, wire + len);
      sent(lastSent_);
    }
    // The 8th try is the last one, then the link resets
    for (int i = 1; stub_->link.up() && i <= 4; i++) {
      const uint8_t seq = stub_->link.peerAck() + i;
      FUZZ_CHECK(tries_[seq] < 8 || now_ - sentMs_[seq] < 240);
    }
  }

  // One of the events that are not received bytes
  void action(uint8_t kind, uint8_t arg)
  {
    switch (kind % 7) {
      case 0:  // time passes
        for (int ms = 0; ms <= arg % 32; ms++) {
          now_++;
          poll();
        }
        break;
      case 1:  // the task was blocked
        now_ += arg * 8;
        break;
      case 2: {  // echo
        const bool wasUp = stub_->link.up();
        const Bytes echo = lastSent_;
        for (uint8_t b : echo) rx(b);
        FUZZ_CHECK(wasUp || !stub_->link.up());
        break;
      }
      case 3:  // messages to send
        for (int n = 0; n <= arg % 16; n++) queue(arg);
        break;
      case 4: {  // a transport without framing delivers a wrong length
        const Bytes msg(arg % 2 ? arg / 2 % 4 : rtif::MAX_MSG + 1 + arg, 0);
        before(msg);
        executed_ = 0;
        stub_->link.rx(msg.data(), msg.size(), now_);
        FUZZ_CHECK(executed_ == 0);
        break;
      }
      case 5:
        hello(arg);
        break;
      case 6:
        if (ui_) uiRequest(arg);
        if (rt_) rt_->uiAlive(now_);
        break;
    }
  }

  // Next sequence number in order, and the last one that this end has sent
  uint8_t nextSeq() const { return ack() + 1; }
  uint8_t lastSeq() const { return lastSeq_; }

  // Received messages with an ack that moved peerAck(), of all objects. Shows
  // that the seeds reach this part.
  static uint32_t& acksSeen()
  {
    static uint32_t count = 0;
    return count;
  }

  // Types of the messages that a stub accepted. For CMD 0x100 + cmdId.
  static std::set<int>& typesSeen()
  {
    static std::set<int> types;
    return types;
  }

  // The same for received HELLOs that ended a session and began the next one
  static uint32_t& sessionChangesSeen()
  {
    static uint32_t count = 0;
    return count;
  }

 private:
  Bytes buffer_;  // exact size on the heap, for ASan
  std::unique_ptr<rtif::RtStub> rt_;
  std::unique_ptr<rtif::LoaderStub> loader_;
  std::unique_ptr<rtif::UiStub> ui_;
  rtif::Stub* stub_ = nullptr;  // one of the three
  rtif::Assembler shadow_;
  uint32_t now_ = 0xFFFFF000;  // the clock wraps around soon
  uint8_t peerRole_ = 0;
  uint8_t peerBuildId_ = 0;
  uint32_t peerBootId_ = 0x6400;
  uint32_t ownBootId_ = 0;
  Bytes lastSent_;

  int executed_ = 0;
  uint8_t tries_[256] = {};
  uint32_t sentMs_[256] = {};
  uint8_t lastSeq_ = 0xFF;

  // State before the message
  Bytes msg_;
  bool wasUp_ = false;
  uint32_t resetsBefore_ = 0;
  uint8_t ackBefore_ = 0;
  uint8_t peerAckBefore_ = 0;

  template <class T>
  void start(T& stub)
  {
    stub_ = &stub;
    stub.observerCtx = this;
    stub.onAccepted = [](void* ctx, const rtif::Msg& m) {
      ((FuzzEnd*)ctx)->executed_++;
      typesSeen().insert(m.type == rtif::MSG_CMD ? 0x100 + m.p[0] : m.type);
    };
    stub.onSent = [](void* ctx, const rtif::Msg&, uint8_t seq) {
      FuzzEnd& end = *(FuzzEnd*)ctx;
      end.tries_[seq] = 0;
      end.lastSeq_ = seq;
    };
    stub.start(now_);
  }

  // The boot ID that the link reports, taken from the next HELLO of a copy of
  // the link. While the link is up, the ID does not change.
  void readOwnBootId()
  {
    if (stub_->link.up()) return;
    uint8_t msg[rtif::MAX_MSG];
    rtif::Link copy = stub_->link;
    const size_t len = copy.tx(msg, now_ + 200);
    FUZZ_CHECK(len > rtif::HEADER_LEN && msg[3] == rtif::MSG_HELLO);
    rtif::Hello h = {};
    memcpy(&h, msg + rtif::HEADER_LEN, len - rtif::HEADER_LEN);
    ownBootId_ = h.bootId;
  }

  // The b2 that the link would send now, taken from a copy of the link
  uint8_t ack() const
  {
    const rtif::UiHeartbeat beat = {};
    const rtif::StateMin state = {};
    uint8_t msg[rtif::MAX_MSG];
    rtif::Link copy = stub_->link;
    const size_t len =
        ui_ ? copy.unreliable(rtif::MSG_UI_HEARTBEAT, &beat, sizeof(beat), msg)
            : copy.unreliable(rtif::MSG_STATE_MIN, &state, sizeof(state), msg);
    FUZZ_CHECK(len > 0);
    return msg[2];
  }

  void before(const Bytes& msg)
  {
    msg_ = msg;
    readOwnBootId();
    wasUp_ = stub_->link.up();
    resetsBefore_ = stub_->link.counters().resets;
    ackBefore_ = ack();
    peerAckBefore_ = stub_->link.peerAck();
  }

  void after()
  {
    const bool isUp = stub_->link.up();
    const bool isRel = msg_[0] >> 6 == rtif::CH_REL;
    const uint8_t ackNow = ack();
    FUZZ_CHECK(executed_ <= 1);

    if (!isUp) {
      FUZZ_CHECK(ackNow == 0xFF);
      FUZZ_CHECK(!isRel || executed_ == 0);
      memset(tries_, 0, sizeof(tries_));
      return;
    }
    if (stub_->link.counters().resets != resetsBefore_) {
      // One HELLO ended the session and began the next one, which has the next
      // number in the low byte of our boot ID
      ownBootId_ = nextSession(ownBootId_);
      sessionChangesSeen()++;
      memset(tries_, 0, sizeof(tries_));
      wasUp_ = false;
    }
    if (!wasUp_) {
      // Only a HELLO of the peer that knows our boot ID
      FUZZ_CHECK(ackNow == 0xFF);
      rtif::Hello h = {};
      FUZZ_CHECK(msg_[3] == rtif::MSG_HELLO);
      memcpy(&h, &msg_[4], std::min(msg_.size() - 4, sizeof(h)));
      FUZZ_CHECK((h.role == rtif::UI) == !ui_);
      FUZZ_CHECK(h.peerBootId == ownBootId_);
      return;
    }

    // Only the next message in order moves the ack, and only by one
    const bool inOrder = isRel && msg_[1] == (uint8_t)(ackBefore_ + 1);
    const uint8_t moved = ackNow - ackBefore_;
    FUZZ_CHECK(moved <= inOrder);
    if (isRel) FUZZ_CHECK(executed_ <= moved);

    const uint8_t acked = stub_->link.peerAck() - peerAckBefore_;
    FUZZ_CHECK(acked <= 4);
    FUZZ_CHECK(acked == 0 || msg_[0] & 1);
    if (acked) acksSeen()++;
    for (int i = 1; i <= acked; i++) {
      FUZZ_CHECK(tries_[(uint8_t)(peerAckBefore_ + i)] > 0);
      tries_[(uint8_t)(peerAckBefore_ + i)] = 0;
    }
  }

  void sent(const Bytes& wire)
  {
    rtif::Assembler rx;
    const uint8_t* msg = nullptr;
    size_t len = 0;
    for (uint8_t b : wire) msg = rx.push(b, len);
    FUZZ_CHECK(msg);
    FUZZ_CHECK(msg[3] != rtif::MSG_HELLO || msg[1] == 0);
    if (msg[0] >> 6 != rtif::CH_REL) return;
    FUZZ_CHECK(stub_->link.up());
    FUZZ_CHECK(++tries_[msg[1]] <= 8);
    sentMs_[msg[1]] = now_;
  }

  void queue(uint8_t arg)
  {
    const Bytes data(1 + arg % 240, arg);
    const uint8_t result[] = {arg, rtif::STATUS_OK};
    if (arg & 0x10)
      stub_->link.reply(rtif::MSG_CMD_RESULT, result, sizeof(result));
    else if (arg & 0x20)
      stub_->link.send(rtif::MSG_PASSTHRU_DATA, data.data(), data.size());
    else if (ui_)
      stub_->link.send(rtif::MSG_OWNED_DUMP_REQ, nullptr, 0);
    else
      stub_->link.send(rtif::MSG_CMD_RESULT, result, sizeof(result));
    if (arg & 0x40)
      stub_->link.dropQueued([](const rtif::Msg& m) { return m.len % 2 == 0; });
  }

  void uiRequest(uint8_t arg)
  {
    const uint8_t reboot[] = {rtif::CMD_REBOOT, arg, rtif::REBOOT_NORMAL};
    switch (arg % 4) {
      case 0:
        ui_->request(rtif::MSG_OWNED_DUMP_REQ, nullptr, 0);
        break;
      case 1:
        ui_->request(rtif::MSG_CMD, reboot, sizeof(reboot));
        break;
      case 2:
        ui_->push(rtif::TARGET_MODEL, 1,
                  {buffer_.data(), (uint32_t)buffer_.size()});
        break;
      case 3:
        ui_->request(rtif::MSG_FW_BEGIN, Bytes(8, arg).data(), 8);
        break;
    }
  }

  // The boot ID of the same side in its next session
  static uint32_t nextSession(uint32_t bootId)
  {
    return (bootId & 0xFFFFFF00) | (uint8_t)(bootId + 1);
  }

  // A HELLO of the peer. arg % 4: 0 normal, 1 it has not seen us, 2 after a
  // restart, 3 after a reset. arg & 4: it names our next session.
  void hello(uint8_t arg)
  {
    rx(0);  // may complete a message, so it comes before the link is read
    readOwnBootId();
    if (arg % 4 == 2) peerBootId_ += 0x100;
    if (arg % 4 == 3) peerBootId_ = nextSession(peerBootId_);
    const uint32_t ownId = arg & 4 ? nextSession(ownBootId_) : ownBootId_;
    Bytes h = helloFrom(peerRole_, peerBootId_, arg % 4 == 1 ? 0 : ownId);
    h[1] = peerBuildId_;

    // Any other boot ID than the last one ends the session, and so does 0
    const bool ends =
        stub_->link.up() &&
        (arg % 4 == 1 || stub_->link.peer().bootId != peerBootId_);
    const uint32_t resets = stub_->link.counters().resets;
    rxMessage(Bytes{0, 0, 0xFF, rtif::MSG_HELLO} + h);
    FUZZ_CHECK(stub_->link.counters().resets == resets + ends);
  }
};
