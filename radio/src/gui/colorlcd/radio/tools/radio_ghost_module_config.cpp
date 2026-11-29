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

#include "edgetx.h"
#include "telemetry/ghost.h"
#include "telemetry/ghost_menu.h"
#include "os/sleep.h"
#include "page.h"
#include "radio_tools.h"

class RadioGhostModuleConfig: public Page
{
 public:
  explicit RadioGhostModuleConfig(uint8_t moduleIdx);

 protected:
  uint8_t moduleIdx;

  void buildHeader(Window * window);
  void buildBody(Window * window);
  void init();

#if defined(HARDWARE_KEYS) && !defined(PCBPL18)
  void checkEvents() override;
  void onCancel() override;
  void onLongPressRTN() override;
  void doKeyShortcut(event_t) override {}
#endif
};

class GhostModuleConfigWindow : public Window
{
 public:
  GhostModuleConfigWindow(Window* parent, const rect_t& rect) :
      Window(parent, rect)
  {
    coord_t h = getFontHeight(FONT(L));

    for (int i = 0; i < GHST_MENU_LINES; i += 1) {
      menuLines[i][0] = new StaticText(
          this, {xOffset, yOffset + i * lineSpacing, LV_SIZE_CONTENT, h}, "",
          COLOR_THEME_PRIMARY1_INDEX, FONT(L));
      etx_txt_color(menuLines[i][0]->getLvObj(), COLOR_THEME_SECONDARY1_INDEX,
                    LV_PART_MAIN);
      etx_solid_bg(menuLines[i][0]->getLvObj(), COLOR_THEME_FOCUS_INDEX,
                   LV_STATE_USER_1);
      etx_txt_color(menuLines[i][0]->getLvObj(), COLOR_THEME_SECONDARY3_INDEX,
                    LV_STATE_USER_1);

      menuLines[i][1] = new StaticText(
          this, {xOffset2, yOffset + i * lineSpacing, LV_SIZE_CONTENT, h}, "",
          COLOR_THEME_PRIMARY1_INDEX, FONT(L));
      etx_txt_color(menuLines[i][1]->getLvObj(), COLOR_THEME_SECONDARY1_INDEX,
                    LV_PART_MAIN);
    }
  }

  static LAYOUT_SIZE_SCALED(xOffset, 140, 20)
  static LAYOUT_VAL_SCALED(yOffset, 20)
  static LAYOUT_SIZE_SCALED(xOffset2, 260, 140)
  static LAYOUT_VAL_SCALED(lineSpacing, 25)

 protected:
  StaticText* menuLines[GHST_MENU_LINES][2];

  void checkEvents() override
  {
    Window::checkEvents();

    for (uint8_t i = 0; i < GHST_MENU_LINES; i += 1) {
      menuLines[i][1]->setText("");

      if (reusableBuffer.ghostMenu.line[i].splitLine) {
        if (reusableBuffer.ghostMenu.line[i].lineFlags & (GHST_LINE_FLAGS_LABEL_SELECT | GHST_LINE_FLAGS_VALUE_SELECT)) {
          lv_obj_add_state(menuLines[i][0]->getLvObj(), LV_STATE_USER_1);
        } else {
          lv_obj_clear_state(menuLines[i][0]->getLvObj(), LV_STATE_USER_1);
        }

        if (reusableBuffer.ghostMenu.line[i].lineFlags & GHST_LINE_FLAGS_VALUE_SELECT) {
          menuLines[i][0]->setText(reusableBuffer.ghostMenu.line[i].menuText +
                                   reusableBuffer.ghostMenu.line[i].splitLine);
        } else {
          menuLines[i][0]->setText(reusableBuffer.ghostMenu.line[i].menuText);
          menuLines[i][1]->setText(reusableBuffer.ghostMenu.line[i].menuText +
                                   reusableBuffer.ghostMenu.line[i].splitLine);
        }
      } else {
        if (reusableBuffer.ghostMenu.line[i].lineFlags & GHST_LINE_FLAGS_VALUE_EDIT && BLINK_ON_PHASE)
          menuLines[i][0]->setText("");
        else
          menuLines[i][0]->setText(reusableBuffer.ghostMenu.line[i].menuText);

        if (reusableBuffer.ghostMenu.line[i].lineFlags & GHST_LINE_FLAGS_LABEL_SELECT)
          lv_obj_add_state(menuLines[i][0]->getLvObj(), LV_STATE_USER_1);
        else
          lv_obj_clear_state(menuLines[i][0]->getLvObj(), LV_STATE_USER_1);
      }
    }
  }
};

