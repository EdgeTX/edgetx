/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include "gtests.h"

#if defined(COLORLCD) && defined(ALL_LANGS)

#include <vector>

#include "fonts.h"
#include "translations/tts/tts.h"

extern void setLanguageFont(int idx);

static const FontIndex packedFonts[] = {
    FONT_BOLD_INDEX, FONT_XXS_INDEX, FONT_XS_INDEX,  FONT_L_INDEX,
    FONT_XL_INDEX,   FONT_XXL_INDEX, FONT_LXL_INDEX,
};

class PackedFonts : public testing::Test
{
 protected:
  void SetUp() override { setLanguageFont(getLanguageId("en")); }
  void TearDown() override { setLanguageFont(getLanguageId("en")); }

  // Get the bitmap of a glyph the way LVGL does to draw it
  static std::vector<uint8_t> getBitmap(const lv_font_t* font, uint32_t letter,
                                        const lv_font_t** resolved = nullptr)
  {
    lv_font_glyph_dsc_t glyph;
    if (!lv_font_get_glyph_dsc(font, &glyph, letter, 0)) return {};
    if (resolved) *resolved = glyph.resolved_font;

    auto data = lv_font_get_glyph_bitmap(glyph.resolved_font, letter);
    if (!data) return {};
    return {data, data + (glyph.box_w * glyph.box_h * glyph.bpp + 7) / 8};
  }

  static bool isBlank(const std::vector<uint8_t>& bitmap)
  {
    for (auto b : bitmap)
      if (b) return false;
    return true;
  }
};

TEST_F(PackedFonts, latin)
{
  for (auto idx : packedFonts) {
    auto font = getFont(idx << 8);
    ASSERT_NE(font, nullptr);
    EXPECT_GT(font->line_height, 0);
    for (uint32_t letter = '!'; letter <= '~'; letter += 1)
      EXPECT_FALSE(isBlank(getBitmap(font, letter)))
          << "font " << idx << " letter " << letter;
  }
}

// A vertical bar: all the rows are the same, except for the antialiased ends
TEST_F(PackedFonts, pixels)
{
  auto font = getFont(FONT(XXL));
  auto bitmap = getBitmap(font, '|');
  lv_font_glyph_dsc_t glyph;
  ASSERT_TRUE(lv_font_get_glyph_dsc(font, &glyph, '|', 0));
  ASSERT_EQ(glyph.bpp, 4);
  ASSERT_GT(glyph.box_h, 3);

  auto pixel = [&](int x, int y) {
    int i = y * glyph.box_w + x;
    return (i & 1) ? bitmap[i / 2] & 0x0F : bitmap[i / 2] >> 4;
  };
  EXPECT_EQ(pixel(glyph.box_w / 2, 1), 15);
  for (int y = 2; y < glyph.box_h - 1; y += 1)
    for (int x = 0; x < glyph.box_w; x += 1)
      EXPECT_EQ(pixel(x, y), pixel(x, 1)) << "x " << x << " y " << y;
}

// All languages but EN share the same buffers
TEST_F(PackedFonts, switchLanguage)
{
  const struct {
    const char* lang;
    uint32_t letter;
  } langs[] = {
      {"tw", 0x4E2D}, {"cn", 0x4E2D}, {"jp", 0x30A2},
      {"ko", 0xC124}, {"ru", 0x0430}, {"ua", 0x0430},
  };

  for (auto idx : {FONT_BOLD_INDEX, FONT_XXS_INDEX, FONT_XS_INDEX, FONT_L_INDEX,
                   FONT_XL_INDEX}) {
    setLanguageFont(getLanguageId("en"));
    auto latin = getBitmap(getFont(idx << 8), 'A');

    std::vector<std::vector<uint8_t>> first;
    for (int pass = 0; pass < 2; pass += 1) {
      for (size_t i = 0; i < DIM(langs); i += 1) {
        setLanguageFont(getLanguageId(langs[i].lang));
        auto font = getFont(idx << 8);

        const lv_font_t* resolved = nullptr;
        auto bitmap = getBitmap(font, langs[i].letter, &resolved);
        EXPECT_EQ(resolved, font) << langs[i].lang << " font " << idx;
        EXPECT_FALSE(isBlank(bitmap)) << langs[i].lang << " font " << idx;

        if (pass == 0)
          first.push_back(bitmap);
        else
          EXPECT_EQ(bitmap, first[i]) << langs[i].lang << " font " << idx;

        // Not in the language font: from the EN font
        EXPECT_EQ(getBitmap(font, 'A', &resolved), latin);
        EXPECT_NE(resolved, font);
      }
    }
  }
}

#endif
