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

#include "lcd.h"

#include <lvgl/lvgl.h>
#include <cstring>
#if defined(SIMU)
#include <thread>
#endif

#include "bitmapbuffer.h"
#include "board.h"
#include "debug.h"
#include "etx_lv_theme.h"
#if !LV_USE_GPU_STM32_DMA2D && !defined(SIMU)
#include "dma2d.h"
#endif

#if !defined(SIMU)
char LVGL_MEM_BUFFER[LV_MEM_SIZE] __SDRAM __ALIGNED(16);

extern "C"
char* get_lvgl_mem(int nbytes)
{
  UNUSED(nbytes);
  return LVGL_MEM_BUFFER;
}
#endif

pixel_t LCD_FIRST_FRAME_BUFFER[DISPLAY_BUFFER_SIZE] __SDRAM __ALIGNED(64);
pixel_t LCD_SECOND_FRAME_BUFFER[DISPLAY_BUFFER_SIZE] __SDRAM __ALIGNED(64);

static lv_display_t* disp_drv;
// Call backs
static void (*lcd_flush_cb)(lv_disp_drv_t*, uint16_t* buffer,
                            const rect_t& area) = nullptr;

void lcdSetFlushCb(void (*cb)(lv_disp_drv_t*, uint16_t*, const rect_t&))
{
  lcd_flush_cb = cb;
}

#if defined(SIMU)
// Only used in simulator to prevent lock up when closing simulator
// TODO: find a better way to handle this
static void (*lcd_wait_cb)(lv_disp_drv_t*) = nullptr;
void lcdSetWaitCb(void (*cb)(lv_disp_drv_t*)) { lcd_wait_cb = cb; }
#endif

extern "C" void lcdFlushed()
{
  lv_display_flush_ready(disp_drv);
}

void lcdRefresh() {}

static void flushLcd(lv_disp_drv_t* disp_drv, const lv_area_t* area,
                     uint8_t* color_p)
{
  if (lv_display_get_render_mode(disp_drv) == LV_DISPLAY_RENDER_MODE_DIRECT &&
      !lv_display_flush_is_last(disp_drv)) {
    lv_disp_flush_ready(disp_drv);
    return;
  }

#if defined(DEBUG_WINDOWS)
  if (area->x1 != 0 || area->x2 != LCD_W - 1 || area->y1 != 0 ||
      area->y2 != LCD_H - 1) {
    TRACE("partial refresh @ 0x%p {%d,%d,%d,%d}", color_p, area->x1, area->y1,
          area->x2, area->y2);
  } else {
    TRACE("full refresh @ 0x%p", color_p);
  }
#endif

  if (lcd_flush_cb) {
    rect_t copy_area = {area->x1, area->y1, area->x2 - area->x1 + 1,
                        area->y2 - area->y1 + 1};

    PERF_START(LCD_FLUSH);
    lcd_flush_cb(disp_drv, (uint16_t*)color_p, copy_area);
    PERF_STOP(LCD_FLUSH);
  } else {
    lcdFlushed();
  }
}

// Same accounting as LVGL's LV_USE_PERF_MONITOR, without the overlay
#define PERF_WINDOW_MS 300

static uint32_t perf_elaps_sum = 0;
static uint32_t perf_frame_cnt = 0;
static uint32_t perf_last_time = 0;
static uint32_t perf_fps = 0;

static void perfUpdate()
{
  if (lv_tick_elaps(perf_last_time) >= PERF_WINDOW_MS) {
    perf_last_time = lv_tick_get();

    uint32_t period = LV_DISP_DEF_REFR_PERIOD;
    lv_disp_t* disp = lv_disp_get_default();
    if (disp && disp->refr_timer) period = disp->refr_timer->period;
    uint32_t fps_limit = 1000 / period;

    if (perf_frame_cnt == 0) {
      perf_fps = fps_limit;
    } else {
      if (perf_elaps_sum == 0) perf_elaps_sum = 1;
      perf_fps = (1000 * perf_frame_cnt) / perf_elaps_sum;
      if (perf_fps > fps_limit) perf_fps = fps_limit;
    }
    perf_elaps_sum = 0;
    perf_frame_cnt = 0;
  }
}

// RENDER events only fire when there is actual damage.
static void perfRenderEvent(lv_event_t* event)
{
  static uint32_t started;
#if PERF_ENABLED
  static uint32_t cycles;
#endif
  if (lv_event_get_code(event) == LV_EVENT_RENDER_START) {
    started = lv_tick_get();
#if PERF_ENABLED
    cycles = ticksNow();
#endif
  } else {
#if PERF_ENABLED
    perfRecord(PERF_LCD_REFRESH, ticksNow() - cycles);
#endif
    perfUpdate();
    perf_elaps_sum += lv_tick_elaps(started);
    ++perf_frame_cnt;
  }
}

void lcdGetPerfStats(uint32_t& fps, uint32_t& taskload)
{
  perfUpdate();
  fps = perf_fps;
  taskload = 100 - lv_timer_get_idle();
}

static void clear_frame_buffers()
{
  memset(LCD_FIRST_FRAME_BUFFER, 0, sizeof(LCD_FIRST_FRAME_BUFFER));
  memset(LCD_SECOND_FRAME_BUFFER, 0, sizeof(LCD_SECOND_FRAME_BUFFER));
}

static void init_lvgl_disp_drv()
{
  disp_drv = lv_display_create(LCD_W, LCD_H);
  lv_display_set_color_format(disp_drv, LV_COLOR_FORMAT_RGB565);
  bool direct = true;
#if LCD_VERTICAL_INVERT && !defined(SIMU)
  direct = false;
#if defined(RADIO_F16)
  direct = hardwareOptions.pcbrev > 0;
#endif
#endif
  // LTDC owns the rotated back buffer. Supply packed dirty areas on this path.
  lv_display_set_buffers(disp_drv, LCD_FIRST_FRAME_BUFFER,
                         direct ? LCD_SECOND_FRAME_BUFFER : nullptr,
                         sizeof(LCD_FIRST_FRAME_BUFFER),
                         direct ? LV_DISPLAY_RENDER_MODE_DIRECT : LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp_drv, flushLcd);
#if defined(SIMU)
  // LVGL 9 calls the wait hook once. SDL can stop before the final frame.
  lv_display_set_flush_wait_cb(disp_drv, [](lv_display_t* display) {
    while (display->flushing) {
      if (lcd_wait_cb) lcd_wait_cb(display);
      std::this_thread::yield();
    }
  });
#endif
  lv_display_add_event_cb(disp_drv, perfRenderEvent, LV_EVENT_RENDER_START, nullptr);
  lv_display_add_event_cb(disp_drv, perfRenderEvent, LV_EVENT_RENDER_READY, nullptr);
}

void lcdInitDisplayDriver()
{
  static bool lcdDriverStarted = false;
  // we already have a display: exit
  if (lcdDriverStarted) return;
  lcdDriverStarted = true;

#if !LV_USE_GPU_STM32_DMA2D && !defined(SIMU)
  DMAInit();
#endif

  // Full LVGL init in firmware mode
  lv_init();
  // Initialise styles
  useMainStyle();

  // Clear buffers first
  clear_frame_buffers();
  lcdSetInitalFrameBuffer(LCD_FIRST_FRAME_BUFFER);

  // Init hardware LCD driver
  lcdInit();
  backlightInit();

  init_lvgl_disp_drv();

  // remove all styles on default screen (makes it transparent as well)
  lv_obj_remove_style_all(lv_scr_act());
}
