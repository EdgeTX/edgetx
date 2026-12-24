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

#include <lvgl/lvgl.h>

// Thai marks on LVGL fonts made by lv_font_conv.
//
// LVGL 8 has no text shaping: it draws each Thai mark where the font's
// default places it. A tone mark after an upper vowel (ที่) then lands on
// the vowel, and marks over the tall consonants ป ฝ ฟ ฬ hit the stem.
// thaiMarks() wraps a Thai font's get_glyph_dsc so the position follows
// the letters around it, as shaping would:
// - a tone mark (or thanthakhat) over an upper vowel, or before sara am
//   (น้ำ), goes up above it;
// - an upper vowel or tone mark over ป ฝ ฟ ฬ moves left, off the stem:
//   its right edge clear of the stem's ink by half the stem's width,
//   measured on the glyph bitmaps, so it holds at every size and weight;
// - ญ ฐ drop their tail over a lower vowel, as Thai type does.
// (A lower vowel under ฎ ฏ stays on their tail: shaping would move it
// down, but the fonts' line has no room below it, and the label would cut
// it. No UI string has one.)
// The text itself is not changed; nothing is allocated.
//
// LVGL asks for each glyph left to right, once with the next letter and
// again, to draw it, with none; the wrapper remembers the letters before
// (one UI task: no locking).
void thaiMarks(lv_font_t* font);
