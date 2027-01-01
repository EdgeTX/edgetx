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

#include "tests/rtif_ui/ui_program.h"

#include <gtest/gtest.h>
#include <stdlib.h>

#include <filesystem>
#include <fstream>
#include <sstream>

#include "edgetx.h"
#include "lua/lua_states.h"
#include "os/task.h"
#include "os/time.h"
#include "storage/sdcard_common.h"
#include "storage/storage.h"
#include "targets/simu/simulib.h"
#include "tests/rt_host/os_stepped.h"

namespace fs = std::filesystem;

// The program does not free its data at the end
extern "C" const char* __asan_default_options() { return "detect_leaks=0"; }

extern "C" {
#include "lauxlib.h"
}

// ---- What the simulator window and the native tasks provide otherwise

std::array<uint16_t, 20> uiAnalogs;

uint16_t simuGetAnalog(uint8_t idx) { return uiAnalogs[idx]; }
void simuQueueAudio(const uint8_t*, uint32_t) {}
void simuTrace(const char*) {}
void simuLcdNotify() { lcdFlushed(); }
void task_shutdown_all() {}

extern "C" int __real_fsync(int fd);
std::function<int(int)> uiFsync = __real_fsync;
extern "C" int __wrap_fsync(int fd) { return uiFsync(fd); }

uint32_t uiHostKeys;
extern "C" uint32_t __real__Z8readKeysv();
extern "C" uint32_t __wrap__Z8readKeysv()
{
  return __real__Z8readKeysv() | uiHostKeys;
}

// ---- UiProgram

UiProgram::UiProgram()
{
  char name[] = "/tmp/rtif-ui-XXXXXX";
  dir_ = mkdtemp(name);
  uiAnalogs.fill(2048);
  uiAnalogs[2] = 0;  // the throttle, otherwise a dialog opens
  fs::copy(RTIF_UI_SETTINGS_DIR, dir_, fs::copy_options::recursive);
}

UiProgram::~UiProgram() { fs::remove_all(dir_); }

void UiProgram::separateSettings()
{
  settings_ = "/settings";
  fs::copy(RTIF_UI_SETTINGS_DIR, settingsDir(), fs::copy_options::recursive);
}

void UiProgram::start()
{
  simuInit();
  simuFatfsSetPaths(dir_.c_str(),
                    settings_.empty() ? nullptr : settingsDir().c_str());
  simuStart();
}

bool UiProgram::startToMainView()
{
  start();
  return runUntil(20000, simuIsBootComplete);
}

void UiProgram::step()
{
  steppedRun();
  uiSoundsStep();
}

static std::function<void()> taskFunc;

void UiProgram::call(std::function<void()> func)
{
  static task_handle_t handle;
  static bool ended;
  ended = false;
  taskFunc = func;
  auto task = [] {
    taskFunc();
    ended = true;
  };
  task_create(&handle, task, "test", nullptr, 0, 0);
  while (!ended) step();
}

void UiProgram::run(uint32_t ms)
{
  while (ms--) step();
}

static bool hasEnded;

// The last function of the main loop
void customShutdownActions() { hasEnded = true; }

int UiProgram::stop(uint32_t limitMs)
{
  const uint32_t startMs = time_get_ms();
  simuStop();
  const bool ok = runUntil(limitMs, [] { return hasEnded; });
  return ok ? time_get_ms() - startMs : -1;
}

void UiProgram::touch(lv_point_t point)
{
  simuTouchDown(point.x, point.y);
  run(200);
  simuTouchUp();
  run(200);
}

void UiProgram::touch(lv_obj_t* obj)
{
  ASSERT_TRUE(obj);
  lv_area_t area;
  lv_obj_get_coords(obj, &area);
  touch({lv_coord_t((area.x1 + area.x2) / 2),
         lv_coord_t((area.y1 + area.y2) / 2)});
}

std::string UiProgram::modelFile(const char* name) const
{
  return read(settingsDir() + "/MODELS/" + name);
}

std::string UiProgram::radioFile() const
{
  return read(settingsDir() + "/RADIO/radio.yml");
}

std::string UiProgram::read(const std::string& path) const
{
  std::ifstream file(path);
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

void UiProgram::selectModel(const char* name, bool alarms)
{
  call([=] {
    storageFlushCurrentModel();
    storageCheck(true);
    strncpy(g_eeGeneral.currModelFilename, name, LEN_MODEL_FILENAME);
    ASSERT_FALSE(loadModel(name, alarms));
  });
}

void UiProgram::selectCopy()
{
  fs::copy(dir_ + "/MODELS/" + g_eeGeneral.currModelFilename,
           dir_ + "/MODELS/model9.yml");
  selectModel("model9.yml", false);
}

// The first label for whose text matches() is true
template <class Matches>
static lv_obj_t* findLabel(lv_obj_t* obj, Matches matches)
{
  if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return nullptr;
  if (lv_obj_has_class(obj, &lv_label_class) &&
      matches(std::string(lv_label_get_text(obj))))
    return obj;
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); i++)
    if (lv_obj_t* label = findLabel(lv_obj_get_child(obj, i), matches))
      return label;
  return nullptr;
}

static lv_obj_t* findText(const char* text)
{
  return findLabel(lv_scr_act(),
                   [=](const std::string& label) { return label == text; });
}

bool uiShows(const char* text) { return findText(text); }

bool uiShowsLine(const char* line)
{
  const std::string whole = std::string("\n") + line + "\n";
  return findLabel(lv_scr_act(), [&](const std::string& label) {
    return ("\n" + label + "\n").find(whole) != std::string::npos;
  });
}

bool uiWarns(const char* title)
{
  return uiShows((std::string(title) + "\n" + STR_WARNING).c_str());
}

lv_obj_t* uiButton(const char* text)
{
  lv_obj_t* label = findText(text);
  return label ? lv_obj_get_parent(label) : nullptr;
}

static bool findLine(lv_obj_t* obj, const char* text, lv_point_t& centre)
{
  if (lv_obj_has_class(obj, &lv_table_class)) {
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    lv_coord_t y = area.y1;
    for (uint16_t row = 0; row < lv_table_get_row_cnt(obj); row++) {
      const lv_coord_t height = ((lv_table_t*)obj)->row_h[row];
      centre = {lv_coord_t((area.x1 + area.x2) / 2),
                lv_coord_t(y + height / 2)};
      const char* cell = lv_table_get_cell_value(obj, row, 0);
      if (cell && !strcmp(cell, text)) return true;
      y += height;
    }
  }
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); i++)
    if (findLine(lv_obj_get_child(obj, i), text, centre)) return true;
  return false;
}

bool uiFindLine(const char* text, lv_point_t& centre)
{
  return findLine(lv_scr_act(), text, centre);
}

std::string uiBanner()
{
  lv_obj_t* banner = lv_obj_get_child(lv_layer_sys(), 0);
  if (!banner || lv_obj_has_flag(banner, LV_OBJ_FLAG_HIDDEN)) return "";
  EXPECT_FALSE(lv_obj_has_flag(banner, LV_OBJ_FLAG_CLICKABLE));
  EXPECT_EQ(lv_obj_get_y(banner), 0);
  EXPECT_LT(lv_obj_get_width(banner), LCD_W);
  return lv_label_get_text(banner);
}

int luaValue(const char* expression)
{
  const std::string code = std::string("return ") + expression;
  EXPECT_EQ(luaL_dostring(lsWidgets, code.c_str()), 0);
  const int value = lua_tointeger(lsWidgets, 1);  // the first result
  lua_settop(lsWidgets, 0);
  return value;
}
