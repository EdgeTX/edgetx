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

// ST_TELEM: the telemetry items of the RT. A unary + copies a packed field.

#include <algorithm>

#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

static void setValue(RtLink& l, uint8_t sensor, int32_t value,
                     uint8_t part = TestCall::WHOLE)
{
  l.rt.calls.push_back({TestCall::TELEM_VALUE, sensor, part, value, {}});
}

static void setText(RtLink& l, uint8_t sensor, const char* text)
{
  TestCall call = {TestCall::TELEM_TEXT, sensor, 0, 0, {}};
  strncpy(call.text, text, sizeof(call.text) - 1);
  l.rt.calls.push_back(call);
}

// The times at which an item of the sensor arrived
static std::vector<uint32_t> arrivals(const RtLink& l, uint8_t sensor)
{
  std::vector<uint32_t> result;
  for (const RtLink::Received& r : l.all(MSG_ST_TELEM)) {
    for (size_t pos = 0; pos < r.msg.len;) {
      TelemItem item;
      memcpy(&item, r.msg.payload + pos, sizeof(item));
      pos += sizeof(item);
      if (item.idx == sensor) result.push_back(r.ms);
      if (item.kind == TELEM_CELLS) pos += 1 + 2 * r.msg.payload[pos];
      if (item.kind == TELEM_GPS) pos += TELEM_GPS_SIZE;
      if (item.kind == TELEM_DATETIME) pos += TELEM_DATETIME_SIZE;
      if (item.kind == TELEM_TEXT) pos += 1 + r.msg.payload[pos];
    }
  }
  return result;
}

TEST(RtTelem, ChangeArrivesSoon)
{
  RtLink l("basic");
  l.connectUi();
  l.line.run(2000);
  for (int i = 0; i < 10; i++) {
    const uint8_t sensor = i * 9 + 1;
    setValue(l, sensor, 1000 + i);
    const uint32_t ms = l.line.runUntil(
        1000, [&] { return l.ui.telem[sensor].item.value == 1000 + i; });
    EXPECT_LE(ms, 200u) << (int)sensor;
    l.line.run(37);
  }
}

TEST(RtTelem, AtMostTenPerSecond)
{
  RtLink l("basic");
  l.connectUi();
  for (int ms = 0; ms < 5000; ms++) {
    setValue(l, 7, ms);
    l.line.step();
  }
  const size_t n = arrivals(l, 7).size();
  EXPECT_LE(n, 51u);
  EXPECT_GE(n, 45u);
}

TEST(RtTelem, EveryUsedSlotIsRepeated)
{
  RtLink l("basic");
  l.connectUi();
  l.line.run(2500);  // also the old items
  l.received.clear();
  l.line.run(8000);
  for (int sensor = 0; sensor < PROTO_SENSORS; sensor++) {
    const auto times = arrivals(l, sensor);
    ASSERT_GE(times.size(), 4u) << sensor;
    EXPECT_LE(times.size(), 5u) << sensor;  // only its turns
    for (size_t i = 1; i < times.size(); i++)
      EXPECT_LE(times[i] - times[i - 1], 2000u) << sensor;
  }
}

TEST(RtTelem, LostMessageIsCorrected)
{
  RtLink l("basic");
  l.connectUi();
  l.line.run(2000);
  setValue(l, 50, 4711);
  l.line.lose = [](Direction, uint8_t type) { return type == MSG_ST_TELEM; };
  l.line.run(110);
  l.line.lose = nullptr;
  EXPECT_NE(+l.ui.telem[50].item.value, 4711);
  const uint32_t ms = l.line.runUntil(
      5000, [&] { return l.ui.telem[50].item.value == 4711; });
  EXPECT_LE(ms, 2000u);
}

TEST(RtTelem, UnusedSlotsAreNotSent)
{
  RtLink l("few-sensors");
  l.connectUi();
  l.line.run(3000);
  for (int sensor = 0; sensor < PROTO_SENSORS; sensor++)
    EXPECT_EQ(arrivals(l, sensor).empty(), sensor % TEST_SENSOR_STEP != 0)
        << sensor;
}

