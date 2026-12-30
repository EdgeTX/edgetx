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

#include "lua_key_bar.h"

#include "keys.h"
#include "lua/lua_event.h"

static constexpr coord_t TAB_W = 40;
static constexpr coord_t TAB_H = 120;
static constexpr coord_t TAB_Y = 300;
static constexpr coord_t PANEL_W = 120;
static constexpr coord_t FIELD_H = 120;
static constexpr coord_t KEY_SIZE = 110;
static constexpr coord_t BAR_W = TAB_W + PANEL_W;

static const struct {
  const char* label;
  event_t press;  // also sent again while held
  event_t hold;
  event_t release;  // not sent after hold
} barKeys[] = {
    {"EXIT", 0, EVT_KEY_LONG(KEY_EXIT), EVT_KEY_BREAK(KEY_EXIT)},
    {LV_SYMBOL_LEFT "\nPAGE", 0, 0, EVT_KEY_BREAK(KEY_PAGEUP)},
    {"PAGE\n" LV_SYMBOL_RIGHT, 0, 0, EVT_KEY_BREAK(KEY_PAGEDN)},
    {LV_SYMBOL_UP "\n" LV_SYMBOL_MINUS, EVT_ROTARY_LEFT, 0, 0},
    {LV_SYMBOL_DOWN "\n" LV_SYMBOL_PLUS, EVT_ROTARY_RIGHT, 0, 0},
    {"ENTER", 0, EVT_KEY_LONG(KEY_ENTER), EVT_KEY_BREAK(KEY_ENTER)},
};

static lv_obj_t* createLabel(lv_obj_t* parent, const char* text,
                             LcdColorIndex color)
{
  auto label = etx_label_create(parent, FONT_BOLD_INDEX);
  etx_txt_color(label, color);
  etx_obj_add_style(label, styles->text_align_center, LV_PART_MAIN);
  lv_label_set_text_static(label, text);
  lv_obj_center(label);
  return label;
}

LuaKeyBar::LuaKeyBar(Window* parent) :
    Window(parent, {LCD_W - BAR_W, 0, BAR_W, LCD_H})
{
  setWindowFlag(NO_FOCUS | NO_SCROLL | NO_CLICK);

  tab = createTouchObj(lvobj, {0, TAB_Y, TAB_W, TAB_H});
  etx_obj_add_style(tab, styles->rounded, LV_PART_MAIN);
  etx_obj_add_style(tab, styles->pressed, LV_STATE_PRESSED);
  tabArrow = createLabel(tab, LV_SYMBOL_RIGHT, COLOR_THEME_PRIMARY2_INDEX);

  panel = createTouchObj(lvobj, {TAB_W, 0, PANEL_W, LCD_H});

  auto bg = lv_color_darken(makeLvColor(COLOR_THEME_SECONDARY1), LV_OPA_30);
  for (auto obj : {tab, panel}) {
    lv_obj_set_style_bg_color(obj, bg, LV_PART_MAIN);
    etx_obj_add_style(obj, styles->bg_opacity_cover, LV_PART_MAIN);
  }

  coord_t y = (FIELD_H - KEY_SIZE) / 2;
  for (const auto& key : barKeys) {
    auto obj = createTouchObj(
        panel, {(PANEL_W - KEY_SIZE) / 2, y, KEY_SIZE, KEY_SIZE});
    etx_std_style(obj);
    if (key.release == EVT_KEY_BREAK(KEY_ENTER)) {
      etx_solid_bg(obj, COLOR_THEME_SECONDARY1_INDEX);
      createLabel(obj, key.label, COLOR_THEME_PRIMARY2_INDEX);
    } else {
      createLabel(obj, key.label, COLOR_THEME_SECONDARY1_INDEX);
    }
    y += FIELD_H;
  }

  // A key held while the tool closes must not press what comes next
  onClosing([=]() {
    if (touchDevice) lv_indev_wait_release(touchDevice);
  });
}

lv_obj_t* LuaKeyBar::createTouchObj(lv_obj_t* parent, const rect_t& rect)
{
  auto obj = lv_obj_create(parent);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE);
  lv_obj_set_pos(obj, rect.x, rect.y);
  lv_obj_set_size(obj, rect.w, rect.h);
  lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_ALL, this);
  return obj;
}

void LuaKeyBar::toggle()
{
  bool shown = left() == LCD_W - BAR_W;
  setPos(shown ? LCD_W - TAB_W : LCD_W - BAR_W, 0);
  lv_label_set_text_static(tabArrow, shown ? LV_SYMBOL_LEFT : LV_SYMBOL_RIGHT);
}

void LuaKeyBar::touch_cb(lv_event_t* e)
{
  auto bar = (LuaKeyBar*)lv_event_get_user_data(e);
  auto obj = lv_event_get_target(e);
  auto code = lv_event_get_code(e);

  if (code == LV_EVENT_PRESSED)
    bar->touchDevice = lv_indev_get_act();
  else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    bar->touchDevice = nullptr;

  if (obj == bar->tab) {
    if (code == LV_EVENT_CLICKED) bar->toggle();
    return;
  }
  if (lv_obj_get_parent(obj) != bar->panel) return;

  const auto& key = barKeys[lv_obj_get_index(obj)];
  if (key.press) {
    if (code == LV_EVENT_PRESSED) {
      luaPushEvent(key.press);
    } else if (code == LV_EVENT_LONG_PRESSED_REPEAT) {
      // At most one repeat waits: a slow script stops with the finger
      auto slot = luaGetEventSlot(key.press);
      if (slot) slot->event = key.press;
    }
  } else if (key.hold && code == LV_EVENT_LONG_PRESSED) {
    luaPushEvent(key.hold);
  } else if (code == (key.hold ? LV_EVENT_SHORT_CLICKED : LV_EVENT_CLICKED)) {
    luaPushEvent(key.release);
  }
}
