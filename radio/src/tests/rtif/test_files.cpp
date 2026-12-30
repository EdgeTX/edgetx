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

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include "fuzz_link.h"
#include "link_pair.h"

using namespace rtif;

static Bytes readFile(const std::filesystem::path& path)
{
  std::ifstream file(path, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(file), {});
}

static void runSeeds(const char* dir, int (*target)(const uint8_t*, size_t),
                     size_t expected)
{
  size_t count = 0;
  for (const auto& entry : std::filesystem::directory_iterator(
           std::filesystem::path(RTIF_TESTS_DIR) / "seeds" / dir)) {
    SCOPED_TRACE(entry.path());
    const Bytes data = readFile(entry.path());
    EXPECT_FALSE(data.empty());
    // For each role, down and up, with the same and with another build
    for (uint8_t setup = 0; setup < 32; setup++) {
      Bytes input = data;
      input[0] = setup;
      target(input.data(), input.size());
    }
    count++;
  }
  EXPECT_EQ(count, expected);
}

TEST(RtifSeeds, stream)
{
  const uint32_t changesBefore = FuzzEnd::sessionChangesSeen();
  runSeeds("stream", fuzzStream, 6);
  EXPECT_GT(FuzzEnd::sessionChangesSeen(), changesBefore);
}

// All messages except HELLO, ACK and PING, which the Link handles, and all
// commands as 0x100 + cmdId. A new message needs a seed and a number here.
static const std::set<int> TYPES = {
    0x04,  0x05,  0x06,  0x10,  0x11,  0x12,  0x13,  0x14,  0x15,  0x16,
    0x30,  0x31,  0x32,  0x40,  0x41,  0x42,  0x43,  0x44,  0x45,  0x46,
    0x47,  0x48,  0x49,  0x4A,  0x4B,  0x61,  0x62,  0x63,  0x64,  0x90,
    0x91,  0x92,  0x93,  0xB0,  0xB1,  0xB2,  0xB3,  0xC0,  0xC1,  0xC2,
    0xC3,  0x101, 0x102, 0x110, 0x111, 0x112, 0x113, 0x114, 0x115, 0x116,
    0x117, 0x118, 0x119, 0x11A, 0x11B, 0x11C, 0x11D, 0x11E, 0x11F, 0x120};

TEST(RtifSeeds, frames)
{
  const uint32_t acksBefore = FuzzEnd::acksSeen();
  const uint32_t changesBefore = FuzzEnd::sessionChangesSeen();
  runSeeds("frames", fuzzFrames, 12);
  EXPECT_EQ(FuzzEnd::typesSeen(), TYPES);
  EXPECT_GT(FuzzEnd::acksSeen(), acksBefore);
  EXPECT_GT(FuzzEnd::sessionChangesSeen(), changesBefore);
}

// ---- Golden file ----

struct GoldenFrame {
  const char* name;
  Role to;
  Bytes msg;
};

