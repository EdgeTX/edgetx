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

// An RT whose messages the test chooses, in place of the RT program. It has to
// exist before UiProgram::start().

#include <algorithm>
#include <deque>
#include <optional>
#include <set>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "rtif/rtif_owned.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif_build_id.h"
#include "targets/simu/rt_host_port.h"
#include "tests/rtif/link_pair.h"
#include "tests/rtif_ui/ui_program.h"

// The payload of an ST_INPUTS
struct Inputs {
  std::vector<rtif::InputValue> values;
  rtif::StInputsTail tail = {};

  Inputs() : values(adcGetMaxCalibratedInputs(), {2048, 0}) {}
  // For the startup checks. The warning of the models is for each switch that
  // is not up.
  Inputs(bool throttleUp, bool switchDown) : Inputs()
  {
    values[2].calibrated = throttleUp ? 0 : -RESX;
    tail.switches = switchDown ? 2 : 0;
  }
  Bytes payload() const
  {
    Bytes result = {(uint8_t)values.size()};
    for (auto& value : values) result = result + bytesOf(value);
    return result + bytesOf(tail);
  }
};

class FakeRt
{
 public:
  End end{rtif::RT, RT_ID};
  // Sent every 20 ms as long as alive is set
  rtif::StFast fast = {};
  bool alive = true;
  bool sendsFast = true;
  std::optional<Inputs> inputs;  // sent as often, if it has a value
  // The Status for a command, -1: no answer
  std::function<int(const Bytes& cmd)> result = [](const Bytes&) {
    return rtif::STATUS_OK;
  };

  // Its model as STATE_SUMMARY tells it at the start of a session. At first it
  // is one that the UI does not have, so the UI sends its images.
  rtif::StateSummary summary = {1, 0, 0, 0, 0};
  // The images that the UI has sent, and the SyncResult for the next one, -1:
  // no answer
  struct Push {
    rtif::SyncBegin begin;
    Bytes image;
  };
  std::vector<Push> pushes;
  std::function<int(const Push& push)> pushResult = [](const Push&) {
    return rtif::SYNC_OK;
  };

  FakeRt()
  {
    end.accept = [this](const rtif::Msg& m) {
      receiveImage(m);
      receiveOwned(m);
      return true;
    };
    memcpy(end.cfg.buildId, RTIF_BUILD_ID, sizeof(end.cfg.buildId));
    end.init(0);
    fast.flags = rtif::FAST_PULSES;
    rtHostStep = [this](const Bytes& rx, Bytes& tx) { step(rx, tx); };
  }
  ~FakeRt() { rtHostStep = rtHostProcessStep; }

  // A new RT without a memory of the link
  void restart()
  {
    end.cfg.bootId += RESTART;
    end.init(ms_);
    messages_.clear();
  }

  // The checks are due, then a new session. RF was off before it.
  void restartWithoutRf(UiProgram& ui, bool throttleUp, bool switchDown)
  {
    fast.flags = 0;
    inputs = Inputs(throttleUp, switchDown);
    ui.run(60);
    restart();
    end.msgs.clear();
  }

  // As if its supply were off: the link ends at once, not only the state
  void stop(UiProgram& ui)
  {
    using rtif::uiLink;
    restart();
    ASSERT_TRUE(ui.runUntil(
        1000, [] { return uiLink.peer() == rtif::UiLink::PEER_NONE; }));
    alive = false;
    ui.run(400);
  }

  // Unreliable or reliable, as the type demands
  void send(uint8_t type, const Bytes& payload)
  {
    if (type >= rtif::MSG_EV_AUDIO) {
      ASSERT_TRUE(end.send(type, payload));
      return;
    }
    messages_.push_back(end.unreliable(type, payload));
    ASSERT_FALSE(messages_.back().empty()) << "type " << (int)type;
  }

  template <class T>
  void send(uint8_t type, const T& payload)
  {
    send(type, bytesOf(payload));
  }

  // The owned values of its model. It reports what it takes over from the UI,
  // and all of them when the UI asks.
  uint16_t owned[rtif::OWNED_COUNT] = {};
  std::set<int> newer;  // as it marks them in a dump
  typedef std::vector<rtif::OwnedValue> Values;
  std::vector<Values> writes;
  bool reportsWrites = true;
  int dumps = 0;      // requests
  int dumpParts = 8;  // that it sends, 0: no answer

  void report(uint32_t modelId, const Values& values)
  {
    Bytes payload = bytesOf(rtif::OwnedList{modelId, (uint8_t)values.size()});
    for (auto& v : values) payload = payload + bytesOf(v);
    send(rtif::MSG_EV_OWNED, payload);
  }

  void sendDumpPart(uint32_t modelId, uint8_t part)
  {
    constexpr int PART = 38;
    const int first = part * PART;
    const int n = std::min(rtif::OWNED_COUNT - first, PART);
    Bytes payload = bytesOf(rtif::OwnedDump{
        modelId, part, first + n == rtif::OWNED_COUNT, (uint8_t)n});
    for (int i = first; i < first + n; i++) {
      rtif::OwnedValue v = rtif::toOwnedValue(i, owned[i]);
      if (newer.count(i)) v.field |= rtif::OWNED_RT_NEWER;
      payload = payload + bytesOf(v);
    }
    ASSERT_TRUE(end.reply(rtif::MSG_OWNED_DUMP, payload));
  }

