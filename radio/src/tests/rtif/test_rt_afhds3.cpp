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

// An external AFHDS3 module. Its answers must not harm the RT, and long frames
// must fit into the buffers.

#include <numeric>

#include "rt_process.h"

namespace {

using Bytes = std::vector<uint8_t>;

constexpr uint8_t START = 0xC0, END = 0xC0, ESC = 0xDB;
constexpr uint8_t ESC_END = 0xDC, ESC_ESC = 0xDD;

enum { GET_DATA = 0x01, EXPECT_DATA = 0x02, RESPONSE_DATA = 0x10 };
enum {
  CMD_READY = 0x01,
  CMD_STATE = 0x02,
  CMD_MODE = 0x03,
  CMD_SET_CONFIG = 0x04,
  CMD_GET_CONFIG = 0x06,
  CMD_CHANNELS = 0x07,
  CMD_RECEIVER = 0x0C,
  CMD_RECEIVER_RESULT = 0x0D,
};
enum { STATE_CONNECTED = 0x04, STATE_STANDBY = 0x05 };
enum { MODE_STANDBY = 0x01 };
constexpr uint8_t RESULT_OK = 2;  // also: ready

constexpr int MODULE = 1;
constexpr int TYPE_AFHDS3 = 16;
constexpr int MODE_BIND = 5;  // of the RT

class Afhds3Module
{
 public:
  RtProcess& rt;
  Bytes config = Bytes(40);        // the answer to the request of the RT
  std::vector<Bytes> configs;      // all that the RT has sent
  int configRequests = 0;
  uint8_t channels = 0;  // number in the last frame with channels
  size_t longest = 0;    // bytes on the wire of the longest frame

  explicit Afhds3Module(RtProcess& process) : rt(process)
  {
    rt.calls.push_back({TestCall::MODULE_TYPE, MODULE, 0, TYPE_AFHDS3, {}});
    rt.afterStep = [this] {
      for (uint8_t byte : rt.moduleTx[MODULE]) receive(byte);
    };
  }

  void send(uint8_t command, const Bytes& data)
  {
    Bytes frame = {0x51, number_, RESPONSE_DATA, command};
    frame.insert(frame.end(), data.begin(), data.end());
    frame.push_back(~std::accumulate(frame.begin(), frame.end(), 0));
    Bytes& rx = rt.moduleRx[MODULE];
    rx.push_back(START);
    for (uint8_t byte : frame) {
      if (byte == END || byte == ESC) {
        rx.push_back(ESC);
        byte = byte == END ? ESC_END : ESC_ESC;
      }
      rx.push_back(byte);
    }
    rx.push_back(END);
  }

 private:
  Bytes frame_;
  size_t wire_ = 0;
  bool escaped_ = false;
  uint8_t number_ = 0;

  void receive(uint8_t byte)
  {
    wire_++;
    if (byte == START) {
      if (frame_.empty()) {
        wire_ = 1;
        return;
      }
      longest = std::max(longest, wire_);
      EXPECT_EQ((uint8_t)std::accumulate(frame_.begin(), frame_.end(), 0),
                0xFF);
      answer();
      frame_.clear();
    } else if (byte == ESC) {
      escaped_ = true;
    } else {
      if (escaped_) byte = byte == ESC_END ? END : ESC;
      escaped_ = false;
      frame_.push_back(byte);
    }
  }

  void answer()
  {
    ASSERT_GE(frame_.size(), 5u);
    number_ = frame_[1];
    const uint8_t type = frame_[2];
    const uint8_t command = frame_[3];
    const Bytes data(frame_.begin() + 4, frame_.end() - 1);
    if (command == CMD_CHANNELS && data.size() >= 2) channels = data[1];
    if (type != GET_DATA && type != EXPECT_DATA) return;
    switch (command) {
      case CMD_GET_CONFIG:
        configRequests++;
        send(command, config);
        break;
      case CMD_STATE:
        send(command, {STATE_CONNECTED});
        break;
      case CMD_MODE:
        send(command, {RESULT_OK});
        send(CMD_STATE,
             {(uint8_t)(data[0] == MODE_STANDBY ? STATE_STANDBY
                                                : STATE_CONNECTED)});
        break;
      case CMD_RECEIVER: {
        // the same command, OK, 14 bytes: its version
        Bytes result = {data[0], data[1], 0, 14};
        result.resize(4 + 14);
        send(command, {RESULT_OK});
        send(CMD_RECEIVER_RESULT, result);
        break;
      }
      case CMD_SET_CONFIG:
        configs.push_back(data);
        // fall through
      default:
        send(command, {RESULT_OK});
        break;
    }
  }
};

}  // namespace

TEST(RtAfhds3, ConfigWithAnUnknownPhyModeIsIgnored)
{
  RtProcess rt("basic");
  Afhds3Module module(rt);
  rt.set(FIELD_PHY_MODE, MODULE, 1);  // 10 channels
  module.config = Bytes{0, 1, 1, 1};
  module.config.resize(40);
  rt.run(1000);
  ASSERT_GT(module.configRequests, 0);
  ASSERT_EQ(module.channels, 10);
  const RtProcess::Images before = rt.readImages();

  // The driver asks again after a change of the state
  const int requests = module.configRequests;
  module.config = Bytes(40, 2);
  module.config[3] = 5;
  module.send(CMD_STATE, {STATE_STANDBY});
  rt.run(3000);
  EXPECT_GT(module.configRequests, requests);
  EXPECT_EQ(module.channels, 10);
  EXPECT_TRUE(rt.readImages() == before);

  // The highest known mode is taken over
  module.config[3] = 4;
  module.send(CMD_STATE, {STATE_STANDBY});
  rt.run(1000);
  EXPECT_EQ(module.channels, 12);
  EXPECT_FALSE(rt.readImages() == before);
}

TEST(RtAfhds3, BindFrameWithEscapedChannelsFits)
{
  RtProcess rt("basic");
  Afhds3Module module(rt);
  rt.set(FIELD_PHY_MODE, MODULE, 2);  // 18 channels, long configuration
  rt.set(FIELD_CHANNELS_COUNT, MODULE, 10);
  rt.set(FIELD_FAILSAFE_MODE, MODULE, 2);  // custom
  for (uint8_t ch = 0; ch < 18; ch++)
    rt.calls.push_back({TestCall::SET_FAILSAFE, ch, 0, -922, {}});  // 0xDBFC
  module.config = Bytes{1, 1, 1, 2};
  module.config.resize(116, 0xC0);
  rt.run(1000);
  // Without a UI the RT ends the bind at once
  for (int ms = 0; ms < 200 && module.configs.empty(); ms++) {
    rt.calls.push_back({TestCall::MODULE_MODE, MODULE, 0, MODE_BIND, {}});
    rt.step();
  }
  ASSERT_FALSE(module.configs.empty());
  EXPECT_EQ(module.configs[0].size(), 116u);
  EXPECT_GT(module.longest, 128u);
}

TEST(RtAfhds3, FrameWithoutAnEnd)
{
  RtProcess rt("basic");
  Afhds3Module module(rt);
  rt.run(1000);
  ASSERT_GT(module.configRequests, 0);
  for (int size : {126, 127, 128, 200}) {
    Bytes& rx = rt.moduleRx[MODULE];
    rx.assign(1, START);
    rx.insert(rx.end(), size, 1);
    rx.push_back(END);
    rt.run(100);
  }
  // It still understands the module
  const int requests = module.configRequests;
  module.send(CMD_STATE, {STATE_STANDBY});
  rt.run(1000);
  EXPECT_GT(module.configRequests, requests);
}
