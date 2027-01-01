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

// For the tests of the settings: with an RT that does what the test needs, and
// with the RT program

#include <gtest/gtest.h>
#include <string.h>

#include "edgetx.h"
#include "rtif/rtif_owned.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "storage/sdcard_common.h"
#include "storage/storage.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

static const char FIRST[] = "model1.yml";
static const char SECOND[] = "model2.yml";

inline uint32_t idOf(const char* file)
{
  return ~rtif::crc32Add(~0u, file, strlen(file));
}

inline void selectModel(const char* name)
{
  storageFlushCurrentModel();
  storageCheck(true);
  strncpy(g_eeGeneral.currModelFilename, name, LEN_MODEL_FILENAME);
  ASSERT_FALSE(loadModel(name, false));
}

inline uint32_t uiModelCrc() { return rtif::rtImageCrc(g_model); }

inline uint32_t uiRadioCrc()
{
  rtif::rtImageSetFlexSwitches(g_eeGeneral);
  return rtif::rtImageCrc(g_eeGeneral);
}

inline TestCall testCall(TestCall::Type type, uint8_t index = 0,
                         uint8_t part = 0, int32_t value = 0)
{
  TestCall call = {};
  call.type = type;
  call.index = index;
  call.part = part;
  call.value = value;
  return call;
}

struct UiSync : public testing::Test {
  FakeRt rt;
  UiProgram ui;

  void SetUp() override
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(2000, rtifUiMirrorOpen));
    ui.run(100);
    ASSERT_EQ(rt.pushes.size(), 2u);
    ASSERT_EQ(uiBanner(), "");
  }

  // The number of pushes since the last call
  size_t pushes()
  {
    const size_t count = rt.pushes.size() - counted_;
    counted_ = rt.pushes.size();
    return count;
  }

  void newSession()
  {
    rt.restart();
    ASSERT_TRUE(ui.runUntil(
        1000, [] { return rtif::uiLink.peer() == rtif::UiLink::PEER_NONE; }));
    ASSERT_TRUE(ui.runUntil(
        1000, [] { return rtif::uiLink.peer() == rtif::UiLink::PEER_UP; }));
    ui.run(60);
  }

 private:
  size_t counted_ = 2;
};

struct UiRtSync : public testing::Test {
  UiProgram ui;

  void start()
  {
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(3000, rtifUiMirrorOpen));
    ui.run(300);
  }

  // Both sides have the same settings
  void expectSameImages()
  {
    TestCall call = {};
    call.type = TestCall::READ_IMAGES;
    rtHostCalls = {call};
    ui.run(3);
    uint32_t crcs[2];
    memcpy(crcs, rtHostImages.crcs, sizeof(crcs));
    EXPECT_EQ(crcs[0], uiRadioCrc());
    EXPECT_EQ(crcs[1], uiModelCrc());
    // These CRCs leave out the owned values
    const ModelCoreData model = rtModel();
    for (int i = 0; i < rtif::OWNED_COUNT; i++)
      EXPECT_EQ(rtif::readOwned(model, i), rtif::readOwned(g_model, i)) << i;
  }

  // As READ_IMAGES has reported it
  ModelCoreData rtModel()
  {
    ModelCoreData model;
    memcpy(&model, rtHostImages.model, sizeof(model));
    return model;
  }

  // The tone of a restarted RT is one that does not know the settings
  void restartRt()
  {
    rtHostKill();
    ASSERT_TRUE(ui.runUntil(
        1000, [] { return rtif::uiLink.peer() == rtif::UiLink::PEER_NONE; }));
    ASSERT_TRUE(ui.runUntil(
        4000, [] { return rtif::uiLink.peer() == rtif::UiLink::PEER_UP; }));
  }
};
