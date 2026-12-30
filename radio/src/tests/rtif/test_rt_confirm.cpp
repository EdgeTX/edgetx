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

// Requests that a key press on the radio must confirm, and the reboot

#include "rt_link.h"
#include "tests/rt_host/test_images.h"

using namespace rtif;

static constexpr uint8_t ONE_CONFIRM_KEY =
    TEST_CONFIRM_KEYS & (TEST_CONFIRM_KEYS - 1);
static constexpr uint8_t OTHER_KEY = 1;

static void call(RtLink& l, uint8_t type, uint8_t index, int32_t value)
{
  l.rt.calls.push_back({type, index, 0, value, {}});
}

// Returns the token
static uint8_t requestReboot(RtLink& l, uint8_t target)
{
  return l.sendCmd(CmdReboot{CMD_REBOOT, 0, target});
}

// The program ends with the reset
static uint32_t untilReset(RtLink& l, uint32_t maxMs)
{
  return l.line.runUntil(maxMs, [&] { return l.rt.out.resetRequested != 0; });
}

static void expectResult(RtLink& l, uint8_t token, uint8_t op, uint8_t status)
{
  EXPECT_EQ(l.result(token), status);
  const auto events = l.all(MSG_EV_CONFIRM_DONE);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(RtLink::as<EvConfirmDone>(events[0]).op, op);
  EXPECT_EQ(RtLink::as<EvConfirmDone>(events[0]).result, status);
}

static void expectNoAnswer(RtLink& l)
{
  EXPECT_TRUE(l.all(MSG_CMD_RESULT).empty());
  EXPECT_TRUE(l.all(MSG_EV_CONFIRM_DONE).empty());
}

TEST(RtConfirm, RebootAfterOneSecond)
{
  constexpr uint8_t PATTERN = 9;
  RtLink l("basic");
  l.connectUi();
  l.line.run(1000);  // no telemetry for 2 s
  const uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  const auto events = l.all(MSG_EV_CONFIRM_REQ);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(RtLink::as<EvConfirmReq>(events[0]).op, OP_REBOOT);
  EXPECT_EQ(RtLink::as<EvConfirmReq>(events[0]).timeoutS, 10);
  EXPECT_EQ(l.rt.out.patterns[PATTERN], 1);

  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.run(980);
  l.rt.in.keys = 0;
  l.line.run(1000);
  expectNoAnswer(l);
  EXPECT_TRUE(l.rt.out.pulses);
  EXPECT_EQ(l.rt.out.patterns[PATTERN], 2);  // every 2 s

  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.runUntil(1100, [&] { return l.result(token) >= 0; });
  // The acknowledgements arrive long before the 300 ms are over. New
  // commands do not delay the reset.
  EXPECT_LE(l.line.runUntil(1000,
                            [&] {
                              const CmdOneArg c = {CMD_SUBSCRIBE, 0, 0};
                              l.ui.link.send(MSG_CMD, &c, sizeof(c));
                              return l.rt.out.resetRequested != 0;
                            }),
            50u);
  EXPECT_TRUE(l.rt.out.resetRequested);
  expectResult(l, token, OP_REBOOT, STATUS_OK);
}

TEST(RtConfirm, OnlyTheseKeysAfterTheRequest)
{
  RtLink l("basic");
  l.connectUi();
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.run(100);
  const uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(2000);
  l.rt.in.keys = ONE_CONFIRM_KEY;
  l.line.run(1500);
  l.rt.in.keys = TEST_CONFIRM_KEYS | OTHER_KEY;
  l.line.run(1500);
  expectNoAnswer(l);
  for (int i = 0; i < 3; i++) {  // a gap starts the second again
    l.rt.in.keys = TEST_CONFIRM_KEYS;
    l.line.run(700);
    l.rt.in.keys = ONE_CONFIRM_KEY;
    l.line.run(20);
  }
  expectNoAnswer(l);
  EXPECT_TRUE(l.rt.out.pulses);
  l.line.run(10000);
  expectResult(l, token, OP_REBOOT, STATUS_CANCELLED);
  EXPECT_FALSE(l.rt.out.resetRequested);
}

TEST(RtConfirm, EndsAfterTenSeconds)
{
  RtLink l("basic");
  l.connectUi();
  const uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(9900);
  expectNoAnswer(l);
  l.line.run(200);
  expectResult(l, token, OP_REBOOT, STATUS_CANCELLED);
  EXPECT_EQ(l.rt.out.patterns[9], 5);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.run(3000);
  EXPECT_FALSE(l.rt.out.resetRequested);
  EXPECT_EQ(l.rt.out.patterns[9], 5);
}

TEST(RtConfirm, StateShowsThePendingRequest)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_FALSE(l.ui.fast.flags & FAST_CONFIRM_PENDING);
  requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  EXPECT_TRUE(l.ui.fast.flags & FAST_CONFIRM_PENDING);
  l.line.run(10000);
  EXPECT_FALSE(l.ui.fast.flags & FAST_CONFIRM_PENDING);
}

