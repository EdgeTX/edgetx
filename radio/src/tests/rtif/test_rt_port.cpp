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

// The passthrough port, the boot mode and the bridge of a module

#include "port_test.h"

using namespace rtif;

static Bytes pattern(size_t size)
{
  Bytes bytes(size);
  for (size_t i = 0; i < size; i++) bytes[i] = i * 7 + i / 256;
  return bytes;
}

// ---- Opening and data

TEST(RtPort, OpensAfterTheKeyPress)
{
  for (uint8_t port : {0, 1}) {
    PortTest l;
    ASSERT_GT(l.framesIn(port, 200), 20);
    const uint8_t token = l.request(OP_PASSTHROUGH, port);
    l.line.run(50);
    const auto events = l.all(MSG_EV_CONFIRM_REQ);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(RtLink::as<EvConfirmReq>(events[0]).op, OP_PASSTHROUGH);
    EXPECT_EQ(l.rt.out.patterns[10], 1);
    EXPECT_GT(l.framesIn(port, 200), 20);

    l.rt.in.keys = TEST_CONFIRM_KEYS;
    l.line.runUntil(1100, [&] { return !l.module(port).supply; });
    l.rt.in.keys = 0;
    EXPECT_EQ(l.module(port).baudrate, 0u);
    // The other module goes on
    EXPECT_TRUE(l.module(1 - port).supply);
    const int before = l.modules.channelFrames[1 - port];
    EXPECT_NEAR(
        l.line.runUntil(1000, [&] { return l.module(port).supply != 0; }),
        OPENING_MS, 10);
    EXPECT_EQ(l.result(token), -1);
    EXPECT_EQ(l.ui.state.rfActive, 0);
    EXPECT_EQ(l.module(port).baudrate, BAUD);
    EXPECT_FALSE(l.module(port).bootStrap);
    l.line.run(20);
    EXPECT_EQ(l.result(token), STATUS_OK);
    EXPECT_EQ(l.rt.out.patterns[10], 1);
    EXPECT_EQ(l.rt.out.patterns[16], 1);
    EXPECT_EQ(l.ui.state.rfActive, 0);

    EXPECT_EQ(l.framesIn(port, 4000), 0);
    EXPECT_EQ(l.rt.out.patterns[16], 3);
    EXPECT_NEAR(l.modules.channelFrames[1 - port] - before, 4520 / 4, 20);
    EXPECT_EQ(l.ui.state.rfActive, 0);
    EXPECT_TRUE(l.rt.out.pulses);

    l.close();
    l.line.runUntil(100, [&] { return !l.module(port).supply; });
    l.expectOneRestart(port);
    EXPECT_EQ(l.rt.out.patterns[16], 3);
  }
}

TEST(RtPort, DataInBothDirections)
{
  for (uint8_t port : {0, 1}) {
    PortTest l;
    l.open(OP_PASSTHROUGH, port);
    const Bytes sent = pattern(2000);
    for (size_t i = 0; i < sent.size(); i += 200) {
      l.write(Bytes(sent.begin() + i, sent.begin() + i + 200));
      l.line.run(25);
    }
    EXPECT_EQ(l.modules.other[port], sent);

    // Odd lengths. The module sends as fast as its UART can.
    const Bytes answer = pattern(5500);
    for (size_t i = 0; i < answer.size(); i += 11) {
      l.rt.moduleRx[port] = Bytes(&answer[i], &answer[i] + 11);
      l.line.step();
    }
    l.line.run(100);
    EXPECT_EQ(l.fromModule(), answer);
  }
}

// Closed directly after the last data
TEST(RtPort, NoByteIsLostAtTheLowestBaudRate)
{
  for (uint8_t port : {0, 1}) {
    PortTest l;
    l.open(OP_PASSTHROUGH, port, SLOW_BAUD);
    EXPECT_EQ(l.module(port).baudrate, SLOW_BAUD);
    const Bytes data = pattern(480);
    l.write(Bytes(data.begin(), data.begin() + 240));
    l.write(Bytes(data.begin() + 240, data.end()));
    l.close();
    // Dropped, not kept for later
    l.write({0xAA});
    const uint32_t ms =
        l.line.runUntil(2000, [&] { return !l.module(port).supply; });
    EXPECT_NEAR(ms, 480 * 10 * 1000 / SLOW_BAUD, 40);
    EXPECT_EQ(l.modules.other[port], data);
    l.expectOneRestart(port);
  }
}

