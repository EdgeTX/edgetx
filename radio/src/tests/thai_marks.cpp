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

// Thai marks placed as shaping would (gui/colorlcd/thai_text.h), drawn by
// LVGL in every Thai font the UI uses.

#include "gtests.h"

#if defined(COLORLCD) && defined(ALL_LANGS)

#include <string>
#include <vector>

#include "fonts.h"
#include "translations/translations.h"
#include "translations/tts/tts.h"

extern void setLanguageFont(int idx);  // fonts.cpp

namespace {

// A drawn text: which pixels are ink (brighter than a quarter, white on
// black), rows from the top.
struct Ink {
  int w = 0, h = 0;
  std::vector<bool> px;
  bool at(int x, int y) const { return px[y * w + x]; }
};

constexpr uint8_t InkLevel = 64;

Ink draw(const lv_font_t* font, const char* text)
{
  lv_obj_t* l = lv_label_create(lv_scr_act());
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_obj_set_style_pad_all(l, 0, 0);
  lv_label_set_text(l, text);
  lv_obj_update_layout(l);
  Ink ink;
  lv_img_dsc_t* snap = lv_snapshot_take(l, LV_IMG_CF_TRUE_COLOR);
  if (snap) {
    ink.w = snap->header.w;
    ink.h = snap->header.h;
    auto c = (const lv_color_t*)snap->data;
    for (int i = 0; i < ink.w * ink.h; i++)
      ink.px.push_back(lv_color_brightness(c[i]) >= InkLevel);
    lv_snapshot_free(snap);
  }
  lv_obj_del(l);
  return ink;
}

// The ink of `with` that `without` lacks: what one more mark drew.
struct Box {
  int left = INT32_MAX, right = -1, top = INT32_MAX, bottom = -1;
  bool empty() const { return right < 0; }
};

Box added(const Ink& with, const Ink& without)
{
  Box b;
  if (with.w != without.w || with.h != without.h) return b;
  for (int y = 0; y < with.h; y++)
    for (int x = 0; x < with.w; x++)
      if (with.at(x, y) && !without.at(x, y)) {
        b.left = std::min(b.left, x);
        b.right = std::max(b.right, x);
        b.top = std::min(b.top, y);
        b.bottom = std::max(b.bottom, y);
      }
  return b;
}

// The stem of `base` beside `mark`: its leftmost ink on the mark's rows
// (marks sit above the x-height, where ป ฝ ฟ ฬ have only the stem) and
// the width of the ink there. left is INT32_MAX when the mark is all
// above the stem.
struct Stem {
  int left = INT32_MAX, width = 0;
};

Stem stemBeside(const Ink& base, const Box& mark)
{
  Stem s;
  for (int y = mark.top; y <= mark.bottom; y++)
    for (int x = 0; x < base.w && x < s.left; x++) {
      if (!base.at(x, y)) continue;
      s.left = x;
      s.width = 0;
      while (x + s.width < base.w && base.at(x + s.width, y)) s.width++;
      break;
    }
  return s;
}

// The columns a mark keeps clear of the stem: half the stem's width, as
// thai_text.cpp places it, at least one.
int clearOf(const Stem& s) { return std::max(1, s.width / 2); }

struct NamedFont {
  std::string name;
  const lv_font_t* font;
};

// The fonts that draw Thai (XXL and LXL are digits only).
std::vector<NamedFont> thaiFonts()
{
  std::vector<NamedFont> all;
  for (unsigned i = 0; i < FONTS_COUNT; i++) {
    const lv_font_t* f = getFont(i << 8u);
    lv_font_glyph_dsc_t g;
    if (lv_font_get_glyph_dsc(f, &g, 0x0E1B, 0))
      all.push_back({"font " + std::to_string(i), f});
  }
  return all;
}

// The language of the build's UI, to go back to after the test.
int currentLanguage()
{
  for (int i = 0; i < LANG_COUNT; i++)
    if (langStrings[i] == currentLangStrings) return i;
  return LANG_EN;
}

class ThaiMarks : public ::testing::Test
{
 protected:
  int previous = LANG_EN;