static const std::vector<GoldenFrame>& goldenFrames()
{
  const auto msg = [](uint8_t ch, uint8_t type, const Bytes& payload) {
    const uint8_t seq = ch == CH_REL ? 0x21 : 0;
    return Bytes{(uint8_t)(ch << 6 | 1), seq, 0x43, type} + payload;
  };
  const auto hello = [](Role role, uint8_t entry) {
    const Hello h = {
        role, {1, 2, 3, 4, 5, 6, 7, 8}, 1, 0x11223344, 0x55667788, 0x99AA, 3, 1,
        entry};
    Bytes p = bytesOf(h);
    if (role == UI) p.resize(HELLO_UI_LEN);
    // Not up yet, so without a valid ack
    return Bytes{CH_LINK << 6, 0, 0xFF, MSG_HELLO} + p;
  };
  const StateMin state = {1, 0, 1, 0, 1};
  const UiHeartbeat beat = {UI_RUNNING, 3, 0x12345678};
  const EvConfirmReq req = {OP_UPDATE, 10};
  const EvConfirmDone done = {OP_MODULE_BOOT, STATUS_CANCELLED};
  const CmdReboot reboot = {CMD_REBOOT, 0x5A, REBOOT_LOADER};
  const Cmd cancel = {CMD_CONFIRM_CANCEL, 0x5B};
  const CmdResult result = {0x5A, STATUS_UNSUPPORTED};
  const OwnedDump emptyDump = {0x01020304, 0, 1, 0};
  const OwnedDump dump = {0x01020304, 1, 0, 2};
  const OwnedValue values[] = {{OWNED_TRIM, 0x25, 0x079C},
                               {OWNED_GVAR | OWNED_RT_NEWER, 0x81, -100}};
  const FwBegin fwBegin = {0x00020000, 0xDEADBEEF};
  const FwData fwData = {0x00010203};
  const FwStatus fwStatus = {FW_USE_LOADER};

  static const std::vector<GoldenFrame> frames = {
      {"HELLO_UI", RT, hello(UI, 0)},
      {"HELLO_RT", UI, hello(RT, ENTRY_APP)},
      {"HELLO_RT_BOOT", UI, hello(RT_BOOT, ENTRY_COMBO)},
      {"ACK", RT, msg(CH_LINK, MSG_ACK, {})},
      {"STATE_MIN", UI, msg(CH_LINK, MSG_STATE_MIN, bytesOf(state))},
      {"UI_HEARTBEAT", RT, msg(CH_STATE, MSG_UI_HEARTBEAT, bytesOf(beat))},
      {"EV_CONFIRM_REQ", UI, msg(CH_REL, MSG_EV_CONFIRM_REQ, bytesOf(req))},
      {"EV_CONFIRM_DONE", UI, msg(CH_REL, MSG_EV_CONFIRM_DONE, bytesOf(done))},
      {"CMD_REBOOT", RT, msg(CH_REL, MSG_CMD, bytesOf(reboot))},
      {"CMD_CONFIRM_CANCEL", RT, msg(CH_REL, MSG_CMD, bytesOf(cancel))},
      {"CMD_RESULT", UI, msg(CH_REL, MSG_CMD_RESULT, bytesOf(result))},
      {"OWNED_DUMP_REQ", RT, msg(CH_REL, MSG_OWNED_DUMP_REQ, {})},
      {"OWNED_DUMP_EMPTY", UI, msg(CH_REL, MSG_OWNED_DUMP, bytesOf(emptyDump))},
      {"OWNED_DUMP", UI,
       msg(CH_REL, MSG_OWNED_DUMP,
           bytesOf(dump) + bytesOf(values[0]) + bytesOf(values[1]))},
      {"FW_BEGIN", RT_BOOT, msg(CH_REL, MSG_FW_BEGIN, bytesOf(fwBegin))},
      {"FW_DATA", RT_BOOT,
       msg(CH_REL, MSG_FW_DATA, bytesOf(fwData) + Bytes{0, 1, 0, 0xFF})},
      {"FW_END", RT_BOOT, msg(CH_REL, MSG_FW_END, {})},
      {"FW_STATUS", UI, msg(CH_REL, MSG_FW_STATUS, bytesOf(fwStatus))},
      {"HELLO_RT_BOOT_UPDATE_CMD", UI, hello(RT_BOOT, ENTRY_UPDATE_CMD)},
      {"HELLO_RT_BOOT_IMAGE_BAD", UI, hello(RT_BOOT, ENTRY_IMAGE_BAD)},
      {"HELLO_RT_BOOT_GUARD", UI, hello(RT_BOOT, ENTRY_GUARD)},
      {"EV_CONFIRM_REQ_REBOOT", UI,
       msg(CH_REL, MSG_EV_CONFIRM_REQ, {OP_REBOOT, 10})},
      {"EV_CONFIRM_REQ_PASSTHROUGH", UI,
       msg(CH_REL, MSG_EV_CONFIRM_REQ, {OP_PASSTHROUGH, 10})},
      {"EV_CONFIRM_REQ_BRIDGE", UI,
       msg(CH_REL, MSG_EV_CONFIRM_REQ, {OP_BRIDGE, 10})},
      {"CMD_RESULT_OK", UI, msg(CH_REL, MSG_CMD_RESULT, {0x5A, STATUS_OK})},
      {"CMD_RESULT_EINVAL", UI,
       msg(CH_REL, MSG_CMD_RESULT, {0x5A, STATUS_EINVAL})},
      {"CMD_RESULT_EBUSY", UI,
       msg(CH_REL, MSG_CMD_RESULT, {0x5A, STATUS_EBUSY})},
      {"CMD_RESULT_PRECONDITION", UI,
       msg(CH_REL, MSG_CMD_RESULT, {0x5A, STATUS_PRECONDITION})},
      {"FW_STATUS_OK", UI, msg(CH_REL, MSG_FW_STATUS, {FW_OK})},
      {"FW_STATUS_BUSY", UI, msg(CH_REL, MSG_FW_STATUS, {FW_BUSY})},
      {"FW_STATUS_BOUNDS", UI, msg(CH_REL, MSG_FW_STATUS, {FW_BOUNDS})},
      {"FW_STATUS_CRC", UI, msg(CH_REL, MSG_FW_STATUS, {FW_CRC})},
      {"FW_STATUS_VERIFY", UI, msg(CH_REL, MSG_FW_STATUS, {FW_VERIFY})},
      {"FW_STATUS_BOARD", UI, msg(CH_REL, MSG_FW_STATUS, {FW_BOARD})},
      {"FW_STATUS_NEED_PRESS", UI, msg(CH_REL, MSG_FW_STATUS, {FW_NEED_PRESS})},
  };
  return frames;
}