// The end of the data at every moment of the period of housekeeping
TEST(RtPort, LastByteIsSentBeforeTheClose)
{
  for (size_t size = 20; size < 32; size++) {
    PortTest l;
    l.open(OP_PASSTHROUGH, 0, SLOW_BAUD);
    const Bytes data = pattern(size);
    l.write(data);
    l.close();
    l.line.runUntil(100, [&] { return !l.module(0).supply; });
    EXPECT_EQ(l.modules.other[0], data);
  }
}

TEST(RtPort, NewPortWhileTheLastOneCloses)
{
  PortTest l;
  l.open(OP_PASSTHROUGH, 0, SLOW_BAUD);
  l.write(pattern(240));
  l.close();
  l.line.run(20);
  const uint8_t token = l.request(OP_PASSTHROUGH, 1);
  l.line.run(50);
  EXPECT_TRUE(l.module(0).supply);
  EXPECT_EQ(l.result(token), -1);
  l.pressKeys();
  l.line.run(600);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(l.module(1).baudrate, BAUD);
}

// The module sends, but nothing of it arrives. Events still find room, and the
// next session gets nothing of the old one.
TEST(RtPort, UiDoesNotGetTheData)
{
  PortTest l;
  l.open(OP_PASSTHROUGH);
  const uint32_t dropped = l.rt.out.eventsDropped;
  l.line.lose = [](Direction dir, uint8_t type) {
    return dir == RT_TO_UI && type == MSG_PASSTHRU_DATA;
  };
  for (int ms = 0; ms < 200; ms++) {
    l.rt.moduleRx[0] = Bytes(11, 0x55);
    if (ms % 10 == 0)
      l.rt.calls.push_back({TestCall::AUDIO_EVENT, 41, 0, 1, {}});
    l.line.step();
  }
  EXPECT_EQ(l.rt.out.eventsDropped, dropped);
  EXPECT_TRUE(l.fromModule().empty());
  l.resetLink();
  l.line.run(20);
  l.line.lose = nullptr;
  l.line.run(500);
  ASSERT_TRUE(l.ui.link.up());
  EXPECT_TRUE(l.fromModule().empty());
}

// A third message waits, all other messages still arrive
TEST(RtPort, FullBuffer)
{
  PortTest l;
  l.open(OP_PASSTHROUGH, 0, SLOW_BAUD);
  const Bytes data = pattern(960);
  for (int i = 0; i < 4; i++)
    l.write(Bytes(data.begin() + i * 240, data.begin() + (i + 1) * 240));
  l.line.run(1500);
  EXPECT_EQ(l.modules.other[0], data);
  EXPECT_TRUE(l.ui.link.up());
}

TEST(RtPort, DataWithoutAPortIsDropped)
{
  PortTest l;
  l.write(pattern(240));
  l.close();
  EXPECT_EQ(l.command(CMD_DISCOVER_SENSORS, 1), STATUS_OK);
  l.open(OP_PASSTHROUGH);
  l.line.run(100);
  EXPECT_TRUE(l.modules.other[0].empty());
  l.rt.moduleRx[0] = {1, 2, 3};
  l.line.run(20);
  EXPECT_EQ(l.fromModule(), Bytes({1, 2, 3}));
  // Bytes that the UI did not get before the close do not come later
  l.close();
  l.line.run(500);
  l.received.clear();
  l.open(OP_PASSTHROUGH);
  EXPECT_TRUE(l.fromModule().empty());
}

// The module takes no more bytes, before or after the close
TEST(RtPort, StuckPortCloses)
{
  for (bool closing : {false, true}) {
    PortTest l;
    l.open(OP_PASSTHROUGH, 0, SLOW_BAUD);
    l.rt.calls.push_back({TestCall::STOP_UART, 0, 0, 0, {}});
    for (int i = 0; i < 3; i++) l.write(pattern(240));
    if (closing) l.close();
    EXPECT_NEAR(l.line.runUntil(1000, [&] { return !l.module(0).supply; }), 306,
                8);
    l.line.run(100);
    EXPECT_EQ(l.command(CMD_DISCOVER_SENSORS, 1), STATUS_OK);
    EXPECT_TRUE(l.ui.link.up());
    EXPECT_NE(l.module(0).baudrate, SLOW_BAUD);
  }
}