TEST(RtConfirm, KeysAreMaskedUntilTheyAreReleased)
{
  RtLink l("basic");
  l.connectUi();
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.run(100);
  EXPECT_EQ(l.ui.inputs.keys, TEST_CONFIRM_KEYS);
  requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  l.rt.in.keys = TEST_CONFIRM_KEYS | OTHER_KEY;
  l.line.run(100);
  EXPECT_EQ(l.ui.inputs.keys, OTHER_KEY);
  EXPECT_EQ(l.command(Cmd{CMD_CONFIRM_CANCEL, 0}), STATUS_OK);
  l.line.run(500);
  EXPECT_EQ(l.ui.inputs.keys, OTHER_KEY);
  l.rt.in.keys = ONE_CONFIRM_KEY;
  l.line.run(100);
  EXPECT_EQ(l.ui.inputs.keys, 0u);
  l.rt.in.keys = 0;
  l.line.run(100);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.run(100);
  EXPECT_EQ(l.ui.inputs.keys, TEST_CONFIRM_KEYS);
}

TEST(RtConfirm, SecondRequestEndsTheFirst)
{
  RtLink l("basic");
  l.connectUi();
  const uint8_t first = requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  const uint8_t second = requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  expectResult(l, first, OP_REBOOT, STATUS_CANCELLED);
  EXPECT_EQ(l.result(second), STATUS_EBUSY);
  l.received.clear();
  requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  EXPECT_EQ(l.all(MSG_EV_CONFIRM_REQ).size(), 1u);
}

TEST(RtConfirm, CancelCommand)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(l.command(Cmd{CMD_CONFIRM_CANCEL, 0}), STATUS_OK);
  l.line.run(100);
  EXPECT_TRUE(l.all(MSG_EV_CONFIRM_DONE).empty());
  const uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  // A request without a confirmation changes nothing
  EXPECT_EQ(l.command(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, 0, 4}),
            STATUS_UNSUPPORTED);
  EXPECT_EQ(l.result(token), -1);
  EXPECT_EQ(l.command(Cmd{CMD_CONFIRM_CANCEL, 0}), STATUS_OK);
  l.line.run(100);
  expectResult(l, token, OP_REBOOT, STATUS_CANCELLED);
}

TEST(RtConfirm, NeedsThePresentUi)
{
  RtLink l("basic");
  l.connect();
  uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(500);
  ASSERT_FALSE(l.rt.out.uiLink);
  EXPECT_EQ(l.result(token), STATUS_PRECONDITION);
  EXPECT_TRUE(l.all(MSG_EV_CONFIRM_REQ).empty());

  l.connectUi();
  token = requestReboot(l, REBOOT_NORMAL);
  l.ui.loopRuns = false;
  l.line.run(5200);
  ASSERT_FALSE(l.rt.out.uiLink);
  expectResult(l, token, OP_REBOOT, STATUS_CANCELLED);
}

// The new session does not know the request
TEST(RtConfirm, LinkResetEndsItWithoutAMessage)
{
  for (bool inTheQueue : {false, true}) {
    RtLink l("basic");
    l.connectUi();
    if (inTheQueue)
      call(l, TestCall::BLOCK_TASK, TestCall::TASK_HOUSEKEEPING, 190);
    requestReboot(l, REBOOT_NORMAL);
    l.line.run(inTheQueue ? 20 : 200);
    EXPECT_EQ(l.rt.out.patterns[9], !inTheQueue);
    l.received.clear();
    l.ui.cfg.bootId++;  // only the link starts again, the UI goes on
    l.ui.start(l.line.now);
    l.line.run(1500);
    ASSERT_TRUE(l.rt.out.uiLink);
    l.rt.in.keys = TEST_CONFIRM_KEYS;
    l.line.run(1500);
    EXPECT_FALSE(l.rt.out.resetRequested);
    expectNoAnswer(l);
    EXPECT_TRUE(l.all(MSG_EV_CONFIRM_REQ).empty());
    EXPECT_EQ(l.rt.out.patterns[9], !inTheQueue);
  }
}

// Messages that wait for room when the session ends
TEST(RtConfirm, UnsentMessagesEndWithTheSession)
{
  for (bool ended : {false, true}) {
    RtLink l("basic");
    l.connectUi();
    if (ended) {
      requestReboot(l, REBOOT_NORMAL);
      l.line.run(100);
    }
    l.line.lose = [](Direction dir, uint8_t type) {
      return dir == RT_TO_UI && type == MSG_EV_AUDIO;
    };
    call(l, TestCall::AUDIO_EVENT, 41, 60);
    l.line.run(20);
    if (ended)
      l.sendCmd(Cmd{CMD_CONFIRM_CANCEL, 0});
    else
      requestReboot(l, REBOOT_NORMAL);
    l.line.run(30);
    EXPECT_EQ(l.rt.out.patterns[9], 1);
    EXPECT_EQ(l.all(MSG_EV_CONFIRM_REQ).size(), ended);
    EXPECT_TRUE(l.all(MSG_EV_CONFIRM_DONE).empty());
    l.received.clear();
    l.ui.cfg.bootId += 0x100;
    l.ui.start(l.line.now);
    l.line.lose = nullptr;
    l.line.run(1500);
    ASSERT_TRUE(l.ui.link.up());
    expectNoAnswer(l);
    EXPECT_TRUE(l.all(MSG_EV_CONFIRM_REQ).empty());
  }
}

