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
#include "switchchoice.h"

#include <algorithm>

#include "menu.h"
#include "menutoolbar.h"
#include "edgetx.h"

class SwitchChoiceMenuToolbar : public MenuToolbar
{
 public:
  SwitchChoiceMenuToolbar(SwitchChoice* choice, Menu* menu) :
      MenuToolbar(choice, menu, 2)
  {
    addTypes(CHAR_SWITCH, bit(SWITCH_TYPE_SWITCH) | bit(SWITCH_TYPE_MULTIPOS),
             STR_MENU_SWITCHES);
    addTypes(CHAR_TRIM, bit(SWITCH_TYPE_TRIM), STR_MENU_TRIMS);
    addTypes("LS", bit(SWITCH_TYPE_LOGICAL), STR_MENU_LOGICAL_SWITCHES);
    addTypes("FM", bit(SWITCH_TYPE_FLIGHT_MODE), STR_FLIGHT_MODE);
    addTypes(CHAR_TELEMETRY, bit(SWITCH_TYPE_SENSOR), STR_MENU_TELEMETRY);
    addTypes(CHAR_FUNCTION,
             bit(SWITCH_TYPE_ON) | bit(SWITCH_TYPE_ONE) |
                 bit(SWITCH_TYPE_TELEMETRY) | bit(SWITCH_TYPE_RADIO_ACTIVITY) |
#if defined(DEBUG_LATENCY)
                 bit(SWITCH_TYPE_LATENCY_TOGGLE) |
#endif
                 bit(SWITCH_TYPE_TRAINER),
             STR_MENU_OTHER);

    if ((nxtBtnPos > filterColumns) && choice->isValueAvailable &&
        choice->isValueAvailable(0))
      addButton(STR_SELECT_MENU_CLR, 0, 0, nullptr, nullptr, true);

    invertBtn = new MenuToolbarButton(this, {0, 0, LV_PCT(100), 0},
                                      STR_SELECT_MENU_INV);
    invertBtn->check(choice->inverted);
    lv_obj_align(invertBtn->getLvObj(), LV_ALIGN_BOTTOM_MID, 0, 0);

    invertBtn->setPressHandler([=]() {
      lv_obj_clear_state(invertBtn->getLvObj(), LV_STATE_FOCUSED);
      invertChoice();
      return choice->inverted;
    });
  }

  void invertChoice()
  {
    SwitchChoice* switchChoice = (SwitchChoice*)choice;
    switchChoice->inverted = !switchChoice->inverted;
    auto idx = menu->selection();
    switchChoice->fillMenu(menu, filter);
    menu->select(idx);
    invertBtn->check(switchChoice->inverted);
  }

  void longPress()
  {
    lv_indev_t* indev = lv_indev_get_act();
    if (indev->driver->type == LV_INDEV_TYPE_KEYPAD) {
      invertChoice();
    }
  }

 protected:
  MenuToolbarButton* invertBtn = nullptr;

  static constexpr uint32_t bit(uint8_t type) { return 1u << type; }

  // Button to show only some types of switches, and NONE
  void addTypes(const char* picto, uint32_t types, const char* title)
  {
    SwitchChoice* switchChoice = (SwitchChoice*)choice;
    types |= bit(SWITCH_TYPE_NONE);
    addButton(picto, 1, switchChoice->getMax(), [=](int16_t index) {
      return (types & bit(switchChoice->switches[abs(index)].type)) != 0;
    }, title);
  }
};

bool SwitchChoice::onLongPress()
{
  SwitchRef swtch = getSwitchRef();
  swtch.flags ^= SWITCH_FLAG_INVERTED;
  if (!swtch.isNone() && isAvailable(swtch)) {
    setSwitchRef(swtch);
    update();
  }
  return true;
}

// Called by the menu
void SwitchChoice::setValue(int value)
{
  SwitchRef swtch = switches[value];
  if (inverted && !swtch.isNone()) swtch.flags = SWITCH_FLAG_INVERTED;
  setSwitchRef(swtch);
  update();
}

int SwitchChoice::getIntValue() const
{
  return getMenuIndex(getSwitchRef());
}

int SwitchChoice::getMenuIndex(const SwitchRef& swtch) const
{
  SwitchRef plain = swtch;
  plain.flags = 0;
  auto it = std::find(switches.begin(), switches.end(), plain);
  return it != switches.end() ? it - switches.begin() : 0;
}

void SwitchChoice::openMenu()
{
  setEditMode(true);  // this needs to be done first before menu is created.

  switches.clear();
  SwitchRef swtch = {};
  do {
    switches.push_back(swtch);
  } while (nextSwitch(swtch));
  vmax = switches.size() - 1;

  auto menu = new Menu();
  if (menuTitle) menu->setTitle(menuTitle);

  inverted = getSwitchRef().isInverted();

  auto tb = new SwitchChoiceMenuToolbar(this, menu);
  menu->setToolbar(tb);

  menu->setLongPressHandler([=]() { tb->invertChoice(); });

#if defined(AUTOSWITCH)
  menu->setWaitHandler([=]() {
    SwitchRef moved = getMovedSwitch();
    // Releasing a toggle switch does not count
    if (moved.type == SWITCH_TYPE_SWITCH && moved.modifier == SWITCH_HW_UP &&
        IS_CONFIG_TOGGLE(moved.index))
      return;
    if (!moved.isNone() && isAvailable(moved)) {
      tb->resetFilter();
      menu->select(getIndexFromValue(getMenuIndex(moved)));
    }
  });
#endif

  // fillMenu(menu); - called by MenuToolbar

  menu->onClosing([=]() { setEditMode(false); });
}

std::string SwitchChoice::getLabelText()
{
  SwitchRef swtch = getSwitchRef();
  if (isAvailable && !isAvailable(swtch))
    return std::to_string(0);  // we will fix this later
  return getSwitchPositionName(swtch);
}

void SwitchChoice::setAvailableHandler(std::function<bool(const SwitchRef&)> handler)
{
  isAvailable = std::move(handler);
}

SwitchChoice::SwitchChoice(Window* parent, const rect_t& rect,
                           std::function<SwitchRef()> getValue,
                           std::function<void(const SwitchRef&)> setValue) :
    Choice(parent, rect, 0, 0, [=]() { return (int)getValue().toUint32(); },
           nullptr, STR_SWITCH),
    getSwitchRef(getValue),
    setSwitchRef(setValue)
{
  // Called with the position in the menu, negative to test the inverted switch
  auto menuSwitch = [=](int index, bool invert) {
    SwitchRef swtch = switches[abs(index)];
    if (invert && !swtch.isNone()) swtch.flags = SWITCH_FLAG_INVERTED;
    return swtch;
  };
  setTextHandler([=](int index) {
    return std::string(getSwitchPositionName(menuSwitch(index, inverted)));
  });
  Choice::setAvailableHandler([=](int index) { return isAvailable(menuSwitch(index, index < 0)); });

  setAvailableHandler(isSwitchAvailableInMixes);
}