  // Part of an image as the RT has it
  template <class T>
  void patch(uint8_t target, uint32_t modelId, uint16_t offset, const T& data)
  {
    const rtif::EvConfigPatch head = {target, modelId, ++summary.patchSeq,
                                      offset, sizeof(data)};
    send(rtif::MSG_EV_CONFIG_PATCH, bytesOf(head) + bytesOf(data));
  }

  // The last command with this ID, empty: none
  Bytes command(uint8_t cmdId) const
  {
    for (auto it = end.msgs.rbegin(); it != end.msgs.rend(); ++it)
      if (it->first == rtif::MSG_CMD && it->second[0] == cmdId)
        return it->second;
    return {};
  }

  void acknowledge(const Push& push, uint8_t syncResult, uint16_t badOffset = 0)
  {
    const rtif::SyncAck ack = {push.begin.txn, syncResult, 0, badOffset};
    ASSERT_TRUE(end.reply(rtif::MSG_SYNC_ACK, bytesOf(ack)));
  }

 private:
  Push push_;
  size_t sessions_ = 0;
  rtif::Assembler assembler_;
  std::deque<Bytes> messages_;
  uint32_t ms_ = 0;
  uint8_t lastToken_ = 0;

  // The tokens count up, so a test may remove messages
  void answer()
  {
    for (auto& msg : end.msgs) {
      if (msg.first != rtif::MSG_CMD) continue;
      const uint8_t token = msg.second[1];
      if ((int8_t)(token - lastToken_) <= 0) continue;
      lastToken_ = token;
      const int status = result(msg.second);
      if (status < 0) continue;
      const rtif::CmdResult reply = {token, (uint8_t)status};
      ASSERT_TRUE(end.reply(rtif::MSG_CMD_RESULT, bytesOf(reply)));
    }
  }

  void receiveImage(const rtif::Msg& m)
  {
    switch (m.type) {
      case rtif::MSG_SYNC_BEGIN:
        memcpy(&push_.begin, m.p, sizeof(push_.begin));
        push_.image.clear();
        break;
      case rtif::MSG_SYNC_DATA:
        push_.image.insert(push_.image.end(), m.p + sizeof(rtif::SyncData),
                           m.p + m.len);
        break;
      case rtif::MSG_SYNC_COMMIT: {
        ASSERT_EQ(push_.image.size(), +push_.begin.len);
        pushes.push_back(push_);
        const int syncResult = pushResult(push_);
        if (syncResult == rtif::SYNC_OK) takeImage();
        if (syncResult >= 0) acknowledge(push_, syncResult);
        break;
      }
    }
  }

  void receiveOwned(const rtif::Msg& m)
  {
    if (m.type == rtif::MSG_OWNED_DUMP_REQ) {
      dumps++;
      for (int i = 0; i < dumpParts; i++) sendDumpPart(summary.modelId, i);
    }
    if (m.type != rtif::MSG_OWNED_WRITE) return;
    rtif::OwnedList list;
    memcpy(&list, m.p, sizeof(list));
    Values values(list.n);
    memcpy(values.data(), m.p + sizeof(list), list.n * sizeof(values[0]));
    writes.push_back(values);
    if (list.modelId != summary.modelId || !reportsWrites) return;
    for (auto& v : values) owned[rtif::ownedIndex(v)] = v.value;
    report(list.modelId, values);
  }

  void takeImage()
  {
    if (push_.begin.target == rtif::TARGET_RADIO) {
      RadioCoreData radio;
      memcpy(&radio, push_.image.data(), sizeof(radio));
      summary.radioCrc = rtif::rtImageCrc(radio);
    } else {
      ModelCoreData model;
      memcpy(&model, push_.image.data(), sizeof(model));
      summary.imageCrc = rtif::rtImageCrc(model);
      if (summary.modelId == push_.begin.modelId) return;
      summary.modelId = push_.begin.modelId;
      for (int i = 0; i < rtif::OWNED_COUNT; i++)
        owned[i] = rtif::readOwned(model, i);
      newer.clear();
    }
  }

  // At the start of each session
  void sendSummary()
  {
    const size_t sessions =
        std::count(end.events.begin(), end.events.end(), rtif::LINK_UP);
    if (sessions == sessions_ || !end.link.buildMatch()) return;
    sessions_ = sessions;
    ASSERT_TRUE(end.send(rtif::MSG_STATE_SUMMARY, bytesOf(summary)));
  }

  void step(const Bytes& rx, Bytes& tx)
  {
    ms_++;
    size_t len;
    for (uint8_t byte : rx)
      if (const uint8_t* msg = assembler_.push(byte, len))
        end.link.rx(msg, len, ms_);
    sendSummary();
    answer();
    if (alive && ms_ % 20 == 0 && end.link.up() && end.link.buildMatch()) {
      if (sendsFast)
        messages_.push_back(end.unreliable(rtif::MSG_ST_FAST, bytesOf(fast)));
      if (inputs) send(rtif::MSG_ST_INPUTS, inputs->payload());
    }
    if (!alive) return;
    Bytes msg = end.tx(ms_);
    if (msg.empty() && !messages_.empty()) {
      msg = messages_.front();
      messages_.pop_front();
    }
    if (msg.empty()) return;
    tx.resize(rtif::MAX_WIRE);
    tx.resize(rtif::encodeFrame(msg.data(), msg.size(), tx.data()));
  }
};
