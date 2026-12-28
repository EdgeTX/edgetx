#pragma once
#include <lvgl.h>

#include "definitions.h"
#include "hal.h"
#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 6 || \
    LVGL_VERSION_PATCH != 1
#error Expected LVGL 9.6.1
#endif
typedef lv_layer_t lv_draw_ctx_t;
#define lv_color_to32 lv_color_to_int
typedef lv_color_format_t lv_img_cf_t;
#define LV_IMG_CF_TRUE_COLOR LV_COLOR_FORMAT_RGB565
#define LV_IMG_CF_TRUE_COLOR_ALPHA LV_COLOR_FORMAT_ARGB8888
#define LV_IMG_CF_ALPHA_8BIT LV_COLOR_FORMAT_A8
#define LV_IMG_ZOOM_NONE LV_SCALE_NONE
#define LV_DISP_DEF_REFR_PERIOD LV_DEF_REFR_PERIOD
#define lv_event_get_target lv_event_get_target_obj
#define lv_event_get_current_target lv_event_get_current_target_obj
#define lv_event_send lv_obj_send_event
#define lv_event_get_draw_ctx lv_event_get_layer
#define lv_btn_class lv_button_class
#define lv_btnmatrix_class lv_buttonmatrix_class
#define lv_btnmatrix_t lv_buttonmatrix_t
#define lv_btn_t lv_button_t
#define lv_img_t lv_image_t
#define lv_table_add_cell_ctrl lv_table_set_cell_ctrl
#define lv_canvas_get_img lv_canvas_get_image
#define lv_draw_img_dsc_t lv_draw_image_dsc_t
#define lv_draw_img_dsc_init lv_draw_image_dsc_init
#define lv_mem_alloc lv_malloc
#define lv_mem_free lv_free
#define lv_textarea_del_char lv_textarea_delete_char
#define lv_textarea_del_char_forward lv_textarea_delete_char_forward
#define LV_STYLE_CONST_BG_IMG_SRC LV_STYLE_CONST_BG_IMAGE_SRC
#ifdef __cplusplus
struct lv_obj_draw_part_dsc_t {
  lv_layer_t* draw_ctx;
  lv_area_t* draw_area;
  lv_draw_label_dsc_t* label_dsc;
  unsigned id;
};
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
#define LV_KEYBOARD_CTRL_BTN_FLAGS                              \
  (LV_BTNMATRIX_CTRL_NO_REPEAT | LV_BTNMATRIX_CTRL_CLICK_TRIG | \
   LV_BTNMATRIX_CTRL_CHECKED)
#define lv_obj_add_flag(o, f) lv_obj_add_flag(o, static_cast<lv_obj_flag_t>(f))
#define lv_obj_add_state(o, f) lv_obj_add_state(o, static_cast<lv_state_t>(f))
#undef lv_obj_clear_state
#define lv_obj_clear_state(o, f) \
  lv_obj_remove_state(o, static_cast<lv_state_t>(f))
#define lv_tileview_add_tile(o, x, y, d) \
  lv_tileview_add_tile(o, x, y, static_cast<lv_dir_t>(d))
inline void lv_line_set_points(lv_obj_t* o, const lv_point_t* p, unsigned n)
{
  static_assert(sizeof(lv_point_t) == sizeof(lv_point_precise_t),
                "LVGL lines require integer coordinates");
  static_assert(sizeof(lv_value_precise_t) == sizeof(int32_t) &&
                    lv_value_precise_t(0.5) == 0,
                "LVGL lines require integer coordinates");
  lv_line_set_points(o, reinterpret_cast<const lv_point_precise_t*>(p), n);
}
inline void lv_table_get_selected_cell(lv_obj_t* o, uint16_t* r, uint16_t* c)
{
  uint32_t row = LV_TABLE_CELL_NONE, col = LV_TABLE_CELL_NONE;
  lv_table_get_selected_cell(o, &row, &col);
  *r = row;
  *c = col;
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
#endif
#define bg_img_opa bg_image_opa
