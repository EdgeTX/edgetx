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

#include "edgetx.h"
#include "pagegroup.h"

class ModelCurvesPage : public PageGroupContent
{
 public:
  ModelCurvesPage(Window* parent);

  static void pushEditCurve(int index, const SourceRef& source);

  virtual void build() override;

  static LAYOUT_ORIENTATION(PER_ROW, 3, 2)

 protected:
  uint8_t focusIndex = -1;
  ButtonBase* addButton = nullptr;

  void rebuild();
  void editCurve(uint8_t curve);
  void presetMenu(uint8_t index);
  void plusPopup();
  void newCV(bool presetCV);
};
