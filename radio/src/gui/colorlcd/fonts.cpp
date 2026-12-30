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

#include <stdio.h>
#include <stdlib.h>
#if !defined(SIMU)
#include <unistd.h>
#endif

#include "fonts.h"

#include "font_codec.h"
#include "hal/watchdog_driver.h"
#include "lz4/lz4.h"
#include "packed_fonts.h"
#include "translations/tts/tts.h"

#if !defined(BOOT)

extern "C" {

// All languages use the same font for LXL & XXL size
extern const etxPackedFont lv_font_en_bold_LXL;
extern const etxPackedFont lv_font_en_bold_XXL;

} // extern "C"

struct etxLvglFont {
  const etxPackedFont* packedFont;
  lv_font_t*        lvglFont;
  bool              loaded;
};

static bool fontAllocFailed = false;

/*
  Unpacked font, stored in SDRAM.

  Followed in memory by:
    - unpacked tables (glyph descriptors, character maps & kerning)
    - unpacked glyph bitmaps
*/
struct etxUnpackedFont {
  lv_font_t font;  // must be first: LVGL callbacks get a pointer to it
  lv_font_fmt_txt_dsc_t dsc;
  lv_font_fmt_txt_glyph_cache_t cache;
  lv_font_fmt_txt_kern_classes_t kernClasses;
  const etxPackedFont* packedFont;
  lv_font_fmt_txt_cmap_t cmaps[];
};

// Buffer size needed for an unpacked font
static int getBufferSize(const etxPackedFont* packedFont)
{
  int size = sizeof(etxUnpackedFont) +
             packedFont->cmap_num * sizeof(lv_font_fmt_txt_cmap_t) +
             packedFont->tables_size + packedFont->bitmap_size;
  return (size + 15) & ~15;
}

static uint8_t* allocFontBuffer(int size)
{
#if defined(SIMU)
  return (uint8_t*)malloc(size);
#else
  void* b = sbrk(size);
  return (b == (void*)-1) ? nullptr : (uint8_t*)b;
#endif
}

#if !defined(ALL_LANGS)

