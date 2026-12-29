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

#include "thai_text.h"

namespace {

constexpr uint32_t SaraAm = 0x0E33;

bool upperVowel(uint32_t c)
{
  // mai han-akat, sara i, ii, ue, uee, maitaikhu, nikhahit
  return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E37) || c == 0x0E47 ||
         c == 0x0E4D;
}

// sara u, sara uu, phinthu
bool lowerVowel(uint32_t c) { return c >= 0x0E38 && c <= 0x0E3A; }

// mai ek, tho, tri, chattawa, thanthakhat
bool toneMark(uint32_t c) { return c >= 0x0E48 && c <= 0x0E4C; }

// po pla, fo fa, fo fan, lo chula: a stem up the right side
bool tallConsonant(uint32_t c)
{
  return c == 0x0E1B || c == 0x0E1D || c == 0x0E1F || c == 0x0E2C;
}

// yo ying, tho than: Thai type drops their tail under a lower vowel
bool tailDropped(uint32_t c) { return c == 0x0E0D || c == 0x0E10; }

// A pixel is ink from a quarter of full opacity: the fainter anti-aliased
// fringe reads as background next to the stroke.
constexpr unsigned InkPercent = 25;

// Without a plain bitmap to measure: about the stem's width, 0.18 of the
// line, as measured on Noto Sans Thai.
lv_coord_t estimatedStemShift(const lv_font_t* f)
{
  return (f->line_height * 18 + 50) / 100;
}

// The letters before the one being asked for, and the answer given for it
// (LVGL asks twice per glyph: the second time, to draw, without the next
// letter, so the answer is kept rather than worked out again).
struct History {
  const lv_font_t* font = nullptr;
  uint32_t cur = 0, prev = 0, pprev = 0;
  lv_coord_t dx = 0, dy = 0;
  lv_coord_t crop = 0;  // rows taken off the bottom (a dropped tail)
} h;

void apply(lv_font_glyph_dsc_t* g)
{
  g->ofs_x += h.dx;
  g->ofs_y += h.dy;
  g->box_h -= h.crop;
  g->ofs_y += h.crop;  // the top stays where it was
}

lv_coord_t top(const lv_font_t* f, uint32_t c)
{
  lv_font_glyph_dsc_t g;
  if (!lv_font_get_glyph_dsc_fmt_txt(f, &g, c, 0)) return 0;
  return g.ofs_y + g.box_h;
}

// The glyph's bitmap, when it is stored plain (lv_font_conv --no-compress)
// at a depth whose pixels never straddle a byte; else nullptr.
const uint8_t* plainBitmap(const lv_font_t* f, uint32_t c,
                           const lv_font_glyph_dsc_t& g)
{
  auto dsc = (const lv_font_fmt_txt_dsc_t*)f->dsc;
  if (!dsc || dsc->bitmap_format != LV_FONT_FMT_TXT_PLAIN) return nullptr;
  if (g.bpp != 1 && g.bpp != 2 && g.bpp != 4 && g.bpp != 8) return nullptr;
  return lv_font_get_bitmap_fmt_txt(f, c);
}

// Whether pixel (x, y) of a plain bitmap (rows from the top, packed
// without padding, first pixel in the high bits) is ink.
bool ink(const uint8_t* map, uint8_t bpp, uint16_t w, int x, int y)
{
  uint32_t bit = ((uint32_t)y * w + x) * bpp;
  unsigned full = (1u << bpp) - 1;
  unsigned level = (map[bit >> 3] >> (8 - bpp - (bit & 7))) & full;
  return level * 100 >= full * InkPercent;
}

// The stem of a tall consonant beside a mark: where its ink starts, from
// the pen after the consonant (where the mark is drawn), and how wide it is.
struct Stem {
  lv_coord_t left = 0, width = 0;
};

