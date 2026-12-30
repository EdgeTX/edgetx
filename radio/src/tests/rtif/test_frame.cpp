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

#include <gtest/gtest.h>

#include <random>

#include "crc.h"
#include "messages.h"

using namespace rtif;

static Bytes encode(const Bytes& msg)
{
  uint8_t wire[MAX_WIRE];
  const size_t n = encodeFrame(msg.data(), msg.size(), wire);
  return Bytes(wire, wire + n);
}

// COBS and CRC for any length, also those that encodeFrame() refuses
static Bytes rawFrame(Bytes data, bool withCrc = true)
{
  if (withCrc) {
    const uint16_t crc = crc16(CRC_1021, data.data(), data.size(), 0xFFFF);
    data.push_back(crc & 0xFF);
    data.push_back(crc >> 8);
  }
  Bytes wire = {0};
  Bytes group;
  for (uint8_t b : data) {
    if (b) {
      group.push_back(b);
      continue;
    }
    wire.push_back(group.size() + 1);
    wire.insert(wire.end(), group.begin(), group.end());
    group.clear();
  }
  wire.push_back(group.size() + 1);
  wire.insert(wire.end(), group.begin(), group.end());
  wire.push_back(0);
  return wire;
}

static std::vector<Bytes> feed(Assembler& rx, const Bytes& wire)
{
  std::vector<Bytes> result;
  for (uint8_t b : wire) {
    size_t len = 0;
    const uint8_t* msg = rx.push(b, len);
    if (msg) result.push_back(Bytes(msg, msg + len));
  }
  return result;
}

static const Bytes GOOD = {0x80, 1, 2, 3, 0, 5, 0, 0, 8};

// The wire bytes are dropped and counted once, and the next frame arrives
static void expectError(const Bytes& wire)
{
  Assembler rx;
  EXPECT_TRUE(feed(rx, wire).empty());
  EXPECT_EQ(rx.errors(), 1u);
  EXPECT_EQ(feed(rx, encode(GOOD)), std::vector<Bytes>{GOOD});
  EXPECT_EQ(rx.errors(), 1u);
}

TEST(RtifFrame, crcCheckValue)
{
  EXPECT_EQ(crc16(CRC_1021, (const uint8_t*)"123456789", 9, 0xFFFF), 0x29B1);
}

TEST(RtifFrame, wireBytes)
{
  // CRC of the four zero bytes is 0x84C0
  EXPECT_EQ(encode({0, 0, 0, 0}), Bytes({0, 1, 1, 1, 1, 3, 0xC0, 0x84, 0}));
}

TEST(RtifFrame, roundTripEveryLength)
{
  std::mt19937 rng(1);
  Assembler rx;
  for (size_t payload = 0; payload <= MAX_PAYLOAD; payload++) {
    Bytes zero(HEADER_LEN + payload, 0);
    Bytes noZero(HEADER_LEN + payload);
    Bytes random(HEADER_LEN + payload);
    for (auto& b : noZero) b = 1 + rng() % 255;
    for (auto& b : random) b = rng();
    for (const Bytes& msg : {zero, noZero, random}) {
      const Bytes wire = encode(msg);
      ASSERT_EQ(wire.size(), msg.size() + 5);
      ASSERT_LE(wire.size(), MAX_WIRE);
      ASSERT_EQ(wire, rawFrame(msg));
      for (size_t i = 1; i + 1 < wire.size(); i++) ASSERT_NE(wire[i], 0);
      ASSERT_EQ(feed(rx, wire), std::vector<Bytes>{msg});
    }
  }
  EXPECT_EQ(rx.errors(), 0u);
}

TEST(RtifFrame, encodeRefusesBadLength)
{
  const Bytes msg(MAX_MSG + 1, 1);
  uint8_t wire[MAX_WIRE];
  EXPECT_EQ(encodeFrame(msg.data(), HEADER_LEN - 1, wire), 0u);
  EXPECT_EQ(encodeFrame(msg.data(), HEADER_LEN, wire), HEADER_LEN + 5);
  EXPECT_EQ(encodeFrame(msg.data(), MAX_MSG, wire), MAX_WIRE);
  EXPECT_EQ(encodeFrame(msg.data(), MAX_MSG + 1, wire), 0u);
}

TEST(RtifFrame, backToBackFrames)
{
  Assembler rx;
  Bytes wire = encode(GOOD);
  const Bytes second = encode(GOOD);
  wire.insert(wire.end(), second.begin(), second.end());
  EXPECT_EQ(feed(rx, wire), (std::vector<Bytes>{GOOD, GOOD}));
  EXPECT_EQ(feed(rx, Bytes(10, 0)).size(), 0u);
  EXPECT_EQ(rx.errors(), 0u);
}

TEST(RtifFrame, shortFrames)
{
  // Decoded lengths 0 to 5, counted with the CRC
  expectError({0, 1, 0});
  for (size_t len = 1; len <= 5; len++)
    expectError(rawFrame(Bytes(len, 7), false));
  for (size_t len = 0; len <= 3; len++) expectError(rawFrame(Bytes(len, 7)));
}

TEST(RtifFrame, tooLongFrame)
{
  expectError(rawFrame(Bytes(MAX_MSG + 1, 0)));
  expectError(rawFrame(Bytes(MAX_MSG + 1, 7)));
}

TEST(RtifFrame, codePastFrameEnd)
{
  Bytes wire = encode(GOOD);
  size_t last = 1;
  while (last + wire[last] < wire.size() - 1) last += wire[last];
  wire[last]++;
  expectError(wire);
  wire[last] = 0xFF;
  expectError(wire);
  expectError({0, 0xFF, 1, 2, 3, 4, 5, 6, 7, 0});
}

TEST(RtifFrame, longRunWithoutDelimiter)
{
  for (int value : {1, 2, 0x55, 0xFF}) {
    Bytes wire(4096, value);
    wire.push_back(0);
    expectError(wire);
  }
}

TEST(RtifFrame, singleBitErrors)
{
  const Bytes wire = encode(GOOD);
  for (size_t bit = 0; bit < wire.size() * 8; bit++) {
    Assembler rx;
    Bytes bad = wire;
    bad[bit / 8] ^= 1 << (bit % 8);
    EXPECT_TRUE(feed(rx, bad).empty()) << "bit " << bit;
    EXPECT_EQ(feed(rx, encode(GOOD)), std::vector<Bytes>{GOOD});
    EXPECT_GE(rx.errors(), 1u) << "bit " << bit;
  }
}

TEST(RtifFrame, joinInsideAFrame)
{
  const Bytes wire = encode(GOOD);
  for (size_t start = 1; start < wire.size(); start++) {
    Assembler rx;
    feed(rx, Bytes(wire.begin() + start, wire.end()));
    EXPECT_EQ(feed(rx, encode(GOOD)), std::vector<Bytes>{GOOD});
  }
}