// ---- Boot mode and bridge

TEST(RtPort, BootMode)
{
  PortTest l;
  const uint8_t token = l.request(OP_MODULE_BOOT);
  l.line.run(50);
  EXPECT_EQ(l.rt.out.patterns[11], 1);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.runUntil(1100, [&] { return !l.module(0).supply; });
  l.rt.in.keys = 0;
  EXPECT_FALSE(l.module(0).bootStrap);
  EXPECT_NEAR(l.line.runUntil(1000, [&] { return l.module(0).supply != 0; }),
              OPENING_MS, 10);
  EXPECT_TRUE(l.module(0).bootStrap);
  l.line.run(50);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(l.rt.out.patterns[16], 1);
  EXPECT_EQ(l.ui.state.rfActive, 0);
  EXPECT_EQ(l.module(0).baudrate, 0u);
  EXPECT_EQ(l.framesIn(0, 1000), 0);
  EXPECT_EQ(l.command(CMD_MODULE_BOOT, 0), STATUS_OK);
  l.expectOneRestart(0);
}

TEST(RtPort, BridgeDoesNotTouchTheModule)
{
  PortTest l;
  const uint8_t token = l.request(OP_BRIDGE);
  l.pressKeys();
  l.line.run(20);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_TRUE(l.rt.out.bridge);
  EXPECT_EQ(l.rt.out.patterns[11], 1);
  EXPECT_EQ(l.rt.out.patterns[16], 1);
  EXPECT_GT(l.framesIn(0, 500), 100);
  EXPECT_EQ(l.ui.state.rfActive, 1);
  EXPECT_EQ(l.command(CMD_BRIDGE, 0), STATUS_OK);
  EXPECT_FALSE(l.rt.out.bridge);
  EXPECT_TRUE(l.module(0).supply);
  EXPECT_GT(l.framesIn(0, 500), 100);
}

// The two combinations that flash a module: each needs the keys twice, and
// both end together
TEST(RtPort, BootModeWithPortOrBridge)
{
  for (uint8_t second : {OP_PASSTHROUGH, OP_BRIDGE}) {
    for (bool endBoot : {false, true}) {
      PortTest l;
      l.open(OP_MODULE_BOOT);
      l.open(second);
      l.line.run(20);
      EXPECT_TRUE(l.module(0).supply);
      EXPECT_TRUE(l.module(0).bootStrap);
      EXPECT_EQ(l.rt.out.bridge, second == OP_BRIDGE);
      for (int s = 0; !endBoot && s < 70; s++) {
        l.line.run(1000);
        if (second == OP_BRIDGE)
          l.rt.calls.push_back({TestCall::BRIDGE_BYTES, 0, 0, 1, {}});
        else
          l.write({(uint8_t)s});
      }
      EXPECT_TRUE(l.module(0).supply);
      EXPECT_TRUE(l.module(0).bootStrap);
      if (endBoot)
        EXPECT_EQ(l.command(CMD_MODULE_BOOT, 0), STATUS_OK);
      else if (second == OP_BRIDGE)
        EXPECT_EQ(l.command(CMD_BRIDGE, 0), STATUS_OK);
      else
        l.close();
      l.line.runUntil(100, [&] { return !l.module(0).supply; });
      EXPECT_FALSE(l.rt.out.bridge);
      EXPECT_EQ(l.module(0).baudrate, 0u);
      l.expectOneRestart(0);
    }
  }
}

// The strap stays on while the port opens
TEST(RtPort, StrapWhileThePortOpens)
{
  for (bool cancel : {false, true}) {
    PortTest l;
    l.open(OP_MODULE_BOOT);
    const uint8_t token = l.request(OP_PASSTHROUGH);
    l.pressKeys();
    for (int ms = 0; ms < 400; ms++) {
      l.line.step();
      ASSERT_FALSE(l.module(0).supply);
      ASSERT_TRUE(l.module(0).bootStrap);
    }
    if (!cancel) {
      l.line.run(200);
      EXPECT_EQ(l.result(token), STATUS_OK);
      EXPECT_TRUE(l.module(0).bootStrap);
      continue;
    }
    EXPECT_EQ(l.command(Cmd{CMD_CONFIRM_CANCEL, 0}), STATUS_OK);
    l.expectOneRestart(0);
    EXPECT_EQ(l.result(token), STATUS_CANCELLED);
  }
}

