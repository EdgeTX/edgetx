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

// The texts of the UI role in all languages

#include <gtest/gtest.h>

#include "edgetx.h"
#include "fonts.h"
#include "rtif/ui/rtif_ui.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

using namespace rtif;

extern void setLanguageFont(int idx);

// Of the narrowest colour screen with fonts of this size
constexpr int LINE_WIDTH = 300;

struct UiTexts : public testing::Test {
  FakeRt rt;
  UiProgram ui;

  // As the menu does it
  void setLanguage(int idx)
  {
    currentLangStrings = langStrings[idx];
    setLanguageFont(idx);
  }
};

TEST_F(UiTexts, FitIntoALine)
{
  ASSERT_TRUE(ui.startToMainView());
  ui.call([&] {
    int languages = 0;
    for (int i = 0; languagePacks[i]; i++) {
      if (!isTextLangAvail(i)) continue;
      languages++;
      setLanguage(i);
      char notice[100];
      snprintf(notice, sizeof(notice), STR_LUA_THROTTLE_NOTICE, 9);
      for (const char* text :
           {STR_RT_LINK_LOST, STR_RT_FW_DIFFERS, STR_RT_NO_MODEL,
            STR_RT_PREVIOUS_MODEL, STR_RT_REJECTED, STR_RT_REFUSED_REQUEST,
            STR_RT_NO_ANSWER, STR_CALIB_NOT_STORED, STR_RF_OFF,
            STR_RF_OFF_NOT_CALIBRATED, STR_RF_OFF_SCRIPT, STR_LUA_FALLBACK,
            STR_LUA_THROTTLE_SET, STR_LUA_THROTTLE_VALUE,
            (const char*)notice}) {
        ASSERT_TRUE(*text);
        // The notices are bold
        for (LcdFlags font : {FONT(STD), FONT(BOLD)})
          EXPECT_LE(lv_txt_get_width(text, strlen(text), getFont(font), 0,
                                     LV_TEXT_FLAG_NONE),
                    LINE_WIDTH)
              << languagePacks[i]->id << ": " << text;
      }
    }
    EXPECT_EQ(languages, 21);
  });
}

TEST_F(UiTexts, GermanNotice)
{
  ASSERT_TRUE(ui.startToMainView());
  ui.call([&] { setLanguage(getLanguageId("de")); });
  rt.alive = false;
  ui.run(1000);
  EXPECT_EQ(uiBanner(), "Keine Verbindung zum Funkteil");
}

TEST_F(UiTexts, ALongNoticeWraps)
{
  ASSERT_TRUE(ui.startToMainView());
  ui.call([&] {
    rtifUiShowBanner("Radio part rejected");
    lv_obj_t* banner = lv_obj_get_child(lv_layer_sys(), 0);
    ASSERT_STREQ(lv_label_get_text(banner), "Radio part rejected");
    lv_obj_update_layout(banner);
    const int width = lv_obj_get_width(banner);
    const int height = lv_obj_get_height(banner);
    // The screen of this board is wider than that of others
    std::string text = "Radio part rejected";
    while (text.size() < LCD_W / 5)
      text += " telemetrySensors[98].persistentValue";
    rtifUiShowBanner(text.c_str());
    lv_obj_update_layout(banner);
    lv_area_t area;
    lv_obj_get_coords(banner, &area);
    EXPECT_GE(area.x1, 0);
    EXPECT_LT(area.x2, LCD_W);
    EXPECT_GT(lv_obj_get_height(banner), height);
    // A short one again
    rtifUiShowBanner("Radio part rejected");
    lv_obj_update_layout(banner);
    EXPECT_EQ(lv_obj_get_width(banner), width);
    EXPECT_EQ(lv_obj_get_height(banner), height);
  });
}
