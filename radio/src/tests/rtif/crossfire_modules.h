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

// Two Crossfire modules at the ports of the RT

#include <algorithm>
#include <vector>

#include "crc.h"
#include "rt_process.h"
#include "tests/rt_host/test_images.h"

constexpr uint8_t CRSF_CHANNELS = 0x16;
constexpr uint8_t CRSF_PING = 0x28;
constexpr uint8_t CRSF_DEVICE_INFO = 0x29;

// address, length, type, data, CRC
inline std::vector<uint8_t> crossfireFrame(uint8_t address, uint8_t type,
                                           const std::vector<uint8_t>& data)
{
  std::vector<uint8_t> frame = {address, (uint8_t)(data.size() + 2), type};
  frame.insert(frame.end(), data.begin(), data.end());
  frame.push_back(crc8(&frame[2], frame.size() - 2));
  return frame;
}

class CrossfireModules
{
 public:
  int channelFrames[STEP_MODULES] = {};  // received so far
  std::vector<uint8_t> channelFrame[STEP_MODULES];  // the last one
  // Everything else that arrived, except the ping of the RT at the start
  std::vector<uint8_t> other[STEP_MODULES];

  explicit CrossfireModules(RtProcess& rt) : rt_(rt)
  {
    for (uint8_t i = 0; i < STEP_MODULES; i++)
      rt.calls.push_back({TestCall::MODULE_TYPE, i, 0, TEST_CROSSFIRE, {}});
    rt.afterStep = [this] {
      for (int i = 0; i < STEP_MODULES; i++) receive(i);
    };
  }
  CrossfireModules(const CrossfireModules&) = delete;

  // As in the last frame: 11 bits, the centre is 992
  int channel(int module, int number) const
  {
    int value = 0;
    for (int i = 0; i < 11; i++) {
      const int bit = 11 * number + i;
      value |= (channelFrame[module].at(3 + bit / 8) >> bit % 8 & 1) << i;
    }
    return value;
  }

 private:
  RtProcess& rt_;

  void receive(int module)
  {
    const std::vector<uint8_t>& frame = rt_.moduleTx[module];
    if (frame.empty()) return;
    const uint8_t type = frame.size() > 2 ? frame[2] : 0;
    if (type == CRSF_CHANNELS && frame.size() == 27) {
      channelFrames[module]++;
      channelFrame[module] = frame;
    } else if (type == CRSF_PING && frame.size() == 6) {
      // To the radio, from the module, a name, serial number, hardware and
      // software version, two more bytes. Without it no channels are sent
      rt_.moduleRx[module] = crossfireFrame(
          0xEA, CRSF_DEVICE_INFO,
          {0xEA, 0xEE, 'T', 'X', 0, 'E', 'L', 'R', 'S', 0, 0, 0, 0, 0, 4, 0, 1,
           0, 0});
    } else {
      other[module].insert(other[module].end(), frame.begin(), frame.end());
    }
  }
};
