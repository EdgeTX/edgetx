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

/*
    Tool to convert an LVGL font (in 'lvgl' format) to a packed format that can
    be unpacked and reconstituted at runtime.

    The font to be packed must be in the file 'lv_font.inc'.

    Usage:
        Create the lv_font.inc file using the lv_font_conv program
        Compile this program with GCC
        Run this program with the font name as the first argument

    Designed to be used by the make_fonts.sh tool, not run standalone.

    Overview:
        The font to be packed is read from the structures in the lv_font.inc
        file. Including and compiling with this files saves the effort of
        writing a parser for the 'lvgl' font data. The tables (glyph
        descriptors, character maps & kerning) are collected into a byte array
        and then LZ4 compressed. The glyph bitmaps are encoded separately (see
        font_codec.h). The remaining data, and offsets needed to rebuild the
        LVGL font structures are collected into custom structures (see
        packed_fonts.h). Everything is then written back out to the argv[1].c
        file to be compiled into the EdgeTx firmware.

    Note:
        This is dependant on the LVGL font structure formats. If the LVGL
        version is changed re-check that the font structure are still
        compatible.
*/

#include <stdio.h>
#include <stdlib.h>

#include <vector>

#define __IRAM
#define LV_SKIP_DEFINES 1
#include "../../gui/colorlcd/lv_conf.h"
#define LV_CONF_SKIP 1
#include "../../gui/colorlcd/font_codec.h"
#include "../../gui/colorlcd/packed_fonts.h"
#include "lv_font.inc"
#include "lz4/lz4hc.h"

// Need this to allow lvgl to compile.
bool lv_font_get_glyph_dsc_fmt_txt(const lv_font_t* font,
                                   lv_font_glyph_dsc_t* dsc_out,
                                   uint32_t unicode_letter,
                                   uint32_t unicode_letter_next)
{
  return true;
}

// Need this to allow lvgl to compile.
const uint8_t* lv_font_get_bitmap_fmt_txt(const lv_font_t* font,
                                          uint32_t letter)
{
  return nullptr;
}

static void check(bool condition, const char* message)
{
  if (!condition) {
    fprintf(stderr, "ERROR: %s\n", message);
    exit(1);
  }
}

// Range encoder matching the decoder in font_codec.h
class FontCodecEncoder
{
 public:
  void encodePixel(uint16_t* probs, uint32_t pixel)
  {
    encodeBit(&probs[0], pixel != 0);
    if (pixel == 0) return;

    encodeBit(&probs[FONT_CODEC_PROB_SOLID], pixel == FONT_CODEC_SOLID);
    if (pixel == FONT_CODEC_SOLID) return;

    uint32_t node = 1;
    for (int i = FONT_CODEC_BPP - 1; i >= 0; i -= 1) {
      uint32_t bit = (pixel >> i) & 1;
      encodeBit(&probs[node], bit);
      node = (node << 1) | bit;
    }
  }

  const std::vector<uint8_t>& finish()
  {
    for (int i = 0; i < 5; i += 1) shiftLow();
    return out;
  }

 private:
  std::vector<uint8_t> out;
  uint64_t low = 0;
  uint32_t range = 0xFFFFFFFF;
  uint8_t cache = 0;
  uint32_t pending = 1;

  void encodeBit(uint16_t* prob, uint32_t bit)
  {
    uint32_t p = *prob;
    uint32_t bound = (range >> FONT_CODEC_PROB_BITS) * p;

    if (bit) {
      low += bound;
      range -= bound;
      p -= p >> FONT_CODEC_PROB_SHIFT;
    } else {
      range = bound;
      p += (FONT_CODEC_PROB_ONE - p) >> FONT_CODEC_PROB_SHIFT;
    }
    *prob = p;

    while (range < FONT_CODEC_RANGE_MIN) {
      range <<= 8;
      shiftLow();
    }
  }

  // Output the top byte, once it is known whether a carry propagates to it
  void shiftLow()
  {
    uint8_t carry = low >> 32;
    if (carry || (uint32_t)low < 0xFF000000) {
      out.push_back(cache + carry);
      for (; pending > 1; pending -= 1) out.push_back(0xFF + carry);
      pending = 0;
      cache = (uint32_t)low >> 24;
    }
    pending += 1;
    low = (low & 0x00FFFFFF) << 8;
  }
};

static const int glyph_cnt = sizeof(glyph_dsc) / sizeof(glyph_dsc[0]);

