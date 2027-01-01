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

// The UI with the RT program of another build: only the frozen messages are on
// the line, and the user sees that the builds differ

#include <gtest/gtest.h>

#include <set>

#include "edgetx.h"
#include "rtif/rtif_frame.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "targets/simu/rt_host_port.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

// The types of the messages in these bytes
static void addTypes(std::set<int>& types, Assembler& assembler,
                     const std::vector<uint8_t>& bytes)
{
  size_t len;
  for (uint8_t byte : bytes)
    if (const uint8_t* msg = assembler.push(byte, len)) types.insert(msg[3]);
}

TEST(UiOtherBuild, OnlyFrozenMessages)
{
  std::set<int> types;  // in both directions
  Assembler toRt, toUi;
  rtHostStep = [&](const std::vector<uint8_t>& rx, std::vector<uint8_t>& tx) {
    rtHostProcessStep(rx, tx);
    addTypes(types, toRt, rx);
    addTypes(types, toUi, tx);
  };
  {
    UiProgram ui;
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(
        1000, [] { return uiLink.peer() == UiLink::PEER_OTHER_BUILD; }));
    ui.run(100);
    EXPECT_EQ(uiBanner(), "Radio part firmware differs");
    EXPECT_TRUE(ui.runUntil(2000, [] { return rtHostOut.uiLink != 0; }));

    const uint32_t session = uiLink.session();
    const unsigned starts = rtHostStarts;
    const uint32_t dropped = rtHostOut.eventsDropped;
    const int16_t stick = calibratedAnalogs[0];
    const int16_t channel = channelOutputs[0];
    uiAnalogs[0] = 3500;
    rtHostCalls.push_back({TestCall::AUDIO_EVENT, 5, 0, 1, {}});
    EXPECT_FALSE(ui.runUntil(5000, rtifUiMirrorOpen));
    EXPECT_EQ(rtHostOut.eventsDropped, dropped + 1);
    EXPECT_GT(rtHostOut.input, 500);  // the stick has moved on the RT
    EXPECT_EQ(calibratedAnalogs[0], stick);
    EXPECT_EQ(channelOutputs[0], channel);

    // The first one needs the model, the second one does not
    for (uint8_t cmdId : {CMD_FLIGHT_RESET, CMD_RESET_GLOBAL_TIMER}) {
      EXPECT_EQ(uiBanner(), "Radio part firmware differs");
      EXPECT_FALSE(rtifUiRequest(cmdId, 0));
      ui.run(100);
      EXPECT_EQ(uiBanner(), "No answer from the radio part");
      ui.run(3000);
    }

    EXPECT_NE(rtHostOut.uiLink, 0);
    EXPECT_EQ(uiLink.session(), session);
    EXPECT_EQ(rtHostStarts, starts);
    types.erase(MSG_ACK);  // may come, but nothing here needs one
    EXPECT_EQ(types,
              (std::set<int>{MSG_HELLO, MSG_STATE_MIN, MSG_UI_HEARTBEAT}));
  }
  rtHostStep = rtHostProcessStep;
}
