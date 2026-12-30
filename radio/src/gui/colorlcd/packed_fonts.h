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

#pragma once

#include <stdint.h>

/*
    Structures for handling packed versions of LVGL fonts.

    The data is unpacked at runtime when needed, and these structures are then
    used to rebuild the LVGL font structures. It is split in 2 parts:
      - tables (glyph descriptors, character maps & kerning), LZ4 compressed
      - glyph bitmaps, see font_codec.h

    Note: this is dependant on the LVGL font structure formats. If
          the LVGL version changes, re-check the LVGL font structures.
*/

typedef struct {
    // Properties used to reconstitute the LVGL 'cmaps' array
    uint16_t range_start;               // lv_font_fmt_txt_cmap_t.range_start
    uint16_t range_length;              // lv_font_fmt_txt_cmap_t.range_length
    uint16_t glyph_id_start;            // lv_font_fmt_txt_cmap_t.glyph_id_start
    uint16_t list_length;               // lv_font_fmt_txt_cmap_t.list_length
    uint16_t type;                      // lv_font_fmt_txt_cmap_t.type

    // Offsets into unpacked tables to relocate pointers at runtime
    uint32_t unicode_list;              // lv_font_fmt_txt_cmap_t.unicode_list
    uint32_t glyph_id_ofs_list;         // lv_font_fmt_txt_cmap_t.glyph_id_ofs_list

} etxFontCmap;

typedef struct {
    uint32_t tables_size;               // Unpacked size of the tables
    uint32_t packed_tables_size;        // Packed size of the tables
    uint32_t bitmap_size;               // Unpacked size of the glyph bitmaps

    // Number of glyphs, including the reserved one at index 0
    uint16_t glyph_cnt;

    // Properties used to reconstitute the various LVGL font structures
    uint8_t line_height;                // lv_font_t.line_height
    uint8_t base_line;                  // lv_font_t.base_line
    uint8_t subpx;                      // lv_font_t.subpx
    int8_t underline_position;          // lv_font_t.underline_position
    int8_t underline_thickness;         // lv_font_t.underline_thickness

    uint8_t kern_scale;                 // lv_font_fmt_txt_dsc_t.kern_scale
    uint8_t cmap_num;                   // lv_font_fmt_txt_dsc_t.cmap_num
    uint8_t bpp;                        // lv_font_fmt_txt_dsc_t.bpp
    uint8_t kern_classes;               // lv_font_fmt_txt_dsc_t.kern_classes
    uint8_t bitmap_format;              // lv_font_fmt_txt_dsc_t.bitmap_format

    uint8_t left_class_cnt;             // lv_font_fmt_txt_kern_classes_t.left_class_cnt
    uint8_t right_class_cnt;            // lv_font_fmt_txt_kern_classes_t.right_class_cnt

    // Offsets into unpacked tables to relocate pointers at runtime
    // Note: lv_font_fmt_txt_dsc_t.glyph_dsc is always at the start of the tables
    uint32_t class_pair_values;         // lv_font_fmt_txt_kern_classes_t.class_pair_values
    uint32_t left_class_mapping;        // lv_font_fmt_txt_kern_classes_t.left_class_mapping
    uint32_t right_class_mapping;       // lv_font_fmt_txt_kern_classes_t.right_class_mapping

    const etxFontCmap* cmaps;
    const uint8_t* tables;              // LZ4 compressed
    const uint8_t* bitmaps;             // see font_codec.h
} etxPackedFont;