// ---- Everything that ends them

enum End {
  CANCEL,
  UI_LOSS,
  LINK_RESET,
  BOOT_OFF,
  CLOSE,
  RESTART,
  SET_MODE,
  IDLE,
};

static void end(PortTest& l, End cause, uint8_t port)
{
  switch (cause) {
    case CANCEL:
      l.sendCmd(Cmd{CMD_CONFIRM_CANCEL, 0});
      break;
    case UI_LOSS:
      l.ui.loopRuns = false;
      break;
    case LINK_RESET:
      l.resetLink();
      break;
    case BOOT_OFF:
      l.sendCmd(CmdOneArg{CMD_MODULE_BOOT, 0, 0});
      break;
    case CLOSE:
      l.close();
      break;
    case RESTART:
      l.sendCmd(CmdOneArg{CMD_RESTART_MODULE, 0, port});
      break;
    case SET_MODE:
      l.sendCmd(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, port, 0});
      break;
    case IDLE:
      break;
  }
}

TEST(RtPort, EndsWhileOpening)
{
  for (uint8_t op : {OP_PASSTHROUGH, OP_MODULE_BOOT}) {
    for (End cause :
         {CANCEL, UI_LOSS, LINK_RESET, BOOT_OFF, RESTART, SET_MODE}) {
      if (op == OP_PASSTHROUGH && cause == BOOT_OFF) continue;
      SCOPED_TRACE((int)op * 100 + cause);
      PortTest l;
      if (cause == UI_LOSS) l.ui.loopRuns = false;
      const uint8_t token = l.request(op);
      if (cause == UI_LOSS) {
        // The UI is lost 5 s after its loop has stopped
        l.line.run(3700);
      }
      l.pressKeys();
      l.line.run(20);
      ASSERT_FALSE(l.module(0).supply);
      l.received.clear();
      end(l, cause, 0);
      // Without the end it would open after 500 ms, so the first supply is
      // that of the restart
      l.line.runUntil(480, [&] { return l.module(0).baudrate != 0; });
      EXPECT_TRUE(l.module(0).supply);
      EXPECT_FALSE(l.module(0).bootStrap);
      EXPECT_NE(l.module(0).baudrate, BAUD);
      l.line.run(1000);
      EXPECT_GT(l.framesIn(0, 500), 50);
      EXPECT_EQ(l.result(token), cause == LINK_RESET ? -1 : STATUS_CANCELLED);
      EXPECT_EQ(l.all(MSG_EV_CONFIRM_DONE).size(), cause != LINK_RESET);
      EXPECT_EQ(l.rt.out.patterns[16], 0);
    }
  }
}

// The close message belongs to an open port only
TEST(RtPort, CloseDoesNotEndTheOpening)
{
  PortTest l;
  const uint8_t token = l.request(OP_PASSTHROUGH);
  l.pressKeys();
  l.line.run(20);
  l.close();
  l.line.run(600);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(l.module(0).baudrate, BAUD);
}

TEST(RtPort, EndsWhenOpen)
{
  for (uint8_t op : {OP_PASSTHROUGH, OP_MODULE_BOOT}) {
    for (End cause :
         {UI_LOSS, LINK_RESET, BOOT_OFF, CLOSE, RESTART, SET_MODE, IDLE}) {
      if (cause == (op == OP_PASSTHROUGH ? BOOT_OFF : CLOSE)) continue;
      if (cause == IDLE && op == OP_PASSTHROUGH) continue;  // next test
      SCOPED_TRACE((int)op * 100 + cause);
      PortTest l;
      l.open(op);
      // Not a second result
      l.received.clear();
      end(l, cause, 0);
      uint32_t ms = 0;
      while (l.module(0).supply && ms < IDLE_MS + 100) {
        // The module sends all the time
        if (cause == LINK_RESET && op == OP_PASSTHROUGH)
          l.rt.moduleRx[0] = {0x55};
        l.line.step();
        ms++;
      }
      if (cause == IDLE)
        EXPECT_NEAR(ms, IDLE_MS, 40);
      else if (cause == UI_LOSS)
        EXPECT_NEAR(ms, 5000, 100);
      else
        EXPECT_LE(ms, 40u);
      l.expectOneRestart(0);
      EXPECT_TRUE(l.all(MSG_EV_CONFIRM_DONE).empty());
    }
  }
}