// ---- Reboot into the loader, which no target has

TEST(RtConfirm, NoLoader)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(l.command(CMD_REBOOT, REBOOT_LOADER), STATUS_UNSUPPORTED);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.run(3000);
  l.rt.in.keys = 0;
  l.line.run(100);
  EXPECT_TRUE(l.all(MSG_EV_CONFIRM_REQ).empty());
  EXPECT_TRUE(l.all(MSG_EV_CONFIRM_DONE).empty());
  EXPECT_FALSE(l.rt.out.resetRequested);

  // Another request goes on
  const uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  EXPECT_EQ(l.command(CMD_REBOOT, REBOOT_LOADER), STATUS_UNSUPPORTED);
  EXPECT_EQ(l.result(token), -1);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  untilReset(l, 1500);
  EXPECT_TRUE(l.rt.out.resetRequested);
  expectResult(l, token, OP_REBOOT, STATUS_OK);
}

// ---- Around the reboot

// 1 s for the keys and 300 ms for the UI
TEST(RtConfirm, RebootWithoutAcknowledgements)
{
  RtLink l("basic");
  l.connectUi();
  requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.lose = [](Direction dir, uint8_t type) {
    return dir == RT_TO_UI &&
           (type == MSG_CMD_RESULT || type == MSG_EV_CONFIRM_DONE);
  };
  EXPECT_NEAR(untilReset(l, 3000), 1310, 20);
  EXPECT_TRUE(l.rt.out.resetRequested);
}

TEST(RtConfirm, RebootWithAnotherBuild)
{
  RtLink l("basic");
  l.ui.cfg.buildId[0] ^= 1;
  l.connectUi(false);
  l.line.run(1000);
  const uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  EXPECT_EQ(l.all(MSG_EV_CONFIRM_REQ).size(), 1u);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  untilReset(l, 1500);
  EXPECT_TRUE(l.rt.out.resetRequested);
  expectResult(l, token, OP_REBOOT, STATUS_OK);
}

// The queues are full when the result is ready
TEST(RtConfirm, ResultWaitsForRoom)
{
  for (bool confirmed : {false, true}) {
    RtLink l("basic");
    l.connectUi();
    const uint8_t token = requestReboot(l, REBOOT_NORMAL);
    l.line.run(100);
    if (confirmed) {
      l.rt.in.keys = TEST_CONFIRM_KEYS;
      l.line.run(900);
    } else {
      l.line.run(9850);
    }
    // More events and results than the queues hold, none of them arrives for
    // 200 ms
    call(l, TestCall::AUDIO_EVENT, 41, 60);
    static uint32_t blockedUntil;
    static const uint32_t* now;
    now = &l.line.now;
    blockedUntil = l.line.now + 200;
    l.line.lose = [](Direction dir, uint8_t type) {
      return dir == RT_TO_UI && *now < blockedUntil &&
             (type == MSG_EV_AUDIO || type == MSG_CMD_RESULT);
    };
    for (int ms = 0; ms < 40; ms++) {
      const CmdOneArg c = {CMD_SUBSCRIBE, 0, 0};
      l.ui.link.send(MSG_CMD, &c, sizeof(c));
      l.line.step();
    }
    if (confirmed)
      untilReset(l, 1000);
    else
      l.line.run(1000);
    EXPECT_EQ(l.rt.out.resetRequested, confirmed);
    expectResult(l, token, OP_REBOOT, confirmed ? STATUS_OK : STATUS_CANCELLED);
  }
}

// Housekeeping ends everything, also if the link task hangs
TEST(RtConfirm, BlockedLinkTask)
{
  constexpr uint8_t MODE_BIND = 5;
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(l.command(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, 1, MODE_BIND}),
            STATUS_OK);
  const uint8_t token = requestReboot(l, REBOOT_NORMAL);
  l.line.run(100);
  EXPECT_EQ(l.rt.out.modules[1].mode, MODE_BIND);
  call(l, TestCall::BLOCK_TASK, TestCall::TASK_LINK, 2000);
  l.rt.in.keys = TEST_CONFIRM_KEYS;
  EXPECT_LE(l.line.runUntil(
                2000, [&] { return l.rt.out.modules[1].mode != MODE_BIND; }),
            360u);
  l.line.run(1600);
  EXPECT_FALSE(l.rt.out.resetRequested);
  EXPECT_FALSE(l.rt.out.watchdogReset);
  l.line.lose = nullptr;
  l.line.run(3000);
  EXPECT_NE(l.result(token), STATUS_OK);
}