static std::vector<uint8_t> encodeBitmaps()
{
  static FontCodecModel model;
  fontCodecInitModel(&model);

  FontCodecEncoder encoder;
  uint32_t offset = 0;

  for (int i = 0; i < glyph_cnt; i += 1) {
    const lv_font_fmt_txt_glyph_dsc_t& glyph = glyph_dsc[i];
    uint32_t size = (glyph.box_w * glyph.box_h + 1) / 2;
    if (size == 0) continue;

    check(glyph.bitmap_index == offset, "glyph bitmaps are not contiguous");
    check(offset + size <= sizeof(glyph_bitmap), "glyph bitmap out of bounds");

    // Levels of the pixels in the current and previous rows, with an
    // additional blank pixel on each side
    std::vector<uint8_t> up(glyph.box_w + 2, 0);
    std::vector<uint8_t> cur(glyph.box_w + 2, 0);
    uint32_t n = 0;
    for (int y = 0; y < glyph.box_h; y += 1) {
      for (int x = 1; x <= glyph.box_w; x += 1, n += 1) {
        uint8_t data = glyph_bitmap[offset + n / 2];
        uint32_t pixel = (n & 1) ? (data & 0x0F) : (data >> 4);
        uint32_t context =
            fontCodecContext(cur[x - 1], up[x], up[x - 1], up[x + 1]);
        encoder.encodePixel(model.probs[context], pixel);
        cur[x] = fontCodecLevels[pixel];
      }
      up.swap(cur);
    }
    offset += size;
  }

  return encoder.finish();
}

// Decode the same way as the firmware does, and compare with the original
static void verifyBitmaps(const std::vector<uint8_t>& packed)
{
  static FontCodecModel model;
  fontCodecInitModel(&model);

  FontCodecDecoder decoder;
  fontCodecInitDecoder(&decoder, packed.data());

  std::vector<uint8_t> bitmaps(sizeof(glyph_bitmap), 0);
  for (int i = 0; i < glyph_cnt; i += 1) {
    const lv_font_fmt_txt_glyph_dsc_t& glyph = glyph_dsc[i];
    fontCodecDecodeGlyph(&decoder, &model, &bitmaps[glyph.bitmap_index],
                         glyph.box_w, glyph.box_h);
  }

  check(decoder.next <= packed.data() + packed.size(),
        "decoder reads past the end of the packed bitmaps");
  check(memcmp(bitmaps.data(), glyph_bitmap, sizeof(glyph_bitmap)) == 0,
        "decoded bitmaps differ from the original");
}

static void writeBytes(FILE* fp, const char* name, const uint8_t* data,
                       int size)
{
  int i;
  fprintf(fp, "static const uint8_t %s[] __FLASH = {\n", name);
  for (i = 0; i < size; i += 1) {
    fprintf(fp, "0x%02x,", data[i]);
    if ((i & 0x0F) == 0x0F) fprintf(fp, "\n");
  }
  if ((i & 0x0F) != 0) fprintf(fp, "\n");
  fprintf(fp, "};\n\n");
}