TEST(RtPort, EndOfTheBridge)
{
  for (End cause : {UI_LOSS, LINK_RESET, IDLE}) {
    PortTest l;
    l.open(OP_BRIDGE);
    end(l, cause, 0);
    const uint32_t ms =
        l.line.runUntil(IDLE_MS + 100, [&] { return !l.rt.out.bridge; });
    EXPECT_NEAR(ms, cause == IDLE ? IDLE_MS : cause == UI_LOSS ? 5000 : 0, 100);
    EXPECT_TRUE(l.module(0).supply);
    EXPECT_GT(l.framesIn(0, 500), 50);
  }
}

// Any byte restarts the minute
TEST(RtPort, BytesKeepItOpen)
{
  PortTest l;
  l.open(OP_PASSTHROUGH);
  l.line.run(40000);
  l.rt.moduleRx[0] = {1};
  l.line.run(40000);
  l.write({1});
  EXPECT_NEAR(
      l.line.runUntil(IDLE_MS + 100, [&] { return !l.module(0).supply; }),
      IDLE_MS, 40);
}

// Of the other module: nothing ends
TEST(RtPort, RestartOfTheOtherModule)
{
  PortTest l;
  l.open(OP_PASSTHROUGH, 0);
  EXPECT_EQ(l.command(CMD_RESTART_MODULE, 1), STATUS_OK);
  EXPECT_EQ(l.command(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, 1, 0}),
            STATUS_OK);
  l.line.run(500);
  EXPECT_TRUE(l.module(0).supply);
  EXPECT_EQ(l.module(0).baudrate, BAUD);
  EXPECT_EQ(l.framesIn(0, 500), 0);
  EXPECT_GT(l.framesIn(1, 500), 50);
}

TEST(RtPort, SwitchOffWhatIsNotOpen)
{
  for (uint8_t op : {OP_PASSTHROUGH, OP_MODULE_BOOT}) {
    PortTest l;
    EXPECT_EQ(l.command(CMD_BRIDGE, 0), STATUS_OK);
    EXPECT_EQ(l.command(CMD_MODULE_BOOT, 0), STATUS_OK);
    EXPECT_GT(l.framesIn(0, 100), 20);
    l.open(op);
    EXPECT_EQ(l.command(CMD_BRIDGE, 0), STATUS_OK);
    if (op != OP_MODULE_BOOT) {
      EXPECT_EQ(l.command(CMD_MODULE_BOOT, 0), STATUS_OK);
    }
    l.line.run(50);
    EXPECT_TRUE(l.module(0).supply);
    EXPECT_EQ(l.framesIn(0, 100), 0);
  }
}

// ---- Refused requests

TEST(RtPort, WrongPortOrBaudRate)
{
  PortTest l;
  EXPECT_EQ(l.refused(OP_PASSTHROUGH, 2), STATUS_EINVAL);
  EXPECT_EQ(l.refused(OP_PASSTHROUGH, 0, 57600), STATUS_EINVAL);
  EXPECT_EQ(l.refused(OP_PASSTHROUGH, 0, 0), STATUS_EINVAL);
  EXPECT_TRUE(l.all(MSG_EV_CONFIRM_REQ).empty());
  // It does not cancel a request
  const uint8_t token = l.request(OP_PASSTHROUGH);
  l.line.run(50);
  EXPECT_EQ(l.refused(OP_PASSTHROUGH, 2), STATUS_EINVAL);
  EXPECT_EQ(l.result(token), -1);
}

