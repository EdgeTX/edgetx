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

// The RT firmware connected to a UI stub of the same build

#include <vector>

#include "rt_process.h"

struct RtLink {
  // An accepted reliable message or a state message
  struct Received {
    uint32_t ms;
    rtif::RelEntry msg;
  };

  RtProcess rt;
  rtif::UiStub ui{rtif::Buffer{}};
  Linkem<rtif::UiStub, RtProcess> line{ui, rt};
  std::vector<Received> received;  // everything since the last clear()
  uint8_t token = 0;               // of the last command
  // The settings of the UI. Change them with set().
  RtProcess images;
  rtif::SyncAck ack = {};       // the answer to the last push
  std::vector<uint8_t> pushed;  // its image

  explicit RtLink(const char* image = nullptr,
                  const RtMemory* memory = nullptr, int cause = STEP_POWER_ON) :
      rt(image, RtProcess::RUN, memory, cause),
      images(image ? image : "basic", RtProcess::BUILD)
  {
    memcpy(ui.cfg.buildId, RTIF_BUILD_ID, sizeof(ui.cfg.buildId));
    ui.observerCtx = this;
    ui.onAccepted = [](void* ctx, const rtif::Msg& m) {
      RtLink& self = *(RtLink*)ctx;
      Received r = {self.line.now, {m.type, m.len, {}}};
      if (m.len) memcpy(r.msg.payload, m.p, m.len);
      self.received.push_back(r);
    };
    setBaudrate(921600);
  }

  void setBaudrate(uint32_t baud)
  {
    for (BytePipe& pipe : line.pipe) pipe.cfg.bytesPerMs = baud / 10000;
  }

  void connect(bool sameBuild = true)
  {
    line.runUntil(1000, [this] { return ui.link.up(); });
    ASSERT_TRUE(ui.link.up());
    ASSERT_EQ(ui.link.buildMatch(), sameBuild);
  }

  // Also waits until the RT treats the UI as connected
  void connectUi(bool sameBuild = true)
  {
    connect(sameBuild);
    line.runUntil(2000, [this] { return rt.out.uiLink != 0; });
    ASSERT_TRUE(rt.out.uiLink);
    received.clear();
  }

  // ---- Commands. The token of a command is set here.

  template <class T>
  uint8_t sendCmd(T cmd)
  {
    cmd.token = ++token;
    EXPECT_TRUE(ui.request(rtif::MSG_CMD, &cmd, sizeof(cmd)));
    return token;
  }

  // The status of the result, -1: none was received
  int result(uint8_t cmdToken) const
  {
    int status = -1;
    for (const Received& r : all(rtif::MSG_CMD_RESULT)) {
      const rtif::CmdResult c = as<rtif::CmdResult>(r);
      if (c.token != cmdToken) continue;
      EXPECT_EQ(status, -1) << "a second result";
      status = c.status;
    }
    return status;
  }

  // Sends a command and waits for its result
  template <class T>
  int command(T cmd)
  {
    const uint8_t cmdToken = sendCmd(cmd);
    line.runUntil(500, [&] { return result(cmdToken) >= 0; });
    return result(cmdToken);
  }

  int command(uint8_t cmdId, uint8_t arg)
  {
    return command(rtif::CmdOneArg{cmdId, 0, arg});
  }

  // The UI has done its checks. RF follows after the minimum time without
  // supply
  int startRf(uint32_t modelId = TEST_MODEL_ID, bool lua = false)
  {
    return command(rtif::CmdStartRf{rtif::CMD_START_RF, 0, modelId, lua});
  }

  // ---- Images

  void startPush(uint8_t target, uint32_t modelId = TEST_MODEL_ID)
  {
    const RtProcess::Images& i = images.readImages();
    pushed = target == rtif::TARGET_MODEL ? i.model : i.radio;
    EXPECT_TRUE(
        ui.push(target, modelId, {pushed.data(), (uint32_t)pushed.size()}));
  }

  // Sends an image of the UI and waits for the answer: SYNC_*, or -1
  int push(uint8_t target, uint32_t modelId = TEST_MODEL_ID)
  {
    const size_t before = all(rtif::MSG_SYNC_ACK).size();
    startPush(target, modelId);
    line.runUntil(2100, [&] { return !ui.waiting(); });
    return lastAck(before);
  }

  // The answer after so many others
  int lastAck(size_t before)
  {
    const std::vector<Received> acks = all(rtif::MSG_SYNC_ACK);
    if (acks.size() == before) return -1;
    EXPECT_EQ(acks.size(), before + 1);
    ack = as<rtif::SyncAck>(acks.back());
    return ack.result;
  }

  // Another model, then RF
  void selectModel(uint32_t modelId)
  {
    EXPECT_EQ(push(rtif::TARGET_MODEL, modelId), rtif::SYNC_OK);
    EXPECT_FALSE(rt.out.pulses);
    EXPECT_EQ(startRf(modelId), rtif::STATUS_OK);
    line.runUntil(300, [this] { return rt.out.pulses != 0; });
    EXPECT_TRUE(rt.out.pulses);
  }

  // The active images of the RT
  const RtProcess::Images& readImages()
  {
    rt.calls.push_back({TestCall::READ_IMAGES, 0, 0, 0, {}});
    line.run(2);
    return rt.images;
  }

  // The RT has the images of the UI
  void expectSameImages()
  {
    const RtProcess::Images& ofRt = readImages();
    const RtProcess::Images& ofUi = images.readImages();
    EXPECT_EQ(ofRt.radioCrc, ofUi.radioCrc);
    EXPECT_EQ(ofRt.modelCrc, ofUi.modelCrc);
  }

  // Settings of the RT that no message carries
  const TestData& read()
  {
    rt.calls.push_back({TestCall::READ, 0, 0, 0, {}});
    line.run(2);
    return rt.data;
  }

  std::vector<Received> all(uint8_t type) const
  {
    std::vector<Received> result;
    for (const Received& r : received)
      if (r.msg.type == type) result.push_back(r);
    return result;
  }

  // The last bytes of the type as a struct
  template <class T>
  static T as(const Received& r)
  {
    T value;
    EXPECT_GE(r.msg.len, sizeof(T));
    memcpy(&value, r.msg.payload, sizeof(T));
    return value;
  }
};
