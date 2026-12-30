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

#include "telemetry/multi.h"

#include "gtest/gtest.h"
#include "gtests.h"
#include "telemetry/telemetry.h"

#if defined(MULTIMODULE) && defined(LUA)

// The data for the configuration script goes into its buffer. The queue is for
// crossfireTelemetryPop() and sportTelemetryPop().
TEST(Multi, ConfigPacketIsNotForTheTelemetryQueue)
{
  MODEL_RESET();
  if (!luaInputTelemetryFifo) luaInputTelemetryFifo = new TelemetryQueue();
  luaInputTelemetryFifo->clear();
  std::vector<uint8_t> packet = {'M', 'P', 16, 21, 0};
  packet.resize(4 + 21, 'a');
  std::vector<uint8_t> buffer(MULTI_BUFFER_SIZE);
  memcpy(buffer.data(), "Conf", 4);
  uint8_t* const before = Multi_Buffer;
  Multi_Buffer = buffer.data();
  for (uint8_t byte : packet) processMultiTelemetryData(byte, EXTERNAL_MODULE);
  Multi_Buffer = before;
  EXPECT_EQ(buffer[13], 'a');
  EXPECT_EQ(buffer[13 + 19], 'a');
  EXPECT_TRUE(luaInputTelemetryFifo->isEmpty());
}

#endif
