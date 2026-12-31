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

// The UI sends one kind of message as fast as the link can. The frames to the
// modules and the 10 ms timer keep their periods, and the watchdog is fed. The
// program calculates in no time, so this does not show the processor time.

#include <random>
#include <string>

#include "crossfire_modules.h"
#include "messages.h"
#include "rt_link.h"

using namespace rtif;

struct Load {
  const char* name;
  uint8_t type;
  std::vector<Bytes> payloads;  // sent in turns
};

static Bytes tunnelFrame()
{
  return Bytes{0} + crossfireFrame(0xEE, 0x2D, Bytes(60, 1));
}

template <class... T>
static Load command(const char* name, T... cmds)
{
  return {name, MSG_CMD, {bytesOf(cmds)...}};
}

static Load oneArg(const char* name, uint8_t cmdId, uint8_t arg0, uint8_t arg1)
{
  return command(name, CmdOneArg{cmdId, 0, arg0}, CmdOneArg{cmdId, 0, arg1});
}

// All messages to the RT except CMD_RESTART_MODULE and CMD_TRIM_OP, which stop
// the mixer on an unsplit radio as well
static const std::vector<Load>& loads()
{
  constexpr uint8_t RANGECHECK = 7;
  static const std::vector<Load> result = {
      oneArg("REBOOT", CMD_REBOOT, REBOOT_NORMAL, REBOOT_LOADER),
      command("CONFIRM_CANCEL", Cmd{CMD_CONFIRM_CANCEL, 0}),
      command("TIMER", CmdTimer{CMD_TIMER, 0, TIMER_OP_SET, 0, 100},
              CmdTimer{CMD_TIMER, 0, TIMER_OP_RESET, 1, 0}),
      command("FLIGHT_RESET", Cmd{CMD_FLIGHT_RESET, 0}),
      oneArg("RESET_GLOBAL_TIMER", CMD_RESET_GLOBAL_TIMER, 0, 1),
      command("TELEM", CmdTelem{CMD_TELEM, 0, TELEM_OP_RESET_ALL, 0},
              CmdTelem{CMD_TELEM, 0, TELEM_OP_CLEAR, 1}),
      oneArg("DISCOVER_SENSORS", CMD_DISCOVER_SENSORS, 0, 1),
      command("TELEM_VALUE",
              CmdTelemValue{CMD_TELEM_VALUE, 0, 0, 1, 0, 0, 5, 0, 0}),
      command("STICKY_LS", CmdStickyLs{CMD_STICKY_LS, 0, 0, 1},
              CmdStickyLs{CMD_STICKY_LS, 0, 0, 0}),
      command("START_RF", CmdStartRf{CMD_START_RF, 0, TEST_MODEL_ID, 0},
              CmdStartRf{CMD_START_RF, 0, TEST_MODEL_ID, 1}),
      command("SET_MODULE_MODE",
              CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, 1, RANGECHECK},
              CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, 1, 0}),
      oneArg("FAILSAFE_CAPTURE", CMD_FAILSAFE_CAPTURE, 0, 1),
      oneArg("CALIB", CMD_CALIB, CALIB_STEP_MIDPOINT, CALIB_STEP_START),
      oneArg("BRIDGE", CMD_BRIDGE, 1, 0),
      oneArg("MODULE_BOOT", CMD_MODULE_BOOT, 1, 0),
      oneArg("SUBSCRIBE", CMD_SUBSCRIBE, 0xF, 0),
      {"OWNED_WRITE", MSG_OWNED_WRITE, {bytesOf(OwnedList{})}},
      {"OWNED_DUMP_REQ", MSG_OWNED_DUMP_REQ, {{}}},
      {"SYNC_BEGIN", MSG_SYNC_BEGIN, {bytesOf(SyncBegin{})}},
      {"SYNC_DATA", MSG_SYNC_DATA, {bytesOf(SyncData{}) + Bytes(224, 1)}},
      {"SYNC_COMMIT", MSG_SYNC_COMMIT, {bytesOf(SyncCommit{})}},
      {"TUN_TELEM_TX", MSG_TUN_TELEM_TX, {tunnelFrame()}},
      {"PASSTHRU_OPEN",
       MSG_PASSTHRU_OPEN,
       {bytesOf(PassthruOpen{0, 0, 115200})}},
      {"PASSTHRU_DATA", MSG_PASSTHRU_DATA, {Bytes(240, 1)}},
      {"PASSTHRU_CLOSE", MSG_PASSTHRU_CLOSE, {{}}},
      {"FW_BEGIN", MSG_FW_BEGIN, {bytesOf(FwBegin{})}},
      {"FW_DATA", MSG_FW_DATA, {bytesOf(FwData{}) + Bytes(224, 1)}},
      {"FW_END", MSG_FW_END, {{}}},
      {"UI_HEARTBEAT",
       MSG_UI_HEARTBEAT,
       {bytesOf(UiHeartbeat{UI_RUNNING, 0, 1})}},
      {"UI_ACTIVITY", MSG_UI_ACTIVITY, {{}}},
      {"LUAMIX_OUT", MSG_LUAMIX_OUT, {bytesOf(LuamixOut{0})}},
  };
  return result;
}

