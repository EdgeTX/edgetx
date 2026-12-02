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

#include "textedit.h"

#include "keyboard_text.h"
#include "myeeprom.h"
#include "storage/storage.h"
#include "dialog.h"
#include "etx_lv_theme.h"

#if defined(HARDWARE_KEYS)
#include "menu.h"
#endif

class TextArea : public FormField
{
 public:
  TextArea(Window* parent, const rect_t& rect, char* value, uint8_t length,
           std::function<void()> changeHandler) :
      FormField(parent, rect, etx_textarea_create),
      value(value), length(length),
      changeHandler(changeHandler)
  {
    setWindowFlag(NO_FOCUS | IS_EDIT_WINDOW);

    lv_textarea_set_max_length(lvobj, length);
    setFocusHandler([=](bool focus) {
      if (!focus && editMode)
        Keyboard::hideKeyboard();
    });

    lv_obj_add_event_cb(lvobj, TextArea::onReady, LV_EVENT_READY, this);

    update();
  }

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return "TextArea"; }
#endif

  void update()
  {
    // value may not be null-terminated
    std::string txt(value, length);
    lv_textarea_set_text(lvobj, txt.c_str());
  }

  void openKeyboard()
  {
    // Move to default active group
    lv_group_add_obj(lv_group_get_default(), lvobj);
    update();
    show();
    lv_group_focus_obj(lvobj);
    TextKeyboard::open(this);
    setEditMode(true);
  }

  void setEnterHandler(std::function<void()> handler)
  {
    enterHandler = std::move(handler);
  }

  void setPlaceholder(const std::string& p)
  {
    lv_textarea_set_placeholder_text(lvobj, p.c_str());
  }

  void setExcludedChars(std::string& excludedChars) {
    if (excludedChars.size() > 0) {
      allowedChars = "";
      for (char c = ' '; c <= '~'; c += 1) {
        if (excludedChars.find(c) == std::string::npos)
          allowedChars += c;
      }
      lv_textarea_set_accepted_chars(lvobj, allowedChars.c_str());
    } else {
      lv_textarea_set_accepted_chars(lvobj, nullptr);
    }
  }

 protected:
  char* value;
  uint8_t length;
  std::function<void()> changeHandler = nullptr;
  std::function<void()> enterHandler = nullptr;
  std::string allowedChars;

  // For a one-line text area, the keyboard "Enter" key sends LV_EVENT_READY
  // to the text area only. The "OK" key sends it to the keyboard first, which
  // closes the keyboard and ends edit mode, then to the text area. So a READY
  // received while still in edit mode can only come from the "Enter" key.
  static void onReady(lv_event_t* e)
  {
    auto ta = (TextArea*)lv_event_get_user_data(e);
    if (!ta || !ta->editMode) return;
    auto handler = ta->enterHandler;
    // Commit the value and close the keyboard, as the "OK" key does
    Keyboard::hideKeyboard();
    if (handler) handler();
  }

  void trim()
  {
    for (int i = length - 1; i >= 0; i--) {
      if (value[i] == ' ' || value[i] == '\0')
        value[i] = '\0';
      else
        break;
    }
  }

  void changeEnd() override
  {
    setEditMode(false);
    hide();

    // Clear extra focus outline setting from parent field
    lv_obj_clear_state(parent->getLvObj(), LV_STATE_USER_1);

    // Move back to parent group
    lv_group_add_obj((lv_group_t*)lv_obj_get_group(parent->getLvObj()), lvobj);

    auto text = lv_textarea_get_text(lvobj);
    if (strncmp(value, text, length) != 0) {
      strncpy(value, text, length);
      trim();
      if (changeHandler) changeHandler();
    }
  }
};