static void ghostmoduleconfig_cb(lv_event_t* e)
{
  RadioGhostModuleConfig* ghostmoduleconfig =
      (RadioGhostModuleConfig*)lv_event_get_user_data(e);
  if (!ghostmoduleconfig || ghostmoduleconfig->deleted()) return;

  uint32_t key = lv_event_get_key(e);

  switch (key) {
    case LV_KEY_LEFT:
      reusableBuffer.ghostMenu.buttonAction = GHST_BTN_JOYUP;
      reusableBuffer.ghostMenu.menuAction = GHST_MENU_CTRL_NONE;
      moduleState[EXTERNAL_MODULE].counter = GHST_MENU_CONTROL;
      break;
    case LV_KEY_RIGHT:
      reusableBuffer.ghostMenu.buttonAction = GHST_BTN_JOYDOWN;
      reusableBuffer.ghostMenu.menuAction = GHST_MENU_CTRL_NONE;
      moduleState[EXTERNAL_MODULE].counter = GHST_MENU_CONTROL;
      break;

    case LV_KEY_ENTER:
      reusableBuffer.ghostMenu.buttonAction = GHST_BTN_JOYPRESS;
      reusableBuffer.ghostMenu.menuAction = GHST_MENU_CTRL_NONE;
      moduleState[EXTERNAL_MODULE].counter = GHST_MENU_CONTROL;
      break;
  }
}

RadioGhostModuleConfig::RadioGhostModuleConfig(uint8_t moduleIdx) :
    Page(ICON_RADIO_TOOLS), moduleIdx(moduleIdx)
{
  setWindowFlag(NO_FOCUS | NO_SCROLL);

  init();
  buildHeader(header);
  buildBody(body);
  lv_group_add_obj(lv_group_get_default(), lvobj);
  lv_group_set_editing(lv_group_get_default(), true);
  lv_obj_add_event_cb(lvobj, ghostmoduleconfig_cb, LV_EVENT_KEY, this);
#if defined(TRIMS_EMULATE_BUTTONS)
  setHatsAsKeys(true);  // Use trim joysticks to operate menu (e.g. on NV14)
#endif
}

void RadioGhostModuleConfig::buildHeader(Window* window)
{
  header->setTitle("GHOST MODULE");
}

void RadioGhostModuleConfig::buildBody(Window* window)
{
  window->padAll(PAD_ZERO);
  new GhostModuleConfigWindow(window,
                              {0, 0, LCD_W, LCD_H - EdgeTxStyles::MENU_HEADER_HEIGHT - 5});
}

#if defined(HARDWARE_KEYS) && !defined(PCBPL18)
void RadioGhostModuleConfig::onCancel()
{
  reusableBuffer.ghostMenu.buttonAction = GHST_BTN_JOYLEFT;
  reusableBuffer.ghostMenu.menuAction = GHST_MENU_CTRL_NONE;
  moduleState[EXTERNAL_MODULE].counter = GHST_MENU_CONTROL;
}

void RadioGhostModuleConfig::onLongPressRTN()
{
  memclear(&reusableBuffer.ghostMenu, sizeof(reusableBuffer.ghostMenu));
  reusableBuffer.ghostMenu.buttonAction = GHST_BTN_NONE;
  reusableBuffer.ghostMenu.menuAction = GHST_MENU_CTRL_CLOSE;
  moduleState[EXTERNAL_MODULE].counter = GHST_MENU_CONTROL;
  sleep_ms(10);
  closeWindow();
#if defined(TRIMS_EMULATE_BUTTONS)
  setHatsAsKeys(false);  // switch trims back to normal
#endif
}

void RadioGhostModuleConfig::checkEvents()
{
  Page::checkEvents();

  if (reusableBuffer.ghostMenu.menuStatus ==
      GHST_MENU_STATUS_UNOPENED) {  // Handles situation where module is
                                    // plugged after tools start
    reusableBuffer.ghostMenu.buttonAction = GHST_BTN_NONE;
    reusableBuffer.ghostMenu.menuAction = GHST_MENU_CTRL_OPEN;
    moduleState[EXTERNAL_MODULE].counter = GHST_MENU_CONTROL;
  } else if (reusableBuffer.ghostMenu.menuStatus == GHST_MENU_STATUS_CLOSING) {
    sleep_ms(10);
    closeWindow();
#if defined(TRIMS_EMULATE_BUTTONS)
    setHatsAsKeys(false);  // switch trims back to normal
#endif
  }
}
#endif

void RadioGhostModuleConfig::init()
{
  memclear(&reusableBuffer.ghostMenu, sizeof(reusableBuffer.ghostMenu));
  strAppend((char *)&reusableBuffer.ghostMenu.line[1].menuText,
            STR_WAITING_FOR_MODULE, 0);
  reusableBuffer.ghostMenu.line[1].lineFlags = GHST_LINE_FLAGS_VALUE_EDIT;
  reusableBuffer.ghostMenu.buttonAction = GHST_BTN_NONE;
  reusableBuffer.ghostMenu.menuAction = GHST_MENU_CTRL_OPEN;
  moduleState[EXTERNAL_MODULE].counter = GHST_MENU_CONTROL;
}

static void run(const std::string&)
{
  new RadioGhostModuleConfig(EXTERNAL_MODULE);
}

const BuiltinTool radioGhostModuleConfig(STR_DEF(STR_GHOST_MODULE_CONFIG), []() { return isModuleGhost(EXTERNAL_MODULE); }, run);