// Counts the messages that it could send
static int sendAsFastAsPossible(RtLink& l, const Load& load)
{
  static size_t turn;
  int count = 0;
  const auto next = [&]() -> const Bytes& {
    count++;
    return load.payloads[turn++ % load.payloads.size()];
  };
  if (load.type != MSG_UI_HEARTBEAT && load.type != MSG_UI_ACTIVITY &&
      load.type != MSG_LUAMIX_OUT) {
    while (l.ui.link.room()) {
      const Bytes& p = next();
      if (!l.ui.link.send(load.type, p.data(), p.size())) {
        ADD_FAILURE() << "the link refuses it";
        break;
      }
    }
    return count;
  }
  // State messages do not wait in a queue. Fills nine of ten milliseconds, the
  // stub needs the rest.
  BytePipe& pipe = l.line.pipe[UI_TO_RT];
  for (uint64_t us = l.line.now * 1000ull;
       l.line.now % 10 && us < (l.line.now + 1) * 1000ull; us += 50) {
    if (!pipe.idle(us)) continue;
    uint8_t msg[MAX_MSG], wire[MAX_WIRE];
    const Bytes& p = next();
    const size_t len = l.ui.link.unreliable(load.type, p.data(), p.size(), msg);
    if (!len) {
      ADD_FAILURE() << "the link refuses it";
      break;
    }
    pipe.send(wire, encodeFrame(msg, len, wire), us);
  }
  return count;
}

// Longest time between two frames with channels. As on an unsplit radio, one is
// left out after a flight reset or a new failsafe position, and a frame of Lua
// takes the place of one.
static uint32_t maxPeriodOf(const Load& load)
{
  const std::string name = load.name;
  return name == "FLIGHT_RESET" || name == "FAILSAFE_CAPTURE" ||
                 name == "TUN_TELEM_TX"
             ? 8
             : 4;
}