// Lines of the file: a name and the bytes of the frame in hex
static std::map<std::string, Bytes> readGolden()
{
  std::map<std::string, Bytes> result;
  std::ifstream file(std::filesystem::path(RTIF_TESTS_DIR) / "golden.txt");
  std::string line;
  while (std::getline(file, line)) {
    if (line.empty() || line[0] == '#') continue;
    const size_t space = line.find(' ');
    Bytes frame;
    for (size_t i = space + 1; i + 1 < line.size(); i += 2)
      frame.push_back(std::stoi(line.substr(i, 2), nullptr, 16));
    EXPECT_TRUE(result.insert({line.substr(0, space), frame}).second) << line;
  }
  return result;
}

TEST(RtifGolden, frames)
{
  const auto golden = readGolden();
  EXPECT_EQ(golden.size(), goldenFrames().size());
  for (const GoldenFrame& f : goldenFrames()) {
    SCOPED_TRACE(f.name);
    ASSERT_EQ(golden.count(f.name), 1u);
    const Bytes& expected = golden.at(f.name);

    uint8_t wire[MAX_WIRE];
    const size_t len = encodeFrame(f.msg.data(), f.msg.size(), wire);
    EXPECT_EQ(Bytes(wire, wire + len), expected);

    Assembler rx;
    const uint8_t* msg = nullptr;
    size_t msgLen = 0;
    for (uint8_t b : expected) msg = rx.push(b, msgLen);
    ASSERT_NE(msg, nullptr);
    EXPECT_EQ(Bytes(msg, msg + msgLen), f.msg);
    EXPECT_TRUE(
        checkMsg(f.to, true, msg[0] >> 6,
                 {msg[3], msg + HEADER_LEN, (uint8_t)(msgLen - HEADER_LEN)}));
  }
}

// The same frames from a Link, so that the header of the file is the real one
TEST(RtifGolden, framesOfALink)
{
  const auto golden = readGolden();
  const auto wireOf = [](const Bytes& msg) {
    uint8_t wire[MAX_WIRE];
    return Bytes(wire, wire + encodeFrame(msg.data(), msg.size(), wire));
  };
  End ui(UI, 0x11223344);
  for (uint8_t i = 0; i < 8; i++) ui.cfg.buildId[i] = 1 + i;
  ui.cfg.debugBuild = 1;
  ui.init(0);
  ui.rx(helloMsg(RT, 0x55667788, 0, ui.cfg.buildId), 0);
  EXPECT_EQ(wireOf(ui.tx(0)), golden.at("HELLO_UI"));

  ui.rx(helloMsg(RT, 0x55667788, 0x11223344, ui.cfg.buildId), 0);
  ASSERT_TRUE(ui.link.up());
  for (int seq = 0; seq <= 0x43; seq++)
    ui.rx(message(CH_REL, seq, 0xFF, MSG_EV_CONFIRM_REQ, {OP_UPDATE, 10}), 0);
  const UiHeartbeat beat = {UI_RUNNING, 3, 0x12345678};
  EXPECT_EQ(wireOf(ui.unreliable(MSG_UI_HEARTBEAT, bytesOf(beat))),
            golden.at("UI_HEARTBEAT"));
}