TEST(RtTelem, AllSensorsWithEveryKind)
{
  RtLink l("basic");
  l.connectUi();
  for (int i = 0; i < PROTO_SENSORS; i++) {
    switch (i) {
      case TEST_CELLS_SENSOR:
        // number of cells, index, value
        for (int cell = 0; cell < 3; cell++)
          setValue(l, i, 3 << 24 | cell << 16 | (400 + cell), TestCall::CELL);
        break;
      case TEST_GPS_SENSOR:
        setValue(l, i, 52000001, TestCall::LATITUDE);
        setValue(l, i, 9000002, TestCall::LONGITUDE);
        break;
      case TEST_DATETIME_SENSOR:
        setValue(l, i, 2026, TestCall::YEAR);
        break;
      case TEST_TEXT_SENSOR:
        setText(l, i, "Angle mode");
        break;
      default:
        setValue(l, i, -5 * i);
    }
  }
  l.line.run(2000);

  for (int i = 0; i < PROTO_SENSORS; i++) {
    const TelemItem& item = l.ui.telem[i].item;
    const uint8_t* tail = l.ui.telem[i].tail;
    EXPECT_EQ(item.idx, i);
    switch (i) {
      case TEST_CELLS_SENSOR:
        EXPECT_EQ(item.kind, TELEM_CELLS);
        ASSERT_EQ(l.ui.telem[i].n, 3);
        for (int cell = 0; cell < 3; cell++) {
          uint16_t value;
          memcpy(&value, tail + 2 * cell, sizeof(value));
          EXPECT_EQ(value, 0x8000 | (400 + cell));
        }
        break;
      case TEST_GPS_SENSOR: {
        int32_t position[2];
        memcpy(position, tail, sizeof(position));
        EXPECT_EQ(item.kind, TELEM_GPS);
        EXPECT_EQ(position[0], 52000001);
        EXPECT_EQ(position[1], 9000002);
        break;
      }
      case TEST_DATETIME_SENSOR: {
        uint16_t year;
        memcpy(&year, tail, sizeof(year));
        EXPECT_EQ(item.kind, TELEM_DATETIME);
        EXPECT_EQ(year, 2026);
        break;
      }
      case TEST_TEXT_SENSOR:
        EXPECT_EQ(item.kind, TELEM_TEXT);
        EXPECT_EQ(std::string((const char*)tail, l.ui.telem[i].n),
                  "Angle mode");
        break;
      default:
        EXPECT_EQ(item.kind, TELEM_NONE);
        EXPECT_EQ(+item.value, -5 * i);
        EXPECT_EQ(+item.min, -5 * i);
        EXPECT_EQ(+item.max, -5 * i);
    }
  }
}

TEST(RtTelem, StreamingAndRssi)
{
  RtLink l("basic");
  l.connectUi();
  l.line.run(3000);
  EXPECT_FALSE(l.ui.fast.flags & FAST_TELEM_STREAMING);
  EXPECT_TRUE(l.ui.state.telemQuiet);

  l.rt.calls.push_back({TestCall::TELEM_RSSI, 0, 0, 77, {}});
  l.line.run(600);
  EXPECT_TRUE(l.ui.fast.flags & FAST_TELEM_STREAMING);
  EXPECT_EQ(l.ui.fast.rssi, 77);
  EXPECT_FALSE(l.ui.state.telemQuiet);

  // These do not make it quiet
  EXPECT_EQ(l.command(Cmd{CMD_FLIGHT_RESET, 0}), STATUS_OK);
  EXPECT_EQ(l.command(CmdTelem{CMD_TELEM, 0, TELEM_OP_RESET_ALL, 0}),
            STATUS_OK);
  l.line.run(600);
  EXPECT_FALSE(l.ui.state.telemQuiet);

  l.line.run(2500);
  EXPECT_FALSE(l.ui.fast.flags & FAST_TELEM_STREAMING);
  EXPECT_TRUE(l.ui.state.telemQuiet);
}
