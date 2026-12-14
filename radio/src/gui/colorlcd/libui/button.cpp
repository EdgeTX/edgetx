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

#include "button.h"

#include "static.h"
#include "etx_lv_theme.h"

//-----------------------------------------------------------------------------

static void button_constructor(const lv_obj_class_t* class_p, lv_obj_t* obj)
{
  etx_btn_style(obj, LV_PART_MAIN);
}

// Must not be static - inherited by menu_button_class
const lv_obj_class_t button_class = {
    .base_class = &lv_btn_class,
    .constructor_cb = button_constructor,
    .destructor_cb = nullptr,
    .user_data = nullptr,
    .event_cb = nullptr,
    .width_def = LV_SIZE_CONTENT,
    .height_def = EdgeTxStyles::UI_ELEMENT_HEIGHT,
    .editable = LV_OBJ_CLASS_EDITABLE_INHERIT,
    .group_def = LV_OBJ_CLASS_GROUP_DEF_TRUE,
    .instance_size = sizeof(lv_btn_t),
};

static lv_obj_t* button_create(lv_obj_t* parent)
{
  return etx_create(&button_class, parent);
}

Button::Button(Window* parent, const rect_t& rect,
               std::function<uint8_t(void)> pressHandler) :
    ButtonBase(parent, rect, pressHandler, button_create)
{
}

//-----------------------------------------------------------------------------

ButtonBase::ButtonBase(Window* parent, const rect_t& rect,
                       std::function<uint8_t(void)> pressHandler,
                       LvglCreate objConstruct) :
    FormField(parent, rect, objConstruct ? objConstruct : lv_btn_create),
    pressHandler(std::move(pressHandler))
{
}

void ButtonBase::check(bool checked)
{
  if (!deleted()) {
    if (checked != this->checked()) {
      if (checked)
        lv_obj_add_state(lvobj, LV_STATE_CHECKED);
      else
        lv_obj_clear_state(lvobj, LV_STATE_CHECKED);
    }
  }
}

bool ButtonBase::checked() const
{
  return lv_obj_get_state(lvobj) & LV_STATE_CHECKED;
}

void ButtonBase::onPress() { check(pressHandler && pressHandler()); }

bool ButtonBase::onLongPress()
{
  if (longPressHandler) {
    check(longPressHandler());
    if (!deleted())
      lv_obj_clear_state(lvobj, LV_STATE_PRESSED);
    lv_indev_wait_release(lv_indev_get_act());
    return false;
  }
  return true;
}

void ButtonBase::onClicked() { onPress(); }

void ButtonBase::checkEvents()
{
  Window::checkEvents();
  if (checkHandler) checkHandler();
}

void ButtonBase::setCheckHandler(std::function<void(void)> handler)
{
  checkHandler = std::move(handler);
  if (checkHandler) checkHandler();
}

void ButtonBase::setPressHandler(std::function<uint8_t(void)> handler)
{
  pressHandler = std::move(handler);
}

//-----------------------------------------------------------------------------

TextButton::TextButton(Window* parent, const rect_t& rect, std::string text,
                       std::function<uint8_t(void)> pressHandler) :
    ButtonBase(parent, rect, pressHandler, button_create),
    text(std::move(text))
{
  label = etx_label_create(lvobj);
  lv_label_set_text(label, this->text.c_str());
  lv_obj_center(label);
}

void TextButton::setText(std::string value)
{
  if (value != text) {
    text = std::move(value);
    lv_label_set_text(label, text.c_str());
  }
}

void TextButton::setFont(FontIndex font)
{
  etx_font(label, font);
}

//-----------------------------------------------------------------------------

IconButton::IconButton(Window* parent, EdgeTxIcon icon, coord_t x, coord_t y,
                       std::function<uint8_t(void)> pressHandler) :
    ButtonBase(parent, {x, y, EdgeTxStyles::UI_ELEMENT_HEIGHT, EdgeTxStyles::UI_ELEMENT_HEIGHT}, pressHandler, button_create)
{
  padAll(PAD_ZERO);
  iconImage = new StaticIcon(this, 0, 0, icon, COLOR_THEME_SECONDARY1_INDEX);
  iconImage->center(EdgeTxStyles::UI_ELEMENT_HEIGHT - PAD_BORDER * 2, EdgeTxStyles::UI_ELEMENT_HEIGHT - PAD_BORDER * 2);
}

void IconButton::setIcon(EdgeTxIcon icon) { iconImage->setIcon(icon); }

//-----------------------------------------------------------------------------

MomentaryButton::MomentaryButton(Window* parent, const rect_t& rect, std::string text,
                       std::function<void(void)> pressHandler,
                       std::function<void(void)> releaseHandler) :
    FormField(parent, rect, button_create),
    pressHandler(std::move(pressHandler)),
    releaseHandler(std::move(releaseHandler)),
    text(std::move(text))
{
  label = etx_label_create(lvobj);
  lv_label_set_text(label, this->text.c_str());
  lv_obj_center(label);
}

bool MomentaryButton::customEventHandler(lv_event_code_t code, lv_event_t *e)
{
  switch (code) {
    case LV_EVENT_PRESSED:
      if (pressHandler)
        pressHandler();
      lv_obj_add_state(lvobj, LV_STATE_CHECKED);
      lv_obj_clear_state(lvobj, LV_STATE_PRESSED);
      return true;
    case LV_EVENT_RELEASED:
      if (releaseHandler)
        releaseHandler();
      lv_obj_clear_state(lvobj, LV_STATE_CHECKED);
      return true;
    default:
      return false;
  };
}

void MomentaryButton::setText(std::string value)
{
    if (value != text) {
        text = std::move(value);
        lv_label_set_text(label, text.c_str());
    }
}

void MomentaryButton::setFont(FontIndex font)
{
    etx_font(label, font);
}
