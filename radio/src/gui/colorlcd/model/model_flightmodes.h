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

class TextButton;

class ModelFlightModesPage : public PageGroupItem
{
 public:
  ModelFlightModesPage(const PageDef& pageDef);

  void build(Window* window) override;

 protected:
  TextButton* trimCheck = nullptr;

  // Line focused after a rebuild: a flight mode, or the "+" button
  static constexpr int FOCUS_ADD = -1;
  int focusIndex = 0;
  bool isRebuilding = false;

  void rebuild(Window* window);
  void editFlightMode(Window* window, uint8_t index);
  void checkEvents() override;
};
