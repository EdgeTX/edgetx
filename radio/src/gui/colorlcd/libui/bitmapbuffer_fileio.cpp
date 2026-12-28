/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   libopenui - https://github.com/opentx/libopenui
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

#pragma GCC optimize("O3")

#include "bitmapbuffer.h"
#include "lib_file.h"
#include "edgetx_helpers.h"
#include "debug.h"

FIL imgFile __DMA;

// #define TRACE_STB_MALLOC

#if defined(TRACE_STB_MALLOC)
#define STBI_MALLOC(sz) stb_malloc(sz)
#define STBI_REALLOC_SIZED(p, oldsz, newsz) stb_realloc(p, oldsz, newsz)
#define STBI_FREE(p) stb_free(p)

void *stb_malloc(unsigned int size)
{
  void *res = malloc(size);
  TRACE("malloc %d = %p", size, res);
  return res;
}

void stb_free(void *ptr)
{
  TRACE("free %p", ptr);
  free(ptr);
}

void *stb_realloc(void *ptr, unsigned int oldsz, unsigned int newsz)
{
  void *res = realloc(ptr, newsz);
  TRACE("realloc %p, %d -> %d = %p", ptr, oldsz, newsz, res);
  return res;
}
#endif  // #if defined(TRACE_STB_MALLOC)

// Keep these warnings off for stb_image only
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
// stbi__f2f() adds a double 0.5 to float constants (folded at compile time)
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#undef __I
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_THREAD_LOCALS
#include "stb/stb_image.h"
#pragma GCC diagnostic pop

// fill 'data' with 'size' bytes.  return number of bytes actually read
int stbc_read(void *user, char *data, int size)
{
  FIL *fp = (FIL *)user;
  UINT br = 0;
  FRESULT res = f_read(fp, data, size, &br);
  if (res == FR_OK) {
    return (int)br;
  }
  return 0;
}

// skip the next 'n' bytes, or 'unget' the last -n bytes if negative
void stbc_skip(void *user, int n)
{
  FIL *fp = (FIL *)user;
  f_lseek(fp, f_tell(fp) + n);
}

// returns nonzero if we are at end of file/data
int stbc_eof(void *user)
{
  FIL *fp = (FIL *)user;
  int res = f_eof(fp);
  return res;
}

// callbacks for stb-image
const stbi_io_callbacks stbCallbacks = {stbc_read, stbc_skip, stbc_eof};

BitmapBuffer *BitmapBuffer::loadBitmap(const char *filename, BitmapFormats fmt)
{
  if ((filename == nullptr) || (filename[0] == 0)) return nullptr;

  FRESULT result = f_open(&imgFile, filename, FA_OPEN_EXISTING | FA_READ);
  if (result != FR_OK) {
    return nullptr;
  }

  int x, y, nn;
  stbi_info_from_callbacks(&stbCallbacks, &imgFile, &x, &y, &nn);
  f_lseek(&imgFile, 0);

  int w, h, n;
  unsigned char *img =
      stbi_load_from_callbacks(&stbCallbacks, &imgFile, &w, &h, &n, 4);
  f_close(&imgFile);

  if (!img) {
    TRACE_ERROR("loadBitmap(%s) failed: %s\n", filename, stbi_failure_reason());
    return nullptr;
  }

  // convert to RGB565 or ARGB4444 format
  BitmapFormats dst_fmt = fmt;
  if (dst_fmt == BMP_INVALID) {
    dst_fmt = (n == 4 ? BMP_ARGB4444 : BMP_RGB565);
  }

  BitmapBuffer *bmp = new BitmapBuffer(dst_fmt, w, h);
  if (bmp == nullptr || bmp->getData() == nullptr) {
    if (bmp) delete bmp;
    stbi_image_free(img);
    TRACE_ERROR("loadBitmap: malloc failed\n");
    return nullptr;
  }

  pixel_t *dest = bmp->getPixelPtrAbs(0, 0);
  const uint8_t *p = img;
  if (dst_fmt == BMP_ARGB4444) {
    for (int row = 0; row < h; ++row) {
      for (int col = 0; col < w; ++col) {
        *dest = ARGB(p[3], p[0], p[1], p[2]);
        MOVE_TO_NEXT_RIGHT_PIXEL(dest);
        p += 4;
      }
    }
  } else {  // assume 3 bytes, packed in groups of 4
    for (int row = 0; row < h; ++row) {
      for (int col = 0; col < w; ++col) {
        *dest = RGB(p[0], p[1], p[2]);
        MOVE_TO_NEXT_RIGHT_PIXEL(dest);
        p += 4;
      }
    }
  }

  stbi_image_free(img);
  return bmp;
}

//-----------------------------------------------------------------------------

static lv_result_t decoder_info(lv_image_decoder_t*, lv_image_decoder_dsc_t* dsc,
                                lv_image_header_t* header)
{
  if (dsc->src_type != LV_IMAGE_SRC_FILE) return LV_RESULT_INVALID;
  FIL file;
  if (f_open(&file, (const char*)dsc->src + 1, FA_READ) != FR_OK)
    return LV_RESULT_INVALID;
  int w, h, n;
  int ok = stbi_info_from_callbacks(&stbCallbacks, &file, &w, &h, &n);
  f_close(&file);
  // LVGL uses a 16-bit stride for this 4-byte pixel format.
  if (!ok || w <= 0 || h <= 0 || w > UINT16_MAX / 4 || h > UINT16_MAX)
    return LV_RESULT_INVALID;
  header->magic = LV_IMAGE_HEADER_MAGIC;
  header->w = w;
  header->h = h;
  header->cf = LV_COLOR_FORMAT_ARGB8888;
  header->stride = 4 * w;
  return LV_RESULT_OK;
}

static lv_result_t decoder_open(lv_image_decoder_t*, lv_image_decoder_dsc_t* dsc)
{
  if (dsc->src_type != LV_IMAGE_SRC_FILE) return LV_RESULT_INVALID;
  FIL file;
  if (f_open(&file, (const char*)dsc->src + 1, FA_READ) != FR_OK)
    return LV_RESULT_INVALID;
  int w, h, n;
  auto img = stbi_load_from_callbacks(&stbCallbacks, &file, &w, &h, &n, 4);
  f_close(&file);
  if (!img) return LV_RESULT_INVALID;
  if (w != dsc->header.w || h != dsc->header.h || w > UINT16_MAX / 4) {
    stbi_image_free(img);
    return LV_RESULT_INVALID;
  }
  auto buf = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_ARGB8888, 0);
  if (buf) {
    for (int y = 0; y < h; ++y) {
      auto dst = buf->data + y * buf->header.stride;
      for (int x = 0; x < w; ++x) {
        auto src = img + 4 * (y * w + x);
        *dst++ = src[2];
        *dst++ = src[1];
        *dst++ = src[0];
        *dst++ = src[3];
      }
    }
  }
  stbi_image_free(img);
  dsc->decoded = buf;
  return buf ? LV_RESULT_OK : LV_RESULT_INVALID;
}

static void decoder_close(lv_image_decoder_t*, lv_image_decoder_dsc_t* dsc)
{
  if (dsc->decoded) lv_draw_buf_destroy(const_cast<lv_draw_buf_t*>(dsc->decoded));
  dsc->decoded = nullptr;
}

/**
 * Register the STB decoder functions in LVGL
 */
void lv_stb_init(void)
{
  lv_image_decoder_t *dec = lv_image_decoder_create();
  lv_image_decoder_set_info_cb(dec, decoder_info);
  lv_image_decoder_set_open_cb(dec, decoder_open);
  lv_image_decoder_set_close_cb(dec, decoder_close);
}
