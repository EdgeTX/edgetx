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

// A Multi module at a port of the RT: it reports its status and its protocols

#include <stddef.h>
#include <stdint.h>

#include <vector>

constexpr int TYPE_MULTI = 6;  // MODULE_TYPE_MULTIMODULE

// MULTI_PROTOCOLS
constexpr int MULTI_FRSKYX = 14;
constexpr int MULTI_HOTT = 56;
constexpr int MULTI_CONFIG = 85;

enum MultiPacket : uint8_t {
  PACKET_STATUS = 1,
  PACKET_SPORT = 2,
  PACKET_SPEKTRUM = 4,
  PACKET_PROTOCOL = 17,
};

class MultiModule
{
 public:
  using Bytes = std::vector<uint8_t>;
  enum { FRAME = 27, SCAN_INDEX = 3 };  // bytes of a frame with channels

  // With channels, and those of the scan that have additional bytes
  std::vector<Bytes> frames;
  std::vector<uint8_t> asked;  // number of each protocol that the RT asked for
  // Answers of the scan without type and length: the number of protocols, then
  // each protocol
  std::vector<Bytes> list = {{3},
                             {1, 'A', 0, 0x01, 2, 1, 'x', 'y'},
                             {2, 'B', 'B', 0, 0x02, 0},
                             {4, 'C', 0, 0x10, 1, 2, 'z', 'z'}};
  bool answersScan = true;
  int statusFlags = 0x07;  // -1: no status. 0x80: the buffer is full

  // The bytes from the RT in the last step, and those for the next one
  MultiModule(const Bytes& tx, Bytes& rx) : tx_(tx), rx_(rx) {}
  MultiModule(const MultiModule&) = delete;

  // After each step of the RT. The end of a frame is the pause after it.
  void step()
  {
    frame_.insert(frame_.end(), tx_.begin(), tx_.end());
    if (tx_.empty() && frame_.size() > SCAN_INDEX) receive();
    if (tx_.empty()) frame_.clear();
    if (statusFlags >= 0 && ++statusMs_ >= 300) {
      statusMs_ = 0;
      send(PACKET_STATUS, {(uint8_t)statusFlags, 1, 3, 4, 0, 0xE4});
    }
  }

  void send(uint8_t type, const Bytes& data)
  {
    rx_.insert(rx_.end(), {'M', 'P', type, (uint8_t)data.size()});
    rx_.insert(rx_.end(), data.begin(), data.end());
  }

  // The bytes behind the channels, of each frame that has some
  std::vector<Bytes> additional() const
  {
    std::vector<Bytes> result;
    for (const Bytes& f : frames)
      if (f.size() > FRAME) result.emplace_back(f.begin() + FRAME, f.end());
    return result;
  }

 private:
  const Bytes& tx_;
  Bytes& rx_;
  Bytes frame_;
  int statusMs_ = 0;

  void receive()
  {
    const bool scan = frame_[0] == 0x55 && !frame_[1] && !frame_[2];
    if (!scan || frame_.size() > FRAME) frames.push_back(frame_);
    if (!scan) return;
    const uint8_t index = frame_[SCAN_INDEX];
    if (!asked.empty() && asked.back() == index) return;
    asked.push_back(index);
    if (!answersScan) return;
    const size_t answer = (uint8_t)(index + 1);
    send(PACKET_PROTOCOL, answer < list.size() ? list[answer] : Bytes{0xFF});
  }
};
