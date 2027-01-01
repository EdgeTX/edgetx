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

#include "mainwindow.h"

#include "board.h"
#include "debug.h"
#include "edgetx.h"
#include "keyboard_base.h"
#include "layout.h"
#include "LvglWrapper.h"
#include "etx_lv_theme.h"
#include "view_main.h"

#include "os/sleep.h"
#include "os/time.h"
#include "sdcard.h"

#if defined(RT_UPDATE)
#include "rt_update.h"
#endif

MainWindow* MainWindow::_instance = nullptr;

MainWindow* MainWindow::instance()
{
  if (!_instance) _instance = new MainWindow();
  return _instance;
}

MainWindow::MainWindow() : Window(nullptr, {0, 0, LCD_W, LCD_H})
{
  setWindowFlag(OPAQUE);

  etx_solid_bg(lvobj);

#if LV_USE_BIDI
  // LVGL's default base direction is LTR, which splits right-to-left text
  // into one run per word and shows the words in reverse order. With AUTO,
  // each text object takes its direction from its first strong character
  // (Arabic/Hebrew RTL, everything else LTR). base_dir is inherited, and
  // AUTO doesn't mirror flex/grid layouts (only RTL does).
  // text_align LEFT keeps unaligned text where it is today; with AUTO, LVGL
  // would right-align RTL text.
  lv_obj_t* roots[] = {lvobj, lv_layer_top(), lv_layer_sys()};
  for (auto root : roots) {
    lv_obj_set_style_base_dir(root, LV_BASE_DIR_AUTO, LV_PART_MAIN);
    lv_obj_set_style_text_align(root, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
  }
#endif
}

void MainWindow::emptyTrash()
{
  for (auto window : trash) {
    delete window;
  }
  trash.clear();
}

void MainWindow::run(bool trash)
{
#if defined(RTIF_ROLE_UI)
  rtifUiPoll();
#endif
#if defined(RT_UPDATE)
  rtUpdatePoll();
#endif
  LvglWrapper::instance()->run();

#if defined(DEBUG_WINDOWS)
  auto start = time_get_ms();
#endif

  if (widgetRefreshEnable)
    ViewMain::refreshWidgets();

  auto opaque = Window::firstOpaque();
  if (opaque) {
    opaque->checkEvents();
  }

  auto copy = children;
  for (auto child : copy) {
    if (!child->deleted() && child->isBubblePopup()) {
      child->checkEvents();
    }
  }

  if (trash)
    emptyTrash();

#if defined(DEBUG_WINDOWS)
  auto delta = time_get_ms() - start;
  if (delta > 10) {
    TRACE_WINDOWS("MainWindow::run took %dms", delta);
  }
#endif
}

void MainWindow::shutdown()
{
  // Called when USB is connected in SD card mode

  // Delete main view screens
  LayoutFactory::deleteCustomScreens();

  // clear layer stack first
  for (Window* w = Window::topWindow(); w; w = Window::topWindow())
    w->closeWindow();

  clear();
  emptyTrash();

  backgroundBitmap = nullptr;
}

bool MainWindow::setBackgroundImage(std::string& fileName)
{
  if (fileName.empty()) return false;

  // ensure you delete old bitmap
  if (backgroundBitmap != nullptr) {
    backgroundBitmap->removeCanvas();
    delete backgroundBitmap;
  }

  // Try to load bitmap.
  backgroundBitmap = BitmapBuffer::loadBackground(fileName.c_str());

  if (backgroundBitmap) {
    lv_obj_move_background(backgroundBitmap->addCanvas(this));
    return true;
  }

  return false;
}

// Note: windows closed while blocked are not destroyed until control returns
// to the top-level loop. Callers poll the closed window (e.g. dialog->deleted())
// and outer stack frames may still reference it.
void MainWindow::blockUntilClose(bool checkPwr, std::function<bool(void)> closeCondition, bool isError)
{
#if defined(RTIF_ROLE_UI)
  checkPwr = true;  // tells only the end of the program
#endif

  // reset input devices to avoid
  // RELEASED/CLICKED to be called in a loop
  lv_indev_reset(nullptr, nullptr);

  if (isError) {
    // refresh screen and turn backlight on
    backlightEnable(BACKLIGHT_LEVEL_MAX);
    // On startup error wait for power button to be released
    while (pwrPressed()) {
      WDG_RESET();
      run(false);
      sleep_ms(10);
    }
  }

  while (!closeCondition()) {
    if (checkPwr) {
      auto check = pwrCheck();
      if (check == e_power_off) {
        boardOff();
#if defined(SIMU)
        return;
#endif
      } else if (check == e_power_press) {
        WDG_RESET();
        sleep_ms(1);
        continue;
      }
    }

    resetBacklightTimeout();
    if (isError)
      backlightEnable(BACKLIGHT_LEVEL_MAX);
    else
      checkBacklight();

    WDG_RESET();

    run(false);

    // state functions only (touch / key lock, backlight, volume)
    evalUISpecialFunctions(false);

    sleep_ms(10);
  }
}