extern "C" {

#define FONT_TABLE(x)                                   \
  extern const lv_font_t lv_font_##x##_STD;             \
  extern const etxPackedFont lv_font_##x##_bold_STD;    \
  extern const etxPackedFont lv_font_##x##_XXS;         \
  extern const etxPackedFont lv_font_##x##_XS;          \
  extern const etxPackedFont lv_font_##x##_L;           \
  extern const etxPackedFont lv_font_##x##_bold_XL;     \
  static etxLvglFont fontTable[FONTS_COUNT] = { \
      { nullptr,       (lv_font_t*)&lv_font_##x##_STD,  true },   /* FONT_STD_INDEX */ \
      { &lv_font_##x##_bold_STD,    nullptr,            false },  /* FONT_BOLD_INDEX */ \
      { &lv_font_##x##_XXS,         nullptr,            false },  /* FONT_XXS_INDEX */ \
      { &lv_font_##x##_XS,          nullptr,            false },  /* FONT_XS_INDEX */ \
      { &lv_font_##x##_L,           nullptr,            false },  /* FONT_L_INDEX */ \
      { &lv_font_##x##_bold_XL,     nullptr,            false },  /* FONT_XL_INDEX */ \
      { &lv_font_en_bold_XXL,       nullptr,            false },  /* FONT_XXL_INDEX */ \
      { &lv_font_en_bold_LXL,       nullptr,            false },  /* FONT_LXL_INDEX */ \
  };

#if defined(TRANSLATIONS_CN)
FONT_TABLE(cn)
#define ENABLE_FALLBACK
#elif defined(TRANSLATIONS_TW)
FONT_TABLE(tw)
#define ENABLE_FALLBACK
#elif defined(TRANSLATIONS_JP)
FONT_TABLE(jp)
#define ENABLE_FALLBACK
#elif defined(TRANSLATIONS_KO)
FONT_TABLE(ko)
#define ENABLE_FALLBACK
#elif defined(TRANSLATIONS_AR)
FONT_TABLE(ar)
#define ENABLE_FALLBACK
#elif defined(TRANSLATIONS_HE)
FONT_TABLE(he)
#define ENABLE_FALLBACK
#elif defined(TRANSLATIONS_RU)
FONT_TABLE(ru)
#define ENABLE_FALLBACK
#elif defined(TRANSLATIONS_UA)
FONT_TABLE(ua)
#define ENABLE_FALLBACK
#else
FONT_TABLE(en)
#endif

#if defined(ENABLE_FALLBACK)
// Fallback fonts - language fonts only contain language specific characters
extern const lv_font_t lv_font_en_STD;
extern const etxPackedFont lv_font_en_bold_STD;
extern const etxPackedFont lv_font_en_XXS;
extern const etxPackedFont lv_font_en_XS;
extern const etxPackedFont lv_font_en_L;
extern const etxPackedFont lv_font_en_bold_XL;
static etxLvglFont en_fontTable[FONTS_COUNT] = {
  { nullptr,     (lv_font_t*)&lv_font_en_STD, true },   /* FONT_STD_INDEX */
  { &lv_font_en_bold_STD,    nullptr,         false },  /* FONT_BOLD_INDEX */
  { &lv_font_en_XXS,         nullptr,         false },  /* FONT_XXS_INDEX */
  { &lv_font_en_XS,          nullptr,         false },  /* FONT_XS_INDEX */
  { &lv_font_en_L,           nullptr,         false },  /* FONT_L_INDEX */
  { &lv_font_en_bold_XL,     nullptr,         false },  /* FONT_XL_INDEX */
  { nullptr,                 nullptr,         true },   /* FONT_XXL_INDEX */
  { nullptr,                 nullptr,         true },   /* FONT_LXL_INDEX */
};
#endif

} // extern "C"

int getSize(etxLvglFont* fonts)
{
  int sz = 0;
  for (int i = FONT_STD_INDEX; i < FONTS_COUNT; i += 1) {
    if (fonts[i].packedFont) {
      sz += getBufferSize(fonts[i].packedFont);
    }
  }
  return sz;
}

uint8_t* allocBuf(etxLvglFont* fonts, uint8_t* b)
{
  for (int i = FONT_STD_INDEX; i < FONTS_COUNT; i += 1) {
    if (fonts[i].packedFont) {
      fonts[i].lvglFont = (lv_font_t*)b;
      b += getBufferSize(fonts[i].packedFont);
    }
  }
  return b;
}

void forceStd(etxLvglFont* fonts)
{
  for (int i = FONT_STD_INDEX; i < FONTS_COUNT; i += 1) {
    if (fonts[i].packedFont) {
      fonts[i].lvglFont = fonts[FONT_STD_INDEX].lvglFont;
      fonts[i].loaded = true;
    }
  }
}

void initFontBuffers()
{
  if (fontTable[FONT_BOLD_INDEX].lvglFont || fontAllocFailed) return;

  // Calc max size needed for all packed fonts
  int sz = 0;
#if defined(ENABLE_FALLBACK)
  sz += getSize(en_fontTable);
#endif
  sz += getSize(fontTable);

  // Allocate buffer and assign to fonts
  uint8_t* b = allocFontBuffer(sz);
  if (b) {
#if defined(ENABLE_FALLBACK)
    b = allocBuf(en_fontTable, b);
#endif
    b = allocBuf(fontTable, b);
  } else {
    // Force all fonts to use STD size
    fontAllocFailed = true;
#if defined(ENABLE_FALLBACK)
    forceStd(en_fontTable);
#endif
    forceStd(fontTable);
  }
}

#else

extern "C" {

#define ENABLE_FALLBACK

#define FONT_TABLE(x)                                 \
  extern const lv_font_t lv_font_##x##_STD;           \
  extern const etxPackedFont lv_font_##x##_bold_STD;  \
  extern const etxPackedFont lv_font_##x##_XXS;       \
  extern const etxPackedFont lv_font_##x##_XS;        \
  extern const etxPackedFont lv_font_##x##_L;         \
  extern const etxPackedFont lv_font_##x##_bold_XL;   \
  static etxLvglFont x##_fontTable[FONTS_COUNT] = { \
      { nullptr,       (lv_font_t*)&lv_font_##x##_STD,  true },   /* FONT_STD_INDEX */ \
      { &lv_font_##x##_bold_STD,    nullptr,            false },  /* FONT_BOLD_INDEX */ \
      { &lv_font_##x##_XXS,         nullptr,            false },  /* FONT_XXS_INDEX */ \
      { &lv_font_##x##_XS,          nullptr,            false },  /* FONT_XS_INDEX */ \
      { &lv_font_##x##_L,           nullptr,            false },  /* FONT_L_INDEX */ \
      { &lv_font_##x##_bold_XL,     nullptr,            false },  /* FONT_XL_INDEX */ \
      { &lv_font_en_bold_XXL,       nullptr,            false },  /* FONT_XXL_INDEX */ \
      { &lv_font_en_bold_LXL,       nullptr,            false },  /* FONT_LXL_INDEX */ \
  };

FONT_TABLE(en);
FONT_TABLE(ar);
FONT_TABLE(cn);
FONT_TABLE(tw);
FONT_TABLE(jp);
FONT_TABLE(ko);
FONT_TABLE(he);
FONT_TABLE(ru);
FONT_TABLE(ua);

} // extern "C"

// Must match RadioLanguage order
etxLvglFont* etxFonts[] = {
  ar_fontTable,   // AR
  cn_fontTable,   // CN
  en_fontTable,
  en_fontTable,
  en_fontTable,
  en_fontTable,
  en_fontTable,
  en_fontTable,
  en_fontTable,
  he_fontTable,   // HE
  en_fontTable,
  en_fontTable,
  jp_fontTable,   // JP
  ko_fontTable,   // KO
  en_fontTable,
  en_fontTable,
  en_fontTable,
  ru_fontTable,   // RU
  en_fontTable,
  en_fontTable,
  tw_fontTable,   // TW
  ua_fontTable,   // UA
};
static_assert(sizeof(etxFonts) / sizeof(etxFonts[0]) == LANG_COUNT,
              "etxFonts[] must have one entry per RadioLanguage");

etxLvglFont* fontTable = en_fontTable;

extern void setAllFonts();

void setLanguageFont(int idx)
{
  if (fontAllocFailed) return;

  if (fontTable != etxFonts[idx]) {
    fontTable = etxFonts[idx];
    if (fontTable != en_fontTable) {
      // Force fonts to be unpacked again.
      for (int i = FONT_STD_INDEX; i < FONTS_COUNT; i += 1) {
        if ((fontTable[i].packedFont != nullptr) && (i != FONT_XXL_INDEX)) {
          fontTable[i].loaded = false;
        }
      }
    }
    setAllFonts();
  }
}

uint32_t getMaxFontSize(int fontIdx)
{
  uint32_t max = 0;
  for (int l = 0; l < LANG_COUNT; l += 1) {
    if (etxFonts[l] != en_fontTable) {
      uint32_t size = getBufferSize(etxFonts[l][fontIdx].packedFont);
      if (size > max) max = size;
    }
  }
  return max;
}

void initFontBuffers()
{
  if (en_fontTable[FONT_BOLD_INDEX].lvglFont || fontAllocFailed) return;

  // Calc max size needed for all packed fonts
  int sz = 0;
  for (int i = FONT_STD_INDEX; i < FONTS_COUNT; i += 1) {
    if (en_fontTable[i].packedFont) {
      // EN data
      sz += getBufferSize(en_fontTable[i].packedFont);
      // Shared buf for other languages
      sz += getMaxFontSize(i);
    }
  }

  // Allocate buffer and assign to fonts
  uint8_t* b = allocFontBuffer(sz);
  if (b) {
    for (int i = FONT_STD_INDEX; i < FONTS_COUNT; i += 1) {
      if (en_fontTable[i].packedFont) {
        // EN data
        en_fontTable[i].lvglFont = (lv_font_t*)b;
        b += getBufferSize(en_fontTable[i].packedFont);
        // All languages except EN use the same buffer for the uncompressed data (only one active)
        ar_fontTable[i].lvglFont = (lv_font_t*)b;
        cn_fontTable[i].lvglFont = (lv_font_t*)b;
        tw_fontTable[i].lvglFont = (lv_font_t*)b;
        jp_fontTable[i].lvglFont = (lv_font_t*)b;
        ko_fontTable[i].lvglFont = (lv_font_t*)b;
        he_fontTable[i].lvglFont = (lv_font_t*)b;
        ru_fontTable[i].lvglFont = (lv_font_t*)b;
        ua_fontTable[i].lvglFont = (lv_font_t*)b;
        b += getMaxFontSize(i);
      }
    }
  } else {
    // Force all fonts to use STD size
    fontAllocFailed = true;
    for (int i = FONT_STD_INDEX; i < FONTS_COUNT; i += 1) {
      for (int l = 0; l < LANG_COUNT; l += 1) {
        if (etxFonts[l][i].lvglFont == nullptr) {
          etxFonts[l][i].lvglFont = etxFonts[l][FONT_STD_INDEX].lvglFont;
          etxFonts[l][i].loaded = true;
        }
      }
    }
  }
}

#endif

/*
  Unpacking is done in 3 steps, as the glyphs are slow to decode, and quite a
  few fonts are never used, or only for characters found in the fallback font:

    1. loadFont():      font metrics, when the font is selected
    2. unpackTables():  glyph descriptors & character maps, when the first
                        character is looked up
    3. unpackBitmaps(): glyph bitmaps, when the first glyph is drawn

  LVGL, and thus all of this, is only used from the UI task.
*/

static uint8_t* getUnpackedTables(etxUnpackedFont* unpacked)
{
  return (uint8_t*)&unpacked->cmaps[unpacked->packedFont->cmap_num];
}

// Slow enough to be worth optimizing for speed
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O2")))
#endif
static void unpackBitmaps(etxUnpackedFont* unpacked)
{
  const etxPackedFont* packedFont = unpacked->packedFont;
  uint8_t* bitmaps = getUnpackedTables(unpacked) + packedFont->tables_size;

  static FontCodecModel model;
  fontCodecInitModel(&model);

  FontCodecDecoder decoder;
  fontCodecInitDecoder(&decoder, packedFont->bitmaps);

  const lv_font_fmt_txt_glyph_dsc_t* glyph = unpacked->dsc.glyph_dsc;
  for (int i = 0; i < packedFont->glyph_cnt; i += 1, glyph += 1) {
    fontCodecDecodeGlyph(&decoder, &model, &bitmaps[glyph->bitmap_index],
                         glyph->box_w, glyph->box_h);

    // This may take a few 100 ms, possibly with the mixer task being paused
    WDG_RESET();
  }

  unpacked->dsc.glyph_bitmap = bitmaps;
}

static void unpackTables(etxUnpackedFont* unpacked)
{
  const etxPackedFont* packedFont = unpacked->packedFont;
  uint8_t* tables = getUnpackedTables(unpacked);

  LZ4_decompress_safe((const char*)packedFont->tables, (char*)tables,
                      packedFont->packed_tables_size, packedFont->tables_size);

  // Rebuild the lv_font_fmt_txt_dsc_t structure
  lv_font_fmt_txt_dsc_t* dsc = &unpacked->dsc;
  dsc->glyph_dsc = (lv_font_fmt_txt_glyph_dsc_t*)tables;
  dsc->cmaps = unpacked->cmaps;
  dsc->kern_scale = packedFont->kern_scale;
  dsc->cmap_num = packedFont->cmap_num;
  dsc->bpp = packedFont->bpp;
  dsc->kern_classes = packedFont->kern_classes;
  dsc->bitmap_format = packedFont->bitmap_format;
  dsc->cache = &unpacked->cache;

  // Rebuild the lv_font_fmt_txt_kern_classes_t structure (optional)
  if (packedFont->kern_classes) {
    lv_font_fmt_txt_kern_classes_t* kern = &unpacked->kernClasses;
    kern->class_pair_values = (int8_t*)&tables[packedFont->class_pair_values];
    kern->left_class_mapping = &tables[packedFont->left_class_mapping];
    kern->right_class_mapping = &tables[packedFont->right_class_mapping];
    kern->left_class_cnt = packedFont->left_class_cnt;
    kern->right_class_cnt = packedFont->right_class_cnt;
    dsc->kern_dsc = kern;
  }

  // Rebuild the lv_font_fmt_txt_cmap_t structure array
  for (int i = 0; i < packedFont->cmap_num; i += 1) {
    const etxFontCmap* src = &packedFont->cmaps[i];
    lv_font_fmt_txt_cmap_t* cmap = &unpacked->cmaps[i];
    if (src->unicode_list)
      cmap->unicode_list = (uint16_t*)&tables[src->unicode_list];
    if (src->glyph_id_ofs_list)
      cmap->glyph_id_ofs_list = &tables[src->glyph_id_ofs_list];
    cmap->range_start = src->range_start;
    cmap->range_length = src->range_length;
    cmap->glyph_id_start = src->glyph_id_start;
    cmap->list_length = src->list_length;
    cmap->type = src->type;
  }
}

// LVGL callbacks used until the font is unpacked: they replace themselves with
// the standard ones on first use

static const uint8_t* unpackAndGetBitmap(const lv_font_t* font,
                                         uint32_t letter)
{
  unpackBitmaps((etxUnpackedFont*)font);
  ((lv_font_t*)font)->get_glyph_bitmap = lv_font_get_bitmap_fmt_txt;
  return lv_font_get_bitmap_fmt_txt(font, letter);
}

static bool unpackAndGetGlyphDsc(const lv_font_t* font,
                                 lv_font_glyph_dsc_t* dsc_out, uint32_t letter,
                                 uint32_t letter_next)
{
  unpackTables((etxUnpackedFont*)font);
  ((lv_font_t*)font)->get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt;
  return lv_font_get_glyph_dsc_fmt_txt(font, dsc_out, letter, letter_next);
}

/*
  Prepare a packed font to be used by LVGL.
*/
void loadFont(int idx, etxLvglFont* fonts)
{
  // Check if already loaded
  if (fonts[idx].loaded) return;

  // Init SDRAM buffer
  initFontBuffers();

  // The STD font is used instead if the allocation failed
  if (fonts[idx].loaded) return;

  const etxPackedFont* packedFont = fonts[idx].packedFont;
  etxUnpackedFont* unpacked = (etxUnpackedFont*)fonts[idx].lvglFont;
  memset(unpacked, 0,
         sizeof(etxUnpackedFont) +
             packedFont->cmap_num * sizeof(lv_font_fmt_txt_cmap_t));
  unpacked->packedFont = packedFont;

  lv_font_t* lvglFont = &unpacked->font;
  lvglFont->get_glyph_dsc = unpackAndGetGlyphDsc;
  lvglFont->get_glyph_bitmap = unpackAndGetBitmap;
  lvglFont->dsc = &unpacked->dsc;
  lvglFont->line_height = packedFont->line_height;
  lvglFont->base_line = packedFont->base_line;
  lvglFont->subpx = packedFont->subpx;
  lvglFont->underline_position = packedFont->underline_position;
  lvglFont->underline_thickness = packedFont->underline_thickness;

#if defined(ENABLE_FALLBACK)
  if (packedFont != en_fontTable[idx].packedFont) {
    loadFont(idx, en_fontTable);
    lvglFont->fallback = en_fontTable[idx].lvglFont;
  }
#endif

  if (idx == FONT_BOLD_INDEX && packedFont == &lv_font_en_bold_STD) {
    // EN BOLD font falls back to EN STD for missing chars
    lvglFont->fallback = fonts[FONT_STD_INDEX].lvglFont;
  }

  // Set LVGL font loaded flag
  fonts[idx].loaded = true;
}

#endif  // BOOT

// used to set the line height to the line heights used in Edgetx < 2.7 and
// OpenTX
static const int8_t FontHeightCorrection[FONTS_COUNT] = {
    -2,  // ST
    -2,  // BOLD
    -2,  // XXS
    -2,  // XS
    -3,  // L
    -5,  // XL
    -2,  // XXL
    -2,  // LXL
};

const lv_font_t* getFont(LcdFlags flags)
{
#if defined(BOOT)
  return LV_FONT_DEFAULT;
#else
  auto fontIndex = FONT_INDEX(flags);
  if (fontIndex >= FONTS_COUNT) return fontTable[FONT_STD_INDEX].lvglFont;
  loadFont(fontIndex, fontTable);
  return fontTable[fontIndex].lvglFont;
#endif
}

uint8_t getFontHeight(LcdFlags flags)
{
  auto font = getFont(flags);
  return lv_font_get_line_height(font);
}

uint8_t getFontHeightCondensed(LcdFlags flags)
{
  return getFontHeight(flags) + FontHeightCorrection[FONT_INDEX(flags)];
}

int getTextWidth(const char* s, int len, LcdFlags flags)
{
  auto font = getFont(flags);
  lv_coord_t letter_space = 0;
  if (!len) len = strlen(s);
  return lv_txt_get_width(s, len, font, letter_space, LV_TEXT_FLAG_EXPAND);
}
