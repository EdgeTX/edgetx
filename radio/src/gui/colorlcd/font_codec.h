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
#include <string.h>

/*
    Lossless codec for the glyph bitmaps of the packed fonts (4 bits per pixel).

    Each pixel is coded with an adaptive binary range coder (same arithmetic as
    LZMA). The probabilities are selected by the 4 neighbours already decoded:
    left, up, up-left and up-right. Most pixels are either blank or solid, so
    these are coded first, in 1 or 2 binary decisions:

        0      -> pixel is 0
        1 1    -> pixel is 15
        1 0    -> followed by the 4 bits of the value, MSB first

    The probabilities are not reset between glyphs: a font must be decoded as a
    whole, in glyph order.

    Used by the firmware (decoder) and by fonts/lvgl/pack_font.cpp (encoder).
    Any change here requires the fonts to be regenerated with make_fonts.sh.
*/

#define FONT_CODEC_BPP 4
#define FONT_CODEC_SOLID 15

#define FONT_CODEC_CONTEXTS (4 * 4 * 3 * 3)

// Index of the probabilities in a context:
// 0 is 'not blank', 1 to 15 are the nodes of the value tree, 16 is 'solid'
#define FONT_CODEC_PROB_SOLID 16
#define FONT_CODEC_PROBS 17

#define FONT_CODEC_PROB_BITS 12
#define FONT_CODEC_PROB_ONE (1 << FONT_CODEC_PROB_BITS)
#define FONT_CODEC_PROB_SHIFT 4  // adaptation rate
#define FONT_CODEC_RANGE_MIN (1u << 24)

// The decoder is called about 1M times for the larger fonts: inline it even when
// optimizing for size
#define FONT_CODEC_INLINE inline __attribute__((always_inline))

// Glyph box width is 8 bits
#define FONT_CODEC_MAX_WIDTH 255

typedef struct {
  uint16_t probs[FONT_CODEC_CONTEXTS][FONT_CODEC_PROBS];

  // Levels of the previous row, with an additional blank pixel at the end
  uint8_t row[FONT_CODEC_MAX_WIDTH + 1];
} FontCodecModel;

static inline void fontCodecInitModel(FontCodecModel* model)
{
  for (int c = 0; c < FONT_CODEC_CONTEXTS; c += 1)
    for (int p = 0; p < FONT_CODEC_PROBS; p += 1)
      model->probs[c][p] = FONT_CODEC_PROB_ONE / 2;
}

// Level of a pixel: blank, light, dark or solid
static const uint8_t fontCodecLevels[FONT_CODEC_SOLID + 1] = {
    0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3};

// Index of the probabilities, given the levels of the neighbours. Light and
// dark are not distinguished for the diagonal ones.
static FONT_CODEC_INLINE uint32_t fontCodecContext(uint32_t left, uint32_t up,
                                                   uint32_t upLeft,
                                                   uint32_t upRight)
{
  return left + 4 * up + 16 * ((upLeft + 1) >> 1) + 48 * ((upRight + 1) >> 1);
}

typedef struct {
  const uint8_t* next;
  uint32_t range;
  uint32_t code;
} FontCodecDecoder;

static inline void fontCodecInitDecoder(FontCodecDecoder* dec,
                                        const uint8_t* src)
{
  // The first byte written by the encoder is always 0
  dec->range = 0xFFFFFFFF;
  dec->code = ((uint32_t)src[1] << 24) | ((uint32_t)src[2] << 16) |
              ((uint32_t)src[3] << 8) | src[4];
  dec->next = src + 5;
}

static FONT_CODEC_INLINE uint32_t fontCodecDecodeBit(FontCodecDecoder* dec,
                                          uint16_t* prob)
{
  uint32_t p = *prob;
  uint32_t bound = (dec->range >> FONT_CODEC_PROB_BITS) * p;
  uint32_t bit;

  if (dec->code < bound) {
    dec->range = bound;
    p += (FONT_CODEC_PROB_ONE - p) >> FONT_CODEC_PROB_SHIFT;
    bit = 0;
  } else {
    dec->code -= bound;
    dec->range -= bound;
    p -= p >> FONT_CODEC_PROB_SHIFT;
    bit = 1;
  }
  *prob = p;

  // Probabilities stay within [15, 4081]: 2 bytes may be needed
  while (dec->range < FONT_CODEC_RANGE_MIN) {
    dec->range <<= 8;
    dec->code = (dec->code << 8) | *dec->next++;
  }
  return bit;
}

static FONT_CODEC_INLINE uint32_t fontCodecDecodePixel(FontCodecDecoder* dec,
                                            uint16_t* probs)
{
  if (!fontCodecDecodeBit(dec, &probs[0])) return 0;
  if (fontCodecDecodeBit(dec, &probs[FONT_CODEC_PROB_SOLID]))
    return FONT_CODEC_SOLID;

  uint32_t node = 1;
  for (int i = 0; i < FONT_CODEC_BPP; i += 1)
    node = (node << 1) | fontCodecDecodeBit(dec, &probs[node]);
  return node & 0x0F;
}

// Decode the bitmap of the next glyph into 'dst' (LVGL 'plain' format: pixels
// are packed without any padding at the end of a row)
static inline void fontCodecDecodeGlyph(FontCodecDecoder* decoder,
                                        FontCodecModel* model, uint8_t* dst,
                                        uint32_t width, uint32_t height)
{
  // Work on a copy, to allow for the compiler to use registers
  FontCodecDecoder dec = *decoder;

  memset(model->row, 0, width + 1);

  uint32_t data = 1;  // the marker bit reaches bit 8 when a byte is complete
  for (uint32_t y = 0; y < height; y += 1) {
    uint8_t* row = model->row;
    uint8_t* end = row + width;
    uint32_t left = 0;
    uint32_t upLeft = 0;
    uint32_t up = row[0];

    while (row < end) {
      uint32_t upRight = row[1];
      uint32_t pixel = fontCodecDecodePixel(
          &dec, model->probs[fontCodecContext(left, up, upLeft, upRight)]);

      left = fontCodecLevels[pixel];
      *row++ = left;
      upLeft = up;
      up = upRight;

      data = (data << 4) | pixel;
      if (data & 0x100) {
        *dst++ = data;
        data = 1;
      }
    }
  }
  if (data != 1) *dst = data << 4;

  *decoder = dec;
}
