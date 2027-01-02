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

#include "sourcechoice.h"

#include <algorithm>

#include "menu.h"
#include "menutoolbar.h"
#include "edgetx.h"

class SourceChoiceMenuToolbar : public MenuToolbar
{
 public:
  SourceChoiceMenuToolbar(SourceChoice* choice, Menu* menu) :
      MenuToolbar(choice, menu, FILTER_COLUMNS)
  {
    addTypes(CHAR_INPUT, bit(SOURCE_TYPE_INPUT), STR_MENU_INPUTS);
#if defined(LUA_MODEL_SCRIPTS)
    if (modelCustomScriptsEnabled())
      addTypes(CHAR_LUA, bit(SOURCE_TYPE_LUA), STR_MENU_LUA);
#endif
    addTypes(CHAR_STICK,
             bit(SOURCE_TYPE_STICK) | bit(SOURCE_TYPE_IMU) |
                 bit(SOURCE_TYPE_SPACEMOUSE),
             STR_MENU_STICKS);
    addTypes(CHAR_POT, bit(SOURCE_TYPE_POT), STR_MENU_POTS);
    addTypes(CHAR_FUNCTION,
             bit(SOURCE_TYPE_MIN) | bit(SOURCE_TYPE_MAX) |
                 bit(SOURCE_TYPE_LIGHT) | bit(SOURCE_TYPE_VOICE) |
                 bit(SOURCE_TYPE_TX_VOLTAGE) | bit(SOURCE_TYPE_TX_BATTERY) |
                 bit(SOURCE_TYPE_TX_TIME) | bit(SOURCE_TYPE_TX_GPS) |
                 bit(SOURCE_TYPE_TIMER),
             STR_MENU_OTHER);
#if defined(HELI)
    if (modelHeliEnabled())
      addTypes(CHAR_CYC, bit(SOURCE_TYPE_HELI), STR_MENU_HELI);
#endif
    addTypes(CHAR_TRIM, bit(SOURCE_TYPE_TRIM), STR_MENU_TRIMS);
    addTypes(CHAR_SWITCH,
             bit(SOURCE_TYPE_SWITCH) | bit(SOURCE_TYPE_CUSTOM_SWITCH_GROUP),
             STR_MENU_SWITCHES);
    if (modelLSEnabled())
      addTypes("LS", bit(SOURCE_TYPE_LOGICAL_SWITCH), STR_MENU_LOGICAL_SWITCHES);
    addTypes(CHAR_TRAINER, bit(SOURCE_TYPE_TRAINER), STR_MENU_TRAINER);
    addTypes(CHAR_CHANNEL, bit(SOURCE_TYPE_CHANNEL), STR_MENU_CHANNELS);
#if defined(GVARS)
    if (modelGVEnabled())
      addTypes(CHAR_SLIDER, bit(SOURCE_TYPE_GVAR), STR_MENU_GVARS);
#endif
    if (modelTelemetryEnabled())
      addTypes(CHAR_TELEMETRY, bit(SOURCE_TYPE_TELEMETRY), STR_MENU_TELEMETRY);

    if ((nxtBtnPos > filterColumns) && choice->isValueAvailable &&
        choice->isValueAvailable(0))
      addButton(STR_SELECT_MENU_CLR, 0, 0, nullptr, nullptr, true);

    if (choice->canInvert) {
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
  }

  void invertChoice()
  {
    SourceChoice* sourceChoice = (SourceChoice*)choice;
    if (sourceChoice->canInvert) {
      sourceChoice->inverted = !sourceChoice->inverted;
      auto idx = menu->selection();
      sourceChoice->fillMenu(menu, filter);
      menu->select(idx);
      invertBtn->check(sourceChoice->inverted);
    }
  }

  void longPress()
  {
    lv_indev_t* indev = lv_indev_get_act();
    if (indev->driver->type == LV_INDEV_TYPE_KEYPAD) {
      invertChoice();
    }
  }

  static LAYOUT_SIZE(FILTER_COLUMNS, 3, 2)

 protected:
  MenuToolbarButton* invertBtn = nullptr;

  static constexpr uint32_t bit(uint8_t type) { return 1u << type; }

  // Button to show only some types of sources, and NONE
  void addTypes(const char* picto, uint32_t types, const char* title)
  {
    SourceChoice* sourceChoice = (SourceChoice*)choice;
    types |= bit(SOURCE_TYPE_NONE);
    addButton(picto, 1, sourceChoice->getMax(), [=](int16_t index) {
      return (types & bit(sourceChoice->sources[abs(index)].type)) != 0;
    }, title);
  }
};

bool SourceChoice::onLongPress()
{
  if (canInvert) {
    SourceRef source = getSource();
    source.flags ^= SOURCE_FLAG_INVERTED;
    if (!source.isNone() && isAvailable(source)) {
      setSource(source);
      update();
    }
  }
  return true;
}

// Called by the menu
void SourceChoice::setValue(int value)
{
  SourceRef source = sources[value];
  if (inverted && !source.isNone()) source.flags = SOURCE_FLAG_INVERTED;
  setSource(source);
  update();
}

int SourceChoice::getIntValue() const
{
  return getMenuIndex(getSource());
}

int SourceChoice::getMenuIndex(const SourceRef& source) const
{
  SourceRef plain = source;
  plain.flags = 0;
  auto it = std::find(sources.begin(), sources.end(), plain);
  return it != sources.end() ? it - sources.begin() : 0;
}

void SourceChoice::openMenu()
{
  setEditMode(true);  // this needs to be done first before menu is created.

  sources.clear();
  SourceRef source = {};
  do {
    sources.push_back(source);
  } while (nextSource(source));
  vmax = sources.size() - 1;

  inverted = getSource().isInverted();

  auto menu = new Menu();
  if (menuTitle) menu->setTitle(menuTitle);

  auto tb = new SourceChoiceMenuToolbar(this, menu);
  menu->setToolbar(tb);

  if (canInvert)
    menu->setLongPressHandler([=]() { tb->invertChoice(); });

#if defined(AUTOSOURCE)
  // Moving a stick moves its input too: only look at the inputs if they can be
  // selected
  const bool hasInputs =
      std::any_of(sources.begin(), sources.end(), [=](const SourceRef& s) {
        return s.type == SOURCE_TYPE_INPUT && isAvailable(s);
      });
  menu->setWaitHandler([=]() {
    SourceRef moved = getMovedSource(hasInputs ? SOURCE_TYPE_INPUT : SOURCE_TYPE_STICK);
#if defined(AUTOSWITCH)
    if (moved.isNone() || !isAvailable(moved)) {
      SwitchRef swtch = getMovedSwitch();
      if (swtch.type == SWITCH_TYPE_SWITCH)
        moved = SourceRef_(SOURCE_TYPE_SWITCH, swtch.index);
    }
#endif
    if (!moved.isNone() && isAvailable(moved)) {
      tb->resetFilter();
      menu->select(getIndexFromValue(getMenuIndex(moved)));
    }
  });
#endif

  // fillMenu(menu); - called by MenuToolbar

  menu->onClosing([=]() { setEditMode(false); });
}

std::string SourceChoice::getSourceText(const SourceRef& source) const
{
  return getSourceString(source);
}

std::string SourceChoice::getLabelText()
{
  SourceRef source = getSource();
  if (isAvailable && !isAvailable(source))
    return std::to_string(0);  // we will fix this later
  return getSourceText(source);
}

void SourceChoice::setAvailableHandler(std::function<bool(const SourceRef&)> handler)
{
  isAvailable = std::move(handler);
}

SourceChoice::SourceChoice(Window* parent, const rect_t& rect,
                           std::function<SourceRef()> getValue,
                           std::function<void(const SourceRef&)> setValue,
                           bool allowInvert) :
    Choice(parent, rect, 0, 0, [=]() { return (int)getValue().toUint32(); },
           nullptr, STR_SOURCE),
    canInvert(allowInvert),
    getSource(getValue),
    setSource(setValue)
{
  // Called with the position in the menu, negative to test the inverted source
  auto menuSource = [=](int index, bool invert) {
    SourceRef source = sources[abs(index)];
    if (invert && !source.isNone()) source.flags = SOURCE_FLAG_INVERTED;
    return source;
  };
  setTextHandler([=](int index) { return getSourceText(menuSource(index, inverted)); });
  Choice::setAvailableHandler([=](int index) { return isAvailable(menuSource(index, index < 0)); });

  setAvailableHandler(isSourceAvailable);
}
