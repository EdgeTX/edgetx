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

// The page "USB Joystick" of the model with the RT firmware: what the user sets
// there arrives in the reports of the RT

#include "quick_menu.h"
#include "tests/rtif_ui/ui_sync.h"
#include "usb_joystick.h"

constexpr int CLASSIC_REPORT = 19;

// Report with axes, 32 buttons and the battery
constexpr int extendedReport(int axes) { return 2 * axes + 4 + 1; }

struct UiJoystick : public UiRtSync {
  void SetUp() override
  {
    start();
    lv_async_call(
        [](void*) { QuickMenu::openPage(QM_MODEL_SETUP); }, nullptr);
    ui.run(500);
    touch(STR_USBJOYSTICK_LABEL);
    ASSERT_TRUE(uiShows(STR_USBJOYSTICK_EXTMODE));
  }

  void touch(const char* text)
  {
    SCOPED_TRACE(text);
    lv_obj_t* button = uiButton(text);
    ASSERT_TRUE(button);
    lv_obj_scroll_to_view_recursive(button, LV_ANIM_OFF);
    ui.touch(button);
    ui.run(300);
  }

  // Opens the choice that shows the first text and takes the second one
  void choose(const char* shown, const char* wanted)
  {
    SCOPED_TRACE(wanted);
    touch(shown);
    touchLine(wanted);
  }

  void touchLine(const char* text)
  {
    lv_point_t line;
    ASSERT_TRUE(uiFindLine(text, line)) << text;
    ui.touch(line);
    ui.run(300);
  }

  const StepJoystick& joystick() const { return rtHostOut.joystick; }
  int axis(int i) const
  {
    return joystick().report[2 * i] | joystick().report[2 * i + 1] << 8;
  }

  std::string channel(int i)
  {
    return getSourceString(MIXSRC_FIRST_CH + i);
  }
};

TEST_F(UiJoystick, ClassicShowsOnlyTheMode)
{
  EXPECT_TRUE(uiShows(STR_VUSBJOYSTICK_EXTMODE[0]));
  EXPECT_FALSE(uiShows(STR_USBJOYSTICK_IF_MODE));
  EXPECT_FALSE(uiShows(STR_USBJOYSTICK_CIRC_COUTOUT));
  EXPECT_FALSE(uiShows(channel(0).c_str()));
  EXPECT_FALSE(uiShows(STR_USBJOYSTICK_APPLY_CHANGES));
}

TEST_F(UiJoystick, SettingsReachTheRtWithoutAButton)
{
  EXPECT_EQ(joystick().reportLen, CLASSIC_REPORT);
  choose(STR_VUSBJOYSTICK_EXTMODE[0], STR_VUSBJOYSTICK_EXTMODE[1]);
  EXPECT_TRUE(uiShows(STR_USBJOYSTICK_IF_MODE));
  EXPECT_TRUE(uiShows(STR_USBJOYSTICK_CIRC_COUTOUT));
  EXPECT_TRUE(uiShows(channel(0).c_str()));
  EXPECT_FALSE(uiShows(STR_USBJOYSTICK_APPLY_CHANGES));
  ui.run(1000);
  EXPECT_EQ(joystick().reportLen, extendedReport(0));

  uint8_t changes = joystick().changes;
  choose(STR_VUSBJOYSTICK_IF_MODE[0], STR_VUSBJOYSTICK_IF_MODE[1]);
  ui.run(1000);
  EXPECT_EQ(g_model.usbJoystickIfMode, USBJOYS_GAMEPAD);
  EXPECT_EQ(joystick().changes, changes + 1);

  // The first channel becomes an axis
  touch(channel(0).c_str());
  choose(STR_VUSBJOYSTICK_CH_MODE[USBJOYS_CH_NONE],
         STR_VUSBJOYSTICK_CH_MODE[USBJOYS_CH_AXIS]);
  ui.run(1000);
  EXPECT_EQ(joystick().reportLen, extendedReport(1));
  for (int value : {1000, 3000}) {
    uiAnalogs[0] = value;
    ui.run(200);
    EXPECT_NEAR(axis(0), channelOutputs[0] + 1024, 3);
    EXPECT_GT(abs(channelOutputs[0]), 200);
  }
  expectSameImages();
  EXPECT_EQ(uiBanner(), "");
}

TEST_F(UiJoystick, ClearAndAnotherModel)
{
  g_model.usbJoystickCh[0].mode = USBJOYS_CH_AXIS;
  choose(STR_VUSBJOYSTICK_EXTMODE[0], STR_VUSBJOYSTICK_EXTMODE[1]);
  ui.run(1000);
  EXPECT_EQ(joystick().reportLen, extendedReport(1));
  touch(channel(0).c_str());
  touchLine(STR_CLEAR);
  ui.run(1000);
  EXPECT_EQ(joystick().reportLen, extendedReport(0));

  ui.selectModel(SECOND, false);
  EXPECT_TRUE(ui.runUntil(
      3000, [&] { return joystick().reportLen == CLASSIC_REPORT; }));
}