// The stem of `base` on its rows at or above height `y` (pixels over the
// baseline: the mark's bottom), measured on the bitmap; false when it has
// no ink there or cannot be measured.
bool stemFrom(const lv_font_t* f, uint32_t base, lv_coord_t y, Stem& stem)
{
  lv_font_glyph_dsc_t g;
  if (!lv_font_get_glyph_dsc_fmt_txt(f, &g, base, 0)) return false;
  const uint8_t* map = plainBitmap(f, base, g);
  if (!map) return false;
  int rows = g.ofs_y + g.box_h - y;
  if (rows > g.box_h) rows = g.box_h;
  int first = g.box_w, run = 0;
  for (int r = 0; r < rows; r++) {
    for (int x = 0; x < first; x++) {
      if (!ink(map, g.bpp, g.box_w, x, r)) continue;
      first = x;
      run = 0;
      while (x + run < g.box_w && ink(map, g.bpp, g.box_w, x + run, r)) run++;
      break;
    }
  }
  if (first == g.box_w) return false;
  stem.left = g.ofs_x + first - g.adv_w;
  stem.width = run;
  return true;
}

// How far a mark over a tall consonant moves left: its right edge clear of
// the stem by half the stem's width (at least a pixel). Shaping engines
// leave a pixel or two, which beside a 46 px stem still reads as one shape
// (ปิด in the large fonts); half a stroke reads apart at every size.
lv_coord_t offStem(const lv_font_t* f, uint32_t base,
                   const lv_font_glyph_dsc_t& mark)
{
  Stem stem;
  if (!stemFrom(f, base, mark.ofs_y, stem)) {
    // No ink beside the mark (or none measurable): the estimate.
    return -estimatedStemShift(f);
  }
  lv_coord_t gap = (stem.width + 1) / 2;
  if (gap < 1) gap = 1;
  lv_coord_t dx = stem.left - gap - (mark.ofs_x + mark.box_w);
  return dx < 0 ? dx : 0;
}

// Rows of ญ ฐ below the baseline, dropped over a lower vowel (only a plain
// bitmap can be cut: its rows run from the top).
lv_coord_t tailRows(const lv_font_t* f, uint32_t letter,
                    const lv_font_glyph_dsc_t& g)
{
  if (g.ofs_y >= 0 || !plainBitmap(f, letter, g)) return 0;
  return -g.ofs_y < g.box_h ? -g.ofs_y : 0;
}

void placeMark(const lv_font_t* f, const lv_font_glyph_dsc_t& g,
               uint32_t letter, uint32_t next)
{
  // The consonant under the mark: before an upper or lower vowel if any.
  uint32_t base = h.prev;
  if (toneMark(letter) && (upperVowel(h.prev) || lowerVowel(h.prev)))
    base = h.pprev;

  if (toneMark(letter)) {
    lv_coord_t above = -1;
    if (upperVowel(h.prev))
      above = top(f, h.prev);
    else if (next == SaraAm)
      above = top(f, SaraAm);  // its nikhahit
    if (above >= 0 && g.ofs_y < above + 1) h.dy = above + 1 - g.ofs_y;
  }
  if ((toneMark(letter) || upperVowel(letter)) && tallConsonant(base))
    h.dx = offStem(f, base, g);
}

bool thaiGlyph(const lv_font_t* f, lv_font_glyph_dsc_t* g, uint32_t letter,
               uint32_t next)
{
  bool found = lv_font_get_glyph_dsc_fmt_txt(f, g, letter, next);
  if (letter == h.cur && f == h.font) {
    // The same glyph again (to draw it): the same place.
    if (found) apply(g);
    return found;
  }
  h.pprev = h.prev;
  h.prev = h.cur;
  h.cur = letter;
  h.font = f;
  h.dx = h.dy = h.crop = 0;
  if (!found) return false;

  if (toneMark(letter) || upperVowel(letter) || lowerVowel(letter))
    placeMark(f, *g, letter, next);
  else if (tailDropped(letter) && lowerVowel(next))
    h.crop = tailRows(f, letter, *g);
  apply(g);
  return true;
}

}  // namespace

void thaiMarks(lv_font_t* font)
{
  if (font && font->get_glyph_dsc == lv_font_get_glyph_dsc_fmt_txt)
    font->get_glyph_dsc = thaiGlyph;
}
