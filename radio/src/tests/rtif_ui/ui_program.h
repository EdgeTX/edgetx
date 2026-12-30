/*
 * Copyright (C) EdgeTX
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

// The UI role as a program without a window. Its tasks are coroutines: a step
// is one millisecond, see tests/rt_host/os_stepped.h. It can only start once,
// so every test runs in a process of its own.

#include <stdint.h>

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "lvgl/lvgl.h"
#include "tests/rtif_ui/ui_sounds.h"

// Raw values of the analog inputs, 0 to 4095, at the start 2048, the throttle 0
extern std::array<uint16_t, 20> uiAnalogs;

// Keys that only the UI reads, as readKeys(). simuSetKey() presses one of the
// RT.
extern uint32_t uiHostKeys;

// In place of fsync(), at the start the function itself
extern std::function<int(int fd)> uiFsync;

// Evaluates an expression as a Lua widget does
int luaValue(const char* expression);

// Whether a label below the splash screen has this text
bool uiShows(const char* text);
// Whether one line of such a label is this text
bool uiShowsLine(const char* line);
// Whether a warning with this title waits for the user
bool uiWarns(const char* title);
// The button with this text, nullptr: not on the screen
lv_obj_t* uiButton(const char* text);
// Whether a menu has this line, and its centre
bool uiFindLine(const char* text, lv_point_t& centre);

// Text of the notice at the top of the screen, empty: none
std::string uiBanner();

class UiProgram
{
 public:
  // Works on a copy of the directory "settings"
  UiProgram();
  ~UiProgram();
  UiProgram(const UiProgram&) = delete;
  UiProgram& operator=(const UiProgram&) = delete;

  void start();
  // False: a dialog waits, or it takes too long
  bool startToMainView();

  void step();
  void run(uint32_t ms);
  // Ends the program as closing the window does. Returns the time in ms, or -1
  // if it has not ended within limitMs.
  int stop(uint32_t limitMs);
  // Touches a point, or the centre of an object
  void touch(lv_point_t point);
  void touch(lv_obj_t* obj);

  // Runs func in a task of its own and returns when it has ended
  void call(std::function<void()> func);

  // Returns true if done() became true within limitMs
  template <class Done>
  bool runUntil(uint32_t limitMs, Done done)
  {
    while (!done()) {
      if (!limitMs--) return false;
      step();
    }
    return true;
  }

  const std::string& dir() const { return dir_; }
  // Before the start: the settings get a directory of their own, with a copy
  void separateSettings();
  // Where the program writes the settings
  std::string settingsDir() const { return dir_ + settings_; }
  // The text of a file in MODELS, and of the radio settings
  std::string modelFile(const char* name) const;
  std::string radioFile() const;
  // As the menu does it, in a task of its own
  void selectModel(const char* name, bool alarms = true);
  // The settings are those of the current model
  void selectCopy();

 private:
  std::string read(const std::string& path) const;

  std::string dir_;
  std::string settings_;  // below dir_, empty: the same
};