TEST(RtPort, OneAtATime)
{
  struct Request {
    uint8_t op;
    uint8_t port;
  };
  constexpr Request PORT0 = {OP_PASSTHROUGH, 0}, PORT1 = {OP_PASSTHROUGH, 1},
                    BOOT = {OP_MODULE_BOOT, 0}, BRIDGE = {OP_BRIDGE, 0};
  const struct {
    std::vector<Request> open;
    std::vector<Request> refused;
  } CASES[] = {
      {{PORT0}, {PORT0, PORT1, BOOT, BRIDGE}},
      {{PORT1}, {PORT0, PORT1, BOOT, BRIDGE}},
      {{BRIDGE}, {PORT0, PORT1, BOOT, BRIDGE}},
      {{BOOT}, {PORT1, BOOT}},
      {{BOOT, PORT0}, {PORT0, PORT1, BOOT, BRIDGE}},
      {{BOOT, BRIDGE}, {PORT0, PORT1, BOOT, BRIDGE}},
  };
  for (const auto& c : CASES) {
    PortTest l;
    for (const Request& r : c.open) l.open(r.op, r.port);
    // A pending request stays
    l.received.clear();
    const uint8_t pending = l.request(OP_REBOOT);
    l.line.run(50);
    for (const Request& r : c.refused)
      EXPECT_EQ(l.refused(r.op, r.port), STATUS_EBUSY) << (int)r.op;
    EXPECT_EQ(l.result(pending), -1);
    EXPECT_EQ(l.all(MSG_EV_CONFIRM_REQ).size(), 1u);
  }
}

// It goes on, and the refused one does not cancel it
TEST(RtPort, NothingElseWhileOpening)
{
  for (uint8_t op : {OP_PASSTHROUGH, OP_MODULE_BOOT}) {
    PortTest l;
    const uint8_t token = l.request(op);
    l.pressKeys();
    for (uint8_t other : {OP_PASSTHROUGH, OP_BRIDGE, OP_MODULE_BOOT, OP_REBOOT})
      EXPECT_EQ(l.refused(other), STATUS_EBUSY) << (int)other;
    l.line.run(200);
    EXPECT_EQ(l.result(token), STATUS_OK);
    EXPECT_TRUE(l.module(0).supply);
  }
}

TEST(RtPort, TrainerInTheModuleBay)
{
  constexpr int SBUS = 3, CPPM = 4;  // TRAINER_MODE_MASTER_*_EXTERNAL_MODULE
  for (int mode : {SBUS, CPPM}) {
    for (bool later : {false, true}) {
      PortTest l;
      uint8_t token = 0;
      if (later) token = l.request(OP_PASSTHROUGH, 1);
      l.line.run(20);
      l.rt.calls.push_back({TestCall::MODULE_TYPE, 1, 0, 0, {}});
      l.line.run(50);  // the mixer switches the supply off
      l.rt.calls.push_back({TestCall::TRAINER_MODE, 0, 0, mode, {}});
      l.line.run(100);
      const uint8_t supply = l.module(1).supply;
      const uint32_t baudrate = l.module(1).baudrate;
      EXPECT_EQ(supply, mode == SBUS);
      bool changed = false;
      const auto afterStep = l.rt.afterStep;
      l.rt.afterStep = [&] {
        afterStep();
        changed |=
            l.module(1).supply != supply || l.module(1).baudrate != baudrate;
      };
      if (!later) {
        EXPECT_EQ(l.refused(OP_PASSTHROUGH, 1), STATUS_EBUSY);
        EXPECT_TRUE(l.all(MSG_EV_CONFIRM_REQ).empty());
        l.open(OP_PASSTHROUGH, 0);  // the other port is free
      } else {
        l.pressKeys();
        l.line.run(50);
        EXPECT_EQ(l.result(token), STATUS_EBUSY);
      }
      l.line.run(600);
      EXPECT_FALSE(changed);
    }
  }
}

// ---- With pulses off, and at the reboot

// The supply stays off after the end
TEST(RtPort, UiLossWithRfOff)
{
  PortTest l("basic", false);
  l.open(OP_MODULE_BOOT);
  l.ui.loopRuns = false;
  l.line.runUntil(6000, [&] { return !l.module(0).supply; });
  ASSERT_FALSE(l.rt.out.uiLink);
  EXPECT_FALSE(l.module(0).bootStrap);
  for (int ms = 0; ms < 2000; ms++) {
    l.line.step();
    ASSERT_FALSE(l.module(0).supply);
  }
  EXPECT_FALSE(l.rt.out.pulses);
}