/*
  The lv_textarea object is slow. To avoid too much overhead on views with multiple
  edit fields, the text area is initially displayed as a button. When the button
  is pressed, a text area object is created over the top of the button in order
  to edit the value.
*/
TextEdit::TextEdit(Window* parent, const rect_t& rect, char* text,
                               uint8_t length,
                               std::function<void(void)> updateHandler) :
    TextButton(parent, rect, "", [=]() {
      openEdit();
      return 0;
    }),
    updateHandler(updateHandler), text(text), length(length)
{
  // Extra focus outline setting to show outline border around TextArea
  etx_obj_add_style(lvobj, styles->outline, LV_PART_MAIN | LV_STATE_USER_1);
  etx_obj_add_style(lvobj, styles->outline_color_focus, LV_PART_MAIN | LV_STATE_USER_1);

  if (rect.w == 0) setWidth(EdgeTxStyles::EDIT_FLD_WIDTH);

  update();
  lv_obj_align(label, LV_ALIGN_OUT_LEFT_MID, 0, PAD_TINY);
}

void TextEdit::update()
{
  if (text[0]) {
    std::string s(text, length);
    setText(s);
  } else {
    setText(placeholder);
  }
}

void TextEdit::setPlaceholder(const char* p)
{
  placeholder = p ? p : "";
  if (edit) edit->setPlaceholder(placeholder);
  update();
}

void TextEdit::openEdit()
{
  if (edit == nullptr) {
    edit = new TextArea(this,
                        {-(PAD_MEDIUM + PAD_BORDER), -(PAD_TINY + PAD_BORDER),
                          lv_obj_get_width(lvobj), lv_obj_get_height(lvobj)},
                        text, length,
                        [=]() {
                          update();
                          if (updateHandler) updateHandler();
                        });
  }
  // Show focus outline around this field since TextArea will be clipped
  lv_obj_add_state(lvobj, LV_STATE_USER_1);
  edit->setPlaceholder(placeholder);
  edit->setEnterHandler(enterHandler);
  edit->setExcludedChars(excludedChars);
  edit->openKeyboard();
}

void TextEdit::preview(bool edited, char* text, uint8_t length)
{
  setWindowFlag(NO_FOCUS | NO_CLICK);

  edit = new TextArea(this,
                      {-(PAD_MEDIUM + PAD_BORDER), -(PAD_TINY + PAD_BORDER), width(), height()},
                      text, length, nullptr);
  edit->setPlaceholder(placeholder);
  edit->setWindowFlag(NO_CLICK);
  lv_group_focus_obj(edit->getLvObj());
  // Show focus outline around this field since TextArea will be clipped
  lv_obj_add_state(lvobj, LV_STATE_USER_1);
  lv_obj_add_state(edit->getLvObj(), LV_STATE_FOCUSED);
  if (edited) lv_obj_add_state(edit->getLvObj(), LV_STATE_EDITED);
}

ModelTextEdit::ModelTextEdit(Window* parent, const rect_t& rect, char* value,
                             uint8_t length, std::function<void(void)> updateHandler) :
    TextEdit(parent, rect, value, length,
             [=]() {
               if (updateHandler) updateHandler();
               storageDirty(EE_MODEL);
             })
{
}

NameEdit::NameEdit(Window* parent, const rect_t& rect, NameKind kind,
                   uint8_t index, uint8_t length,
                   std::function<void(void)> updateHandler) :
    TextEdit(parent, rect, buf, length, [=]() {
      if (!nameSet(kind, index, buf, length))
        new MessageDialog(STR_WARNING, STR_MODEL_MEMORY_FULL);
      storageDirty(EE_MODEL);
      if (updateHandler) updateHandler();
    })
{
  strncpy(buf, nameGet(kind, index), length);
  update();
}

ModelStringEdit::ModelStringEdit(Window* parent, const rect_t& rect, std::string value,
                                 std::function<void(const char* s)> updateHandler) :
    TextEdit(parent, rect, txt, MAX_STR_EDIT_LEN,
             [=]() {
               if (updateHandler) updateHandler(txt);
               storageDirty(EE_MODEL);
             })
{
  strncpy(txt, value.c_str(), length);
  update();
}

RadioTextEdit::RadioTextEdit(Window* parent, const rect_t& rect, char* value,
                             uint8_t length) :
    TextEdit(parent, rect, value, length,
             []() { storageDirty(EE_GENERAL); })
{
}
