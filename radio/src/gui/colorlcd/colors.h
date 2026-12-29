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

#include <lvgl.h>
#include "definitions.h"
#include "hal.h"

#include "libopenui_defines.h"
#include "edgetx_types.h"

// TODO common code, not in target
enum LcdColorIndex {
  // Variable colors
  COLOR_THEME_PRIMARY1_INDEX,
  COLOR_THEME_PRIMARY2_INDEX,
  COLOR_THEME_PRIMARY3_INDEX,
  COLOR_THEME_SECONDARY1_INDEX,
  COLOR_THEME_SECONDARY2_INDEX,
  COLOR_THEME_SECONDARY3_INDEX,
  COLOR_THEME_FOCUS_INDEX,
  COLOR_THEME_EDIT_INDEX,
  COLOR_THEME_ACTIVE_INDEX,
  COLOR_THEME_WARNING_INDEX,
  COLOR_THEME_DISABLED_INDEX,
  COLOR_THEME_QM_BG_INDEX,
  COLOR_THEME_QM_FG_INDEX,
  CUSTOM_COLOR_INDEX,

  // Variable count
  THEME_COLOR_COUNT,

  // Fixed Colors
  COLOR_BLACK_INDEX = THEME_COLOR_COUNT,
  COLOR_WHITE_INDEX,
  COLOR_LIGHTWHITE_INDEX,
  COLOR_LIGHTGREY_INDEX,
  COLOR_GREY_INDEX,
  COLOR_DARKGREY_INDEX,
  COLOR_RED_INDEX,
  COLOR_DARKRED_INDEX,
  COLOR_LIGHTRED_INDEX,
  COLOR_GREEN_INDEX,
  COLOR_DARKGREEN_INDEX,
  COLOR_BRIGHTGREEN_INDEX,
  COLOR_BLUE_INDEX,
  COLOR_DARKBLUE_INDEX,
  COLOR_CYAN_INDEX,
  COLOR_YELLOW_INDEX,
  COLOR_LIGHTBROWN_INDEX,
  COLOR_DARKBROWN_INDEX,
  COLOR_ORANGE_INDEX,
  COLOR_MAGENTA_INDEX,

  TOTAL_COLOR_COUNT,
};

#define ARGB_SPLIT(color, a, r, g, b)    \
  uint16_t a = ((color >> 12) & 0xF); \
  uint16_t r = ((color >> 8)  & 0xF);  \
  uint16_t g = ((color >> 4)  & 0xF);  \
  uint16_t b = ((color)       & 0xF)

#define RGB_SPLIT(color, r, g, b)        \
  uint16_t r = ((color >> 11) & 0x1F); \
  uint16_t g = ((color >> 5)  & 0x3F);  \
  uint16_t b = ((color)       & 0x1F)

#define ARGB_JOIN(a, r, g, b) \
  (((a & 0xF) << 12) + ((r & 0xF) << 8) + ((g & 0xF) << 4) + (b & 0xF))

#define RGB_JOIN(r, g, b) (((r) << 11) + ((g) << 5) + (b))

#define GET_RED(color) (((color) & 0xF800) >> 8)

#define GET_GREEN(color) (((color) & 0x07E0) >> 3)

#define GET_BLUE(color) (((color) & 0x001F) << 3)

#define OPACITY_MAX 0x0Fu
#define OPACITY(value) ((value) & OPACITY_MAX)

#define RGB(r, g, b) \
  (uint16_t)((((r) & 0xF8) << 8) + (((g) & 0xFC) << 3) + (((b) & 0xF8) >> 3))
#define ARGB(a, r, g, b)                                                       \
  (uint16_t)((((a) & 0xF0) << 8) + (((r) & 0xF0) << 4) + (((g) & 0xF0) << 0) + \
             (((b) & 0xF0) >> 4))

#define COLOR2FLAGS(color) LcdFlags(unsigned(color) << 16u)
#define COLOR_VAL(flags) ((flags) >> 16u)
#define COLOR_MASK(flags) ((flags) & 0xFFFF0000u)

#define RGB_FLAG 0x8000u
#define RGB2FLAGS(r, g, b) (COLOR2FLAGS(RGB(r, g, b)) | RGB_FLAG)

//
// Indexed colors
//
extern uint16_t lcdColorTable[];
extern const uint16_t defaultColors[];

#define COLOR(index)                                              \
  ((uint32_t)                                                     \
       lcdColorTable[unsigned(index & 0xFF) >= TOTAL_COLOR_COUNT  \
                         ? COLOR_WHITE_INDEX                      \
                         : unsigned(index & 0xFF)]                \
   << 16u)

#define COLOR_BLACK COLOR(COLOR_BLACK_INDEX)
#define COLOR_WHITE COLOR(COLOR_WHITE_INDEX)
#define COLOR_GREY COLOR(COLOR_GREY_INDEX)

#define COLOR_THEME_PRIMARY1 COLOR(COLOR_THEME_PRIMARY1_INDEX)
#define COLOR_THEME_PRIMARY2 COLOR(COLOR_THEME_PRIMARY2_INDEX)
#define COLOR_THEME_PRIMARY3 COLOR(COLOR_THEME_PRIMARY3_INDEX)
#define COLOR_THEME_SECONDARY1 COLOR(COLOR_THEME_SECONDARY1_INDEX)
#define COLOR_THEME_SECONDARY2 COLOR(COLOR_THEME_SECONDARY2_INDEX)
#define COLOR_THEME_SECONDARY3 COLOR(COLOR_THEME_SECONDARY3_INDEX)
#define COLOR_THEME_FOCUS COLOR(COLOR_THEME_FOCUS_INDEX)
#define COLOR_THEME_EDIT COLOR(COLOR_THEME_EDIT_INDEX)
#define COLOR_THEME_ACTIVE COLOR(COLOR_THEME_ACTIVE_INDEX)
#define COLOR_THEME_WARNING COLOR(COLOR_THEME_WARNING_INDEX)
#define COLOR_THEME_DISABLED COLOR(COLOR_THEME_DISABLED_INDEX)
#define COLOR_THEME_QM_BG COLOR(COLOR_THEME_QM_BG_INDEX)
#define COLOR_THEME_QM_FG COLOR(COLOR_THEME_QM_FG_INDEX)
#define CUSTOM_COLOR COLOR(CUSTOM_COLOR_INDEX)

constexpr int MAX_SATURATION = 100;
constexpr int MAX_HUE = 360;
constexpr int MAX_BRIGHTNESS = 100;

extern uint32_t HSVtoRGB(float H, float S, float V);
extern uint32_t HSVtoRGB32(float H, float S, float V);
extern void RGBtoHSV(uint8_t R, uint8_t G, uint8_t B, float& fH, float& fS,
                     float& fV);

LcdFlags colorToRGB(LcdFlags colorFlags);
uint32_t color32ToRGB(uint32_t color);

lv_color_t makeLvColor(uint32_t colorFlags);

constexpr uint32_t RGB888_FLAG = 0x1000000;

enum COLOR_EDITOR_FMT {
  ETX_RGB565 = 0,
  ETX_RGB888
};

#define RGB32(r, g, b) \
  (uint32_t)((((r) & 0xFF) << 16) + (((g) & 0xFF) << 8) + ((b) & 0xFF))

#define GET_RED32(color) (((color) & 0xFF0000) >> 16)
#define GET_GREEN32(color) (((color) & 0x00FF00) >> 8)
#define GET_BLUE32(color) ((color) & 0x0000FF)