// RF starts while the port is opening or open: without this module
TEST(RtPort, RfStartsBeforeTheEndOfThePort)
{
  for (bool opening : {false, true}) {
    PortTest l("basic", false);
    if (opening) {
      l.request(OP_PASSTHROUGH);
      l.pressKeys();
    } else {
      l.open(OP_PASSTHROUGH);
    }
    EXPECT_EQ(l.startRf(), STATUS_OK);
    l.line.run(20);
    EXPECT_TRUE(l.rt.out.pulses);
    EXPECT_EQ(l.module(0).supply, !opening);
    l.line.run(600);
    EXPECT_EQ(l.module(0).baudrate, BAUD);
    EXPECT_EQ(l.framesIn(0, 500), 0);
    EXPECT_GT(l.framesIn(1, 500), 100);
    l.write({0x33});
    l.line.run(10);
    EXPECT_EQ(l.modules.other[0], Bytes({0x33}));
    l.close();
    l.line.runUntil(100, [&] { return !l.module(0).supply; });
    l.expectOneRestart(0);
  }
}

// A restart that waits since the first port must not hit the second one
TEST(RtPort, SecondPortBeforeTheStart)
{
  PortTest l("basic", false);
  l.open(OP_PASSTHROUGH);
  l.close();
  l.line.run(100);
  EXPECT_FALSE(l.module(0).supply);
  l.open(OP_PASSTHROUGH);
  EXPECT_EQ(l.startRf(), STATUS_OK);
  l.line.run(500);
  ASSERT_TRUE(l.rt.out.pulses);
  int gap = 0;
  for (int ms = 0; ms < 2000; ms += 10) {
    const int frames = l.framesIn(1, 10);
    gap = std::max(gap, frames ? 0 : gap + 10);
    ASSERT_TRUE(l.module(0).supply);
    ASSERT_EQ(l.module(0).baudrate, BAUD);
  }
  EXPECT_EQ(gap, 0);
}

// The time without supply counts from the end of the port
TEST(RtPort, RfStartsAtTheEndOfThePort)
{
  PortTest l("basic", false);
  l.open(OP_MODULE_BOOT);
  l.sendCmd(CmdOneArg{CMD_MODULE_BOOT, 0, 0});
  l.line.runUntil(100, [&] { return !l.module(0).supply; });
  const uint32_t from = l.line.now;
  EXPECT_EQ(l.startRf(), STATUS_OK);
  l.line.runUntil(1000, [&] { return l.module(0).supply != 0; });
  const uint32_t ms = l.line.now - from;
  EXPECT_GE(ms, 200u);
  EXPECT_LE(ms, 240u);
}

TEST(RtPort, RebootWithAnOpenPort)
{
  PortTest l;
  l.open(OP_PASSTHROUGH);
  const uint8_t token = l.request(OP_REBOOT);
  l.line.run(50);
  EXPECT_EQ(l.rt.out.patterns[9], 1);
  const int before = l.rt.out.patterns[16];
  l.line.run(4000);  // the pattern of the request has priority
  EXPECT_EQ(l.rt.out.patterns[16], before);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.runUntil(2000, [&] { return l.rt.out.resetRequested != 0; });
  EXPECT_TRUE(l.rt.out.resetRequested);
  EXPECT_EQ(l.result(token), STATUS_OK);
}

// Housekeeping ends it alone
TEST(RtPort, BlockedLinkTask)
{
  PortTest l;
  l.open(OP_PASSTHROUGH, 0, SLOW_BAUD);
  l.write(pattern(240));
  l.line.run(60);
  l.rt.calls.push_back(
      {TestCall::BLOCK_TASK, TestCall::TASK_LINK, 0, 2000, {}});
  EXPECT_LE(l.line.runUntil(2000, [&] { return !l.module(0).supply; }), 360u);
  l.line.run(500);
  EXPECT_TRUE(l.module(0).supply);
  EXPECT_NE(l.module(0).baudrate, SLOW_BAUD);
}
