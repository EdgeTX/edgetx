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

#include "choice.h"
#include "form.h"
#include "numberedit.h"
#include "sourceref.h"

class SourceChoice;
class TextButton;

class SourceNumberEdit : public Window
{
 public:
  SourceNumberEdit(Window* parent, int32_t vmin, int32_t vmax,
                   std::function<ValueOrSource()> getValue,
                   std::function<void(const ValueOrSource&)> setValue,
                   LcdFlags textFlags = 0, int32_t voffset = 0,
                   int32_t vdefault = 0);

  void switchSourceMode();
  void setSuffix(const std::string& value);
  void setDisplayHandler(std::function<std::string(int value)> function);
  void setSourceDefault(const SourceRef& value) { sourceDefault = value; }

  void setFastStep(int value) { num_field->setFastStep(value); }
  void setAccelFactor(int value) { num_field->setAccelFactor(value); }

  void update();

  static LAYOUT_VAL_SCALED(SRC_BTN_W, 38)

 protected:
  SourceChoice* source_field = nullptr;
  NumberEdit* num_field = nullptr;
  FormField* act_field = nullptr;
  TextButton* m_srcBtn = nullptr;

  int32_t vmin;
  int32_t vmax;
  SourceRef sourceDefault;
  std::function<ValueOrSource()> getValue;
  std::function<void(const ValueOrSource&)> setValue;
  int32_t voffset;

  void delayedInit() override;

  bool isSource();
  void setNumber(int32_t value);
  void setSource(const SourceRef& source);
};