int main(int argc, char* argv[])
{
  check(argc == 2, "missing font name");

  // Pointers to base LVGL font strucures
  const lv_font_t* font = &lv_font;
  lv_font_fmt_txt_dsc_t* dsc = (lv_font_fmt_txt_dsc_t*)font->dsc;

  check(dsc->bpp == FONT_CODEC_BPP, "only 4 bpp fonts are supported");
  check(dsc->bitmap_format == LV_FONT_FMT_TXT_PLAIN,
        "lv_font_conv must be used with --no-compress");

  // Create custom strucutre to hold font data
  etxPackedFont etx_font;
  memset(&etx_font, 0, sizeof(etxPackedFont));

  // Copy font propeties
  etx_font.bitmap_size = sizeof(glyph_bitmap);
  etx_font.glyph_cnt = glyph_cnt;
  etx_font.line_height = font->line_height;
  etx_font.base_line = font->base_line;
  etx_font.subpx = font->subpx;
  etx_font.underline_position = font->underline_position;
  etx_font.underline_thickness = font->underline_thickness;

  etx_font.kern_scale = dsc->kern_scale;
  etx_font.cmap_num = dsc->cmap_num;
  etx_font.bpp = dsc->bpp;
#if !defined(NO_KERN)
  etx_font.kern_classes = dsc->kern_classes;
#else
  // Kerning data is not included, so don't flag the font as having any
  etx_font.kern_classes = 0;
#endif
  etx_font.bitmap_format = dsc->bitmap_format;

  // Tables to be compressed
  std::vector<uint8_t> tables;
  auto append = [&tables](const void* data, size_t size) -> uint32_t {
    uint32_t offset = tables.size();
    tables.insert(tables.end(), (const uint8_t*)data,
                  (const uint8_t*)data + size);
    return offset;
  };

  // glyph_dsc is always first at offset 0 - no offset needed
  append(glyph_dsc, sizeof(glyph_dsc));

  // Create custom cmap structure array
  std::vector<etxFontCmap> etx_cmaps(dsc->cmap_num);
  for (int i = 0; i < dsc->cmap_num; i += 1) {
    const lv_font_fmt_txt_cmap_t& cmap = dsc->cmaps[i];

    // Copy properties
    etx_cmaps[i].range_start = cmap.range_start;
    etx_cmaps[i].range_length = cmap.range_length;
    etx_cmaps[i].glyph_id_start = cmap.glyph_id_start;
    etx_cmaps[i].list_length = cmap.list_length;
    etx_cmaps[i].type = cmap.type;

    if (cmap.unicode_list)
      etx_cmaps[i].unicode_list =
          append(cmap.unicode_list, cmap.list_length * sizeof(uint16_t));
    if (cmap.glyph_id_ofs_list)
      etx_cmaps[i].glyph_id_ofs_list =
          append(cmap.glyph_id_ofs_list, cmap.list_length * sizeof(uint8_t));
  }

#if !defined(NO_KERN)
  // Copy kern_classes (optional)
  if (dsc->kern_classes) {
    etx_font.left_class_cnt = kern_classes.left_class_cnt;
    etx_font.right_class_cnt = kern_classes.right_class_cnt;
    etx_font.class_pair_values =
        append(kern_class_values, sizeof(kern_class_values));
    etx_font.left_class_mapping =
        append(kern_left_class_mapping, sizeof(kern_left_class_mapping));
    etx_font.right_class_mapping =
        append(kern_right_class_mapping, sizeof(kern_right_class_mapping));
  }
#endif

  // LZ4 compress the tables
  std::vector<uint8_t> packed_tables(LZ4_compressBound(tables.size()));
  int packed_tables_size = LZ4_compress_HC(
      (const char*)tables.data(), (char*)packed_tables.data(), tables.size(),
      packed_tables.size(), 12);
  check(packed_tables_size > 0, "failed to compress the tables");

  // Encode the glyph bitmaps
  std::vector<uint8_t> packed_bitmaps = encodeBitmaps();
  verifyBitmaps(packed_bitmaps);

  etx_font.tables_size = tables.size();
  etx_font.packed_tables_size = packed_tables_size;

  // Write data to file
  char filename[100];
  snprintf(filename, 100, "%s.c", argv[1]);
  FILE* fp = fopen(filename, "w");
  check(fp != nullptr, "cannot create the output file");

  fprintf(fp, "#include \"definitions.h\"\n");
  fprintf(fp, "#include \"packed_fonts.h\"\n\n");

  // Packed data
  writeBytes(fp, "packedTables", packed_tables.data(), packed_tables_size);
  writeBytes(fp, "packedBitmaps", packed_bitmaps.data(),
             packed_bitmaps.size());

  // Cmaps
  if (dsc->cmap_num > 0) {
    fprintf(fp, "static const etxFontCmap cmaps[] __FLASH = {\n");
    for (int i = 0; i < dsc->cmap_num; i += 1) {
      fprintf(fp,
              "{ .range_start = %d, .range_length = %d, .glyph_id_start = %d, "
              ".list_length = %d, .type = %d, .unicode_list = %d, "
              ".glyph_id_ofs_list = %d },\n",
              etx_cmaps[i].range_start, etx_cmaps[i].range_length,
              etx_cmaps[i].glyph_id_start, etx_cmaps[i].list_length,
              etx_cmaps[i].type, etx_cmaps[i].unicode_list,
              etx_cmaps[i].glyph_id_ofs_list);
    }
    fprintf(fp, "};\n\n");
  }

  // Custom font structure
  fprintf(fp, "const etxPackedFont %s __FLASH = {\n", argv[1]+4);
  fprintf(fp, ".tables_size = %d,\n", etx_font.tables_size);
  fprintf(fp, ".packed_tables_size = %d,\n", etx_font.packed_tables_size);
  fprintf(fp, ".bitmap_size = %d,\n", etx_font.bitmap_size);
  fprintf(fp, ".glyph_cnt = %d,\n", etx_font.glyph_cnt);
  fprintf(fp, ".line_height = %d,\n", etx_font.line_height);
  fprintf(fp, ".base_line = %d,\n", etx_font.base_line);
  fprintf(fp, ".subpx = %d,\n", etx_font.subpx);
  fprintf(fp, ".underline_position = %d,\n", etx_font.underline_position);
  fprintf(fp, ".underline_thickness = %d,\n", etx_font.underline_thickness);
  fprintf(fp, ".kern_scale = %d,\n", etx_font.kern_scale);
  fprintf(fp, ".cmap_num = %d,\n", etx_font.cmap_num);
  fprintf(fp, ".bpp = %d,\n", etx_font.bpp);
  fprintf(fp, ".kern_classes = %d,\n", etx_font.kern_classes);
  fprintf(fp, ".bitmap_format = %d,\n", etx_font.bitmap_format);
  fprintf(fp, ".left_class_cnt = %d,\n", etx_font.left_class_cnt);
  fprintf(fp, ".right_class_cnt = %d,\n", etx_font.right_class_cnt);
  fprintf(fp, ".class_pair_values = %d,\n", etx_font.class_pair_values);
  fprintf(fp, ".left_class_mapping = %d,\n", etx_font.left_class_mapping);
  fprintf(fp, ".right_class_mapping = %d,\n", etx_font.right_class_mapping);
  fprintf(fp, ".cmaps = cmaps,\n");
  fprintf(fp, ".tables = packedTables,\n");
  fprintf(fp, ".bitmaps = packedBitmaps,\n");
  fprintf(fp, "};\n");

  fclose(fp);

  int unpacked_size = tables.size() + sizeof(glyph_bitmap);
  int packed_size = packed_tables_size + packed_bitmaps.size();
  printf("%s %d %d %d%%\n", argv[1], unpacked_size, packed_size,
         (packed_size * 100) / unpacked_size);
}
