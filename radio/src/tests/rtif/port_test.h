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

// The UI with an open port, boot mode or bridge of a module

#include "crossfire_modules.h"
#include "messages.h"
#include "rt_link.h"

using namespace rtif;

constexpr uint32_t OPENING_MS = 500;
constexpr uint32_t IDLE_MS = 60000;
constexpr uint32_t BAUD = 115200;
constexpr uint32_t SLOW_BAUD = 9600;

// The UI, two Crossfire modules and their ports. Housekeeping takes up to 10 ms
// for each step.
struct PortTest : RtLink {
  CrossfireModules modules{rt};

  explicit PortTest(const char* image = "basic", bool rfOn = true) :
      RtLink(image)
  {
    images.calls = rt.calls;  // the types of the modules
    rt.in.analogs[TEST_CHECKED_POT] = 2 * testCalib(TEST_CHECKED_POT).mid;
    connectUi();
    line.run(300);
    EXPECT_EQ(rt.out.pulses, rfOn);
    for (Bytes& bytes : modules.other) bytes.clear();
  }

  uint8_t request(uint8_t op, uint8_t port = 0, uint32_t baud = BAUD)
  {
    if (op == OP_BRIDGE) return sendCmd(CmdOneArg{CMD_BRIDGE, 0, 1});
    if (op == OP_MODULE_BOOT) return sendCmd(CmdOneArg{CMD_MODULE_BOOT, 0, 1});
    if (op == OP_REBOOT) return sendCmd(CmdReboot{CMD_REBOOT, 0, 0});
    const PassthruOpen o = {++token, port, baud};
    EXPECT_TRUE(ui.request(MSG_PASSTHRU_OPEN, &o, sizeof(o)));
    return token;
  }

  // The status without a key press, -1: it waits for the keys
  int refused(uint8_t op, uint8_t port = 0, uint32_t baud = BAUD)
  {
    const uint8_t t = request(op, port, baud);
    line.run(100);
    return result(t);
  }

  void pressKeys()
  {
    line.run(50);
    rt.in.keys = TEST_CONFIRM_KEYS;
    line.run(1025);
    rt.in.keys = 0;
  }

  // Opens it completely
  void open(uint8_t op, uint8_t port = 0, uint32_t baud = BAUD)
  {
    const uint8_t t = request(op, port, baud);
    pressKeys();
    line.runUntil(OPENING_MS + 100, [&] { return result(t) >= 0; });
    ASSERT_EQ(result(t), STATUS_OK);
    line.run(20);  // the event
    for (Bytes& bytes : modules.other) bytes.clear();
  }

  void write(const Bytes& data)
  {
    ASSERT_TRUE(ui.link.send(MSG_PASSTHRU_DATA, data.data(), data.size()));
  }

  void close() { ASSERT_TRUE(ui.link.send(MSG_PASSTHRU_CLOSE, nullptr, 0)); }

  Bytes fromModule() const
  {
    Bytes bytes;
    for (const Received& r : all(MSG_PASSTHRU_DATA))
      bytes.insert(bytes.end(), r.msg.payload, r.msg.payload + r.msg.len);
    return bytes;
  }

  // The UI goes on, only the link starts again
  void resetLink()
  {
    ui.cfg.bootId++;
    ui.start(line.now);
  }

  int framesIn(int module, uint32_t ms)
  {
    const int before = modules.channelFrames[module];
    line.run(ms);
    return modules.channelFrames[module] - before;
  }

  const StepModule& module(int i) const { return rt.out.modules[i]; }

  // The module gets RF back with one restart: its supply is off for at least
  // 200 ms from now or from the last step on
  void expectOneRestart(int i)
  {
    EXPECT_FALSE(module(i).supply);
    EXPECT_FALSE(module(i).bootStrap);
    const uint32_t offMs =
        line.runUntil(1000, [&] { return module(i).supply != 0; });
    EXPECT_GE(offMs, 195u);
    EXPECT_LE(offMs, 240u);
    int changes = 0;
    uint8_t supply = 1;
    for (int ms = 0; ms < 1000; ms++) {
      line.step();
      changes += module(i).supply != supply;
      supply = module(i).supply;
    }
    EXPECT_EQ(changes, 0);
    EXPECT_GT(framesIn(i, 500), 50);
    EXPECT_EQ(ui.state.rfActive, 1);
  }
};
