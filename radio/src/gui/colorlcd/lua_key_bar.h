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

#include "window.h"

// Touch keys for Lua tools that read key events, for radios without keys.
// The layout is for 1280x720. Panel, keys and tab are plain LVGL objects: a
// Window passes clicks on to its parent, and the script would get a tap.
class LuaKeyBar : public Window
{
 public:
  explicit LuaKeyBar(Window* parent);

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return "LuaKeyBar"; }
#endif

 protected:
  lv_obj_t* tab = nullptr;
  lv_obj_t* tabArrow = nullptr;
  lv_obj_t* panel = nullptr;
  lv_indev_t* touchDevice = nullptr;  // set while the bar is touched

  lv_obj_t* createTouchObj(lv_obj_t* parent, const rect_t& rect);
  void toggle();

  static void touch_cb(lv_event_t* e);
};
