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

#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 6 || \
    LVGL_VERSION_PATCH != 1
#error Expected LVGL 9.6.1
#endif

class LvglWrapper
{
 public:
  static LvglWrapper* instance();

  // Called from UI task: executes the LVGL timer handler 
  void run();

 protected:
  static LvglWrapper *_instance;

  LvglWrapper();
  ~LvglWrapper() {}
};

#if defined(VOICE_CONTROL_SENSOR)
void lvglRequestKeyboardEnter();
#endif

inline void lv_draw_img(lv_layer_t* l, lv_draw_image_dsc_t* d,
                        const lv_area_t* a, const void* src)
{
  d->src = src;
  lv_draw_image(l, d, a);
}
inline void lv_draw_line(lv_layer_t* l, lv_draw_line_dsc_t* d,
                         const lv_point_t* a, const lv_point_t* b)
{
  d->p1 = {a->x, a->y};
  d->p2 = {b->x, b->y};
  lv_draw_line(l, d);
}
inline void lv_draw_label(lv_layer_t* l, lv_draw_label_dsc_t* d,
                          const lv_area_t* a, const char* s, void*)
{
  auto copy = *d;
  copy.text = s;
  copy.text_local = 1;
  lv_draw_label(l, &copy, a);
}
inline void lv_draw_arc(lv_layer_t* l, lv_draw_arc_dsc_t* d,
                        const lv_point_t* p, int r, int a, int b)
{
  d->center = *p;
  d->radius = r;
  d->start_angle = a;
  d->end_angle = b;
  lv_draw_arc(l, d);
}
struct EtxCanvasLayer {
  lv_obj_t* obj;
  lv_layer_t layer{};
  explicit EtxCanvasLayer(lv_obj_t* o) : obj(o)
  {
    lv_canvas_init_layer(o, &layer);
  }
  ~EtxCanvasLayer() { lv_canvas_finish_layer(obj, &layer); }
};
inline void lv_canvas_draw_line(lv_obj_t* o, lv_point_t* p, int n,
                                lv_draw_line_dsc_t* d)
{
  EtxCanvasLayer c(o);
  for (int i = 1; i < n; ++i) lv_draw_line(&c.layer, d, p + i - 1, p + i);
}
inline void lv_canvas_draw_arc(lv_obj_t* o, int x, int y, int r, int a, int b,
                               lv_draw_arc_dsc_t* d)
{
  EtxCanvasLayer c(o);
  lv_point_t p{x, y};
  lv_draw_arc(&c.layer, d, &p, r, a, b);
}
inline void lv_canvas_draw_rect(lv_obj_t* o, int x, int y, int w, int h,
                                lv_draw_rect_dsc_t* d)
{
  EtxCanvasLayer c(o);
  lv_area_t a{x, y, x + w - 1, y + h - 1};
  lv_draw_rect(&c.layer, d, &a);
}
inline void lv_canvas_draw_text(lv_obj_t* o, int x, int y, int w,
                                lv_draw_label_dsc_t* d, const char* s)
{
  EtxCanvasLayer c(o);
  lv_area_t a{x, y, x + w - 1, y + lv_font_get_line_height(d->font) - 1};
  lv_draw_label(&c.layer, d, &a, s, nullptr);
}
inline void lv_line_set_points(lv_obj_t* o, const lv_point_t* p, unsigned n)
{
  static_assert(sizeof(lv_point_t) == sizeof(lv_point_precise_t),
                "LVGL lines require integer coordinates");
  static_assert(sizeof(lv_value_precise_t) == sizeof(int32_t) &&
                    lv_value_precise_t(0.5) == 0,
                "LVGL lines require integer coordinates");
  lv_line_set_points(o, reinterpret_cast<const lv_point_precise_t*>(p), n);
}
inline lv_obj_t* lv_qrcode_create(lv_obj_t* o, int size, lv_color_t dark,
                                  lv_color_t light)
{
  auto qr = lv_qrcode_create(o);
  lv_qrcode_set_size(qr, size);
  lv_qrcode_set_dark_color(qr, dark);
  lv_qrcode_set_light_color(qr, light);
  return qr;
}
