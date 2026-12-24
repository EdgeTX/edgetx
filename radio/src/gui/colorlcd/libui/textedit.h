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

#pragma once

#include "form.h"
#include "button.h"
#include "names.h"

class TextArea;

class TextEdit : public TextButton
{
 public:
  TextEdit(Window* parent, const rect_t& rect, char* text, uint8_t length,
           std::function<void(void)> updateHandler = nullptr);

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return std::string("TextEdit \"") + text + "\""; }
#endif

  void preview(bool edited, char* text, uint8_t length);
  void update();

  void setExcludedCharacters(const char* chars) { excludedChars = chars; }

  // Text shown when the value is empty (default "---")
  void setPlaceholder(const char* p);

  // Called after the value is committed with the keyboard "Enter" key
  // (in addition to the update handler). The "OK" key does not call it.
  void setEnterHandler(std::function<void(void)> handler)
  {
    enterHandler = std::move(handler);
  }

 protected:
  std::function<void(void)> updateHandler = nullptr;
  std::function<void(void)> enterHandler = nullptr;
  std::string excludedChars = "";
  std::string placeholder = "---";
  TextArea* edit = nullptr;
  char* text;
  uint8_t length;

  void openEdit();
};

class ModelTextEdit : public TextEdit
{
 public:
  ModelTextEdit(Window* parent, const rect_t& rect, char* value,
                uint8_t length, std::function<void(void)> updateHandler = nullptr);
};

// Edits a name of the model names store (names.h). Works on a copy: names
// live in the model arena, a pointer to one goes stale when any name or
// arena section changes.
class NameEdit : public TextEdit
{
 public:
  NameEdit(Window* parent, const rect_t& rect, NameKind kind, uint8_t index,
           uint8_t length, std::function<void(void)> updateHandler = nullptr);

 protected:
  char buf[NAME_MAX_LEN + 1] = {};
};

class ModelStringEdit : public TextEdit
{
 public:
  ModelStringEdit(Window* parent, const rect_t& rect, std::string value,
                  std::function<void(const char* s)> updateHandler);

  static constexpr int MAX_STR_EDIT_LEN = 255;

 protected:
  char txt[MAX_STR_EDIT_LEN+1];
};

class RadioTextEdit : public TextEdit
{
 public:
  RadioTextEdit(Window* parent, const rect_t& rect, char* value,
                uint8_t length);
};
