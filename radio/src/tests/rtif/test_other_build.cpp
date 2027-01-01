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

// The RT firmware of another build with a UI stub of this one: only the frozen
// messages are on the line, and the reboot works

#include <set>

#include "rt_link.h"

using namespace rtif;

TEST(OtherBuild, OnlyFrozenMessagesUpToTheReboot)
{
  RtLink l;
  std::set<int> types;  // of all frames in both directions
  l.line.lose = [&](Direction, uint8_t type) {
    types.insert(type);
    return false;
  };
  l.connect(false);
  ASSERT_FALSE(HasFatalFailure());
  EXPECT_NE(
      memcmp(l.ui.link.peer().buildId, RTIF_BUILD_ID, sizeof(RTIF_BUILD_ID)),
      0);
  l.rt.calls.push_back({TestCall::AUDIO_EVENT, 5, 0, 1, {}});
  l.line.run(2000);
  EXPECT_TRUE(l.rt.out.uiLink);
  EXPECT_EQ(l.rt.out.eventsDropped, 1u);
  types.erase(MSG_ACK);  // may come, but nothing here needs one
  EXPECT_EQ(types, (std::set<int>{MSG_HELLO, MSG_STATE_MIN, MSG_UI_HEARTBEAT}));
  types.clear();

  // The RT has no model
  ASSERT_TRUE(l.ui.request(MSG_OWNED_DUMP_REQ, nullptr, 0));
  l.line.run(100);
  const auto parts = l.all(MSG_OWNED_DUMP);
  ASSERT_EQ(parts.size(), 1u);
  EXPECT_EQ(RtLink::as<OwnedDump>(parts[0]).last, 1);
  EXPECT_EQ(RtLink::as<OwnedDump>(parts[0]).n, 0);

  const uint8_t token = l.sendCmd(CmdReboot{CMD_REBOOT, 0, REBOOT_NORMAL});
  l.line.run(500);
  const auto requests = l.all(MSG_EV_CONFIRM_REQ);
  ASSERT_EQ(requests.size(), 1u);
  EXPECT_EQ(RtLink::as<EvConfirmReq>(requests[0]).op, OP_REBOOT);
  EXPECT_EQ(l.result(token), -1);
  EXPECT_FALSE(l.rt.out.resetRequested);

  l.rt.in.keys = TEST_CONFIRM_KEYS;
  l.line.runUntil(1500, [&] { return l.rt.out.resetRequested != 0; });
  EXPECT_TRUE(l.rt.out.resetRequested);
  EXPECT_EQ(l.result(token), STATUS_OK);
  const auto ends = l.all(MSG_EV_CONFIRM_DONE);
  ASSERT_EQ(ends.size(), 1u);
  EXPECT_EQ(RtLink::as<EvConfirmDone>(ends[0]).op, OP_REBOOT);
  EXPECT_EQ(RtLink::as<EvConfirmDone>(ends[0]).result, STATUS_OK);

  for (int type : {MSG_HELLO, MSG_ACK, MSG_STATE_MIN, MSG_UI_HEARTBEAT,
                   MSG_OWNED_DUMP_REQ, MSG_OWNED_DUMP, MSG_CMD, MSG_CMD_RESULT,
                   MSG_EV_CONFIRM_REQ, MSG_EV_CONFIRM_DONE})
    types.erase(type);
  EXPECT_EQ(types, std::set<int>{});
}