  void SetUp() override
  {
    previous = currentLanguage();
    currentLangStrings = langStrings[LANG_TH];
    setLanguageFont(LANG_TH);
  }
  void TearDown() override
  {
    currentLangStrings = langStrings[previous];
    setLanguageFont(previous);
  }
};

// The tall consonants with each mark over them that the UI strings have
// (ปิด, เปิด, ฟัง, ป้าย, ฬ in กีฬา...), and the stacked vowel + tone.
const char* const TallBases[] = {"ป", "ฝ", "ฟ", "ฬ"};
const char* const Marks[] = {"ิ", "ี", "ั", "ื", "็", "่", "้", "๊", "์"};

}  // namespace

// Every text font of the Thai UI has the Thai letters.
TEST_F(ThaiMarks, FontsHaveThai)
{
  EXPECT_EQ(thaiFonts().size(), (size_t)FONT_XL_INDEX + 1);
}

// A mark over ป ฝ ฟ ฬ sits left of the stem, half a stroke clear: not
// on it (ปิด, เปิด in the large fonts).
TEST_F(ThaiMarks, ClearTheTallStem)
{
  for (const auto& nf : thaiFonts()) {
    for (const char* base : TallBases) {
      Ink plain = draw(nf.font, base);
      for (const char* mark : Marks) {
        std::string text = std::string(base) + mark;
        Box m = added(draw(nf.font, text.c_str()), plain);
        EXPECT_FALSE(m.empty()) << nf.name << " " << text;
        if (m.empty()) continue;
        Stem stem = stemBeside(plain, m);
        if (stem.left == INT32_MAX) continue;  // all above the stem: clear
        EXPECT_GE(stem.left - m.right - 1, clearOf(stem))
            << nf.name << " " << text << ": mark ends at " << m.right
            << ", stem from " << stem.left << " (" << stem.width << " wide)";
      }
    }
  }
}

// A tone mark over an upper vowel goes above it, over a tall consonant
// too (ปั้, ฟื้น, ฝั่ง): the two never touch, and both clear the stem.
TEST_F(ThaiMarks, StackedMarksDoNotTouch)
{
  for (const auto& nf : thaiFonts()) {
    for (const char* cluster : {"ปั้", "ฟื้", "ฝั่", "ปี่", "ที่", "นื้"}) {
      std::string s(cluster);
      // The cluster is three UTF-8 letters of three bytes each.
      Ink base = draw(nf.font, s.substr(0, 3).c_str());
      Ink vowel = draw(nf.font, s.substr(0, 6).c_str());
      Box v = added(vowel, base);
      Box t = added(draw(nf.font, cluster), vowel);
      EXPECT_FALSE(v.empty() || t.empty()) << nf.name << " " << cluster;
      if (v.empty() || t.empty()) continue;
      EXPECT_LT(t.bottom, v.top) << nf.name << " " << cluster;
      Stem stem = stemBeside(base, t);
      if (stem.left != INT32_MAX)
        EXPECT_GE(stem.left - t.right - 1, clearOf(stem))
            << nf.name << " " << cluster;
    }
  }
}

// Under ญ ฐ a lower vowel takes the place of their tail, which goes, as
// Thai type drops it (lower vowels under ฎ ฏ: see thai_text.h).
TEST_F(ThaiMarks, LowerVowelDropsTheTail)
{
  for (const auto& nf : thaiFonts()) {
    for (uint32_t base : {0x0E0Du, 0x0E10u}) {
      lv_font_glyph_dsc_t g;
      ASSERT_TRUE(lv_font_get_glyph_dsc(nf.font, &g, base, 0x0E38));
      EXPECT_GE(g.ofs_y, 0) << nf.name << " U+" << std::hex << base;
      // Asked again to draw it, without the next letter: the same.
      ASSERT_TRUE(lv_font_get_glyph_dsc(nf.font, &g, base, 0));
      EXPECT_GE(g.ofs_y, 0) << nf.name << " U+" << std::hex << base;
      // After another letter (ก), before sara aa: the tail is there.
      ASSERT_TRUE(lv_font_get_glyph_dsc(nf.font, &g, 0x0E01, base));
      ASSERT_TRUE(lv_font_get_glyph_dsc(nf.font, &g, base, 0x0E32));
      EXPECT_LT(g.ofs_y, 0) << nf.name << " U+" << std::hex << base;
    }
  }
}

#endif  // COLORLCD && ALL_LANGS