TEST(RtLoad, PeriodsStayExact)
{
  for (const Load& load : loads()) {
    SCOPED_TRACE(load.name);
    RtLink l("basic");
    CrossfireModules modules(l.rt);
    l.connectUi();
    l.line.run(500);
    const uint32_t maxPeriod = maxPeriodOf(load);
    int count = 0;
    int frames[STEP_MODULES] = {modules.channelFrames[0],
                                modules.channelFrames[1]};
    uint32_t frameMs[STEP_MODULES] = {};
    uint32_t timerTaskMs = l.rt.out.timerTaskMs;
    uint32_t timerMs = 0;
    int wrongPeriods = 0;
    // By the clock of the RT: it runs late while the line to the UI is busy
    uint32_t now = 0;
    const auto receiveFrames = l.rt.afterStep;
    l.rt.afterStep = [&] {
      receiveFrames();
      now++;
      if (l.rt.out.timerTaskMs != timerTaskMs) {
        wrongPeriods += l.rt.out.timerTaskMs - timerTaskMs != 10;
        timerTaskMs = l.rt.out.timerTaskMs;
        timerMs = now;
      }
      for (int i = 0; i < STEP_MODULES; i++) {
        if (modules.channelFrames[i] == frames[i]) continue;
        frames[i] = modules.channelFrames[i];
        const uint32_t period = now - frameMs[i];
        wrongPeriods += frameMs[i] && (period % 4 || period > maxPeriod);
        frameMs[i] = now;
      }
    };
    for (int ms = 0; ms < 3000; ms++) {
      count += sendAsFastAsPossible(l, load);
      l.line.step();
      ASSERT_FALSE(l.rt.out.watchdogReset);
    }
    l.rt.afterStep = nullptr;
    EXPECT_EQ(wrongPeriods, 0);
    EXPECT_NE(frameMs[0], 0u);
    EXPECT_LE(now - frameMs[0], maxPeriod);
    EXPECT_LE(now - frameMs[1], maxPeriod);
    EXPECT_LE(now - timerMs, 20u);
    EXPECT_GT(count, 200);
    EXPECT_TRUE(l.ui.link.up());
    EXPECT_TRUE(l.rt.out.uiLink);
    EXPECT_EQ(l.ui.link.counters().resets, 0u);
  }
}

// What the RT does while the UI is killed again and again, or never
struct UiKills {
  Bytes frames;  // everything for the modules, with its time
  uint32_t timerMs = 0;
  int wrongPeriods = 0;
  uint32_t longestLoss = 0;  // until the RT notices it
  int losses = 0;
  int32_t timer;

  UiKills(int count, bool kills)
  {
    RtLink l("basic");
    CrossfireModules modules(l.rt);
    l.connectUi();
    std::mt19937 rng(1);
    uint32_t now = 0;
    const auto receiveFrames = l.rt.afterStep;
    l.rt.afterStep = [&] {
      receiveFrames();
      now++;
      l.rt.in.analogs[0] = now % 4096;
      wrongPeriods += l.rt.out.timerTaskMs != timerMs &&
                      l.rt.out.timerTaskMs - timerMs != 10;
      timerMs = l.rt.out.timerTaskMs;
      for (const Bytes& tx : l.rt.moduleTx) {
        if (tx.empty()) continue;
        const Bytes frame = bytesOf(now) + tx;
        frames.insert(frames.end(), frame.begin(), frame.end());
      }
    };
    timerMs = l.rt.out.timerTaskMs;
    for (int i = 0; i < count; i++) {
      // One of ten lives until the RT takes it for connected
      const uint32_t alive = i % 10 ? rng() % 300 : 1500;
      const uint32_t dead = 100 + rng() % 500;
      l.line.run(alive);
      const bool wasUp = l.rt.out.uiLink;
      if (kills) l.line.lose = [](Direction, uint8_t) { return true; };
      uint32_t loss = 0;
      for (uint32_t ms = 0; ms < dead; ms++) {
        l.line.step();
        if (l.rt.out.uiLink) loss = ms + 1;
      }
      if (!kills) continue;
      if (wasUp && dead > 360) {
        losses++;
        longestLoss = std::max(longestLoss, loss);
      }
      l.line.lose = nullptr;
      l.ui.cfg.bootId += 0x100;
      l.ui.start(l.line.now);
    }
    timer = l.rt.out.timers[0];
    l.rt.afterStep = nullptr;
  }
};

TEST(RtLoad, UiKilledAgainAndAgain)
{
  const char* env = getenv("RTIF_UI_KILLS");
  const int count = env ? atoi(env) : 100;
  const UiKills kills(count, true);
  const UiKills reference(count, false);
  EXPECT_EQ(kills.wrongPeriods, 0);
  EXPECT_GE(kills.losses, count / 50);
  EXPECT_LE(kills.longestLoss, 360u);
  EXPECT_EQ(kills.timer, reference.timer);
  EXPECT_GT(reference.frames.size(), 1000u * count);
  EXPECT_TRUE(kills.frames == reference.frames);
}
