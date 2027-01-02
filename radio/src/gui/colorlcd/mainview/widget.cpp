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

#include "widget.h"

#include "edgetx.h"
#include "etx_lv_theme.h"
#include "menu.h"
#include "view_main.h"
#include "widget_settings.h"

#if defined(HARDWARE_TOUCH)
#include "touch.h"
#endif

//-----------------------------------------------------------------------------

inline WidgetOptionValueEnum widgetValueEnumFromType(WidgetOption::Type type)
{
  switch(type) {
  case WidgetOption::String:
  case WidgetOption::File:
    return WOV_String;

  case WidgetOption::Integer:
    return WOV_Signed;

  case WidgetOption::Bool:
    return WOV_Bool;

  case WidgetOption::Source:
    return WOV_Source;

  case WidgetOption::Color:
    return WOV_Color;

  case WidgetOption::Switch:
    return WOV_Switch;

  default:
    return WOV_Unsigned;
  }
}

void WidgetPersistentData::addEntry(int idx)
{
  if (idx >= (int)options.size()) {
    WidgetOptionValueTyped wov;
    wov.type = WOV_Unsigned;
    wov.value.unsignedValue = 0;
    while ((int)options.size() <= idx)
      options.push_back(wov);
  }
}

bool WidgetPersistentData::hasOption(int idx)
{
  return idx < (int)options.size();
}

// Up to EdgeTX 3.0, switch options were saved as plain numbers. This is the
// numbering used then: it must not follow later changes of the limits.
static SwitchRef switchRefFromOldNumber(int32_t value)
{
  constexpr uint8_t OLD_TRIMS = NUM_TRIMS > 6 ? 8 : 6;
#if defined(STM32H7)
  constexpr uint8_t OLD_SENSORS = 99;
#else
  constexpr uint8_t OLD_SENSORS = 60;
#endif

  static const struct {
    uint8_t type;
    uint8_t count;
    uint8_t first;
  } ranges[] = {
      {SWITCH_TYPE_NONE, 1},
      {SWITCH_TYPE_SWITCH, 20},
      {SWITCH_TYPE_MULTIPOS, 16},
      {SWITCH_TYPE_TRIM, OLD_TRIMS},
      {SWITCH_TYPE_LOGICAL, 64},
      {SWITCH_TYPE_STATE, 1, STATE_ON},
      {SWITCH_TYPE_STATE, 1, STATE_ONE},
      {SWITCH_TYPE_FLIGHT_MODE, 9},
      {SWITCH_TYPE_STATE, 1, STATE_TELEMETRY},
      {SWITCH_TYPE_SENSOR, OLD_SENSORS},
      {SWITCH_TYPE_STATE, 1, STATE_RADIO_ACTIVITY},
      {SWITCH_TYPE_STATE, 1, STATE_TRAINER},
  };

  uint8_t flags = value < 0 ? SWITCH_FLAG_INVERTED : SWITCH_FLAG_NONE;
  uint32_t number = value < 0 ? 0 - (uint32_t)value : value;
  for (const auto& range : ranges) {
    const uint32_t positions = switchModifierCount(range.type);
    if (number < range.count * positions)
      return SwitchRef_(range.type, range.first + number / positions, flags, number % positions);
    number -= range.count * positions;
  }
  return SwitchRef{};
}

void WidgetPersistentData::setDefault(int idx, const WidgetOption* opt, bool forced)
{
  addEntry(idx);
  auto optType = widgetValueEnumFromType(opt->type);
  if (!forced && optType == WOV_Switch && options[idx].type == WOV_Unsigned) {
    // Number from an older version: it is saved by name from now on
    options[idx].type = WOV_Switch;
    options[idx].value.unsignedValue =
        switchRefFromOldNumber(options[idx].value.signedValue).toUint32();
  }
  if (forced || options[idx].type != optType) {
    // reset to default value
    options[idx].type = optType;
    options[idx].value.unsignedValue = opt->deflt.unsignedValue;
    options[idx].value.stringValue = opt->deflt.stringValue;
  }
}

void WidgetPersistentData::clear()
{
  options.clear();
}

WidgetOptionValueEnum WidgetPersistentData::getType(int idx)
{
  addEntry(idx);
  return options[idx].type;
}

void WidgetPersistentData::setType(int idx, WidgetOptionValueEnum typ)
{
  addEntry(idx);
  options[idx].type = typ;
}

int32_t WidgetPersistentData::getSignedValue(int idx)
{
  addEntry(idx);
  return options[idx].value.signedValue;
}

void WidgetPersistentData::setSignedValue(int idx, int32_t newValue)
{
  addEntry(idx);
  options[idx].value.signedValue = newValue;
}

uint32_t WidgetPersistentData::getUnsignedValue(int idx)
{
  addEntry(idx);
  return options[idx].value.unsignedValue;
}

void WidgetPersistentData::setUnsignedValue(int idx, uint32_t newValue)
{
  addEntry(idx);
  options[idx].value.unsignedValue = newValue;
}

bool WidgetPersistentData::getBoolValue(int idx)
{
  addEntry(idx);
  return options[idx].value.boolValue;
}

void WidgetPersistentData::setBoolValue(int idx, bool newValue)
{
  addEntry(idx);
  options[idx].value.boolValue = newValue;
}

std::string WidgetPersistentData::getString(int idx)
{
  addEntry(idx);
  return options[idx].value.stringValue;
}

void WidgetPersistentData::setString(int idx, const char* s)
{
  addEntry(idx);
  options[idx].value.stringValue = s;
}

//-----------------------------------------------------------------------------

Widget::Widget(const WidgetFactory* factory, Window* parent, const rect_t& rect,
               int screenNum, int zoneNum) :
    ButtonBase(parent, rect, nullptr, window_create),
    factory(factory),
    screenNum(screenNum), zoneNum(zoneNum)
{
  setWindowFlag(NO_FOCUS | NO_SCROLL);

  widgetGroup = lv_group_create();

  onClosing([=]() {
    if (widgetGroup)
      lv_group_del(widgetGroup);
  });

  setPressHandler([&]() -> uint8_t {
    // When ViewMain is in "widget select mode",
    // the widget is added to a focus group
    if (!fullscreen && lv_obj_get_group(lvobj)) openMenu();
    return 0;
  });

  setFocusHandler([=](bool hasFocus) {
    if (focusBorder) {
      if (hasFocus) {
        lv_obj_clear_flag(focusBorder, LV_OBJ_FLAG_HIDDEN);
        ViewMain::instance()->refreshWidgetSelectTimer();
      } else {
        lv_obj_add_flag(focusBorder, LV_OBJ_FLAG_HIDDEN);
      }
    }
  });
}

void Widget::openMenu()
{
  ViewMain::instance()->enableWidgetSelect(false);
  if (parent->isTopBar()) {
    if (hasOptions()) {
      new WidgetSettings(this);
    }
  } else {
    if (ViewMain::instance()->isAppMode()) {
      setFullscreen(true);
    } else {
      Menu* menu = new Menu();
      menu->setTitle(getFactory()->getDisplayName());
      menu->addLine(STR_WIDGET_FULLSCREEN, [&]() { setFullscreen(true); });
      if (hasOptions())
        menu->addLine(STR_WIDGET_SETTINGS, [=]() { new WidgetSettings(this); });
    }
  }
}

#if defined(HARDWARE_KEYS)
void Widget::onEvent(event_t event)
{
  if (fullscreen && (EVT_KEY_LONG(KEY_EXIT) == event)) {
    setFullscreen(false);
  }
}
#endif

void Widget::onCancel()
{
  if (!fullscreen) ButtonBase::onCancel();
}

void Widget::setFullscreen(bool enable)
{
  if (parent->isTopBar() || (enable == fullscreen)) return;

  fullscreen = enable;

  // Show or hide ViewMain widgets and decorations
  ViewMain::instance()->show(!enable);
  Messaging::send(Messaging::DECORATION_UPDATE);

  // Leave Fullscreen Mode
  if (!enable) {
    clearWindowFlag(OPAQUE);

    lv_group_remove_obj(lvobj);

    ViewMain::instance()->resetGroup();

    // re-enable scroll chaining (sliding main view)
    lv_obj_add_flag(lvobj, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_flag(lvobj, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
  }
  // Enter Fullscreen Mode
  else {
    ViewMain::instance()->enableWidgetSelect(false);

    // ViewMain hidden - re-show this widget
    show();

    // Set window opaque (inhibits redraw from windows below)
    setWindowFlag(OPAQUE);

    updateZoneRect(parent->getRect(), false);
    setRect(parent->getRect());

    assignLvGroup(widgetGroup, true);

    // Ensure events are sent to the widget, not bubbled up to parent
    if (!lv_obj_get_group(lvobj))
      lv_group_add_obj(lv_group_get_default(), lvobj);

    // disable scroll chaining (sliding main view)
    lv_obj_clear_flag(lvobj, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_clear_flag(lvobj, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
  }

  // set group in editing mode (keys LEFT / RIGHT)
  if (enableFullScreenRE())
    lv_group_set_editing(lv_group_get_default(), enable);

  onFullscreen(enable);

  if (fullscreen)
    updateWithoutRefresh();
}

bool Widget::onLongPress()
{
  if (!fullscreen) {
    lv_indev_wait_release(lv_indev_get_act());
    openMenu();
  }
  return false;
}

const WidgetOption* Widget::getOptionDefinitions() const
{
  return getFactory()->getDefaultOptions();
}

void Widget::enableFocus(bool enable)
{
  if (enable) {
    if (!focusBorder) {
      focusBorder = lv_obj_create(lvobj);
      lv_obj_set_size(focusBorder, width(), height());
      etx_obj_add_style(focusBorder, styles->border, LV_PART_MAIN);
      etx_obj_add_style(focusBorder, styles->border_color[COLOR_THEME_FOCUS_INDEX], LV_PART_MAIN);

      if (!hasFocus())
        lv_obj_add_flag(focusBorder, LV_OBJ_FLAG_HIDDEN);

      lv_group_add_obj(lv_group_get_default(), lvobj);
    }
  } else {
    if (focusBorder) {
      lv_group_remove_obj(lvobj);
      lv_obj_del(focusBorder);
      focusBorder = nullptr;
    }
  }
}

bool Widget::isAppMode() const
{
  return ((WidgetsContainer*)parent)->isAppMode();
}

WidgetPersistentData* Widget::getPersistentData() { return g_model.getWidgetData(screenNum, zoneNum); }

//-----------------------------------------------------------------------------

std::list<const WidgetFactory*>& WidgetFactory::getRegisteredWidgets()
{
  static std::list<const WidgetFactory*> widgets;
  return widgets;
}

void WidgetFactory::unregisterWidget(const WidgetFactory* factory)
{
  getRegisteredWidgets().remove(factory);
}

const WidgetFactory* WidgetFactory::getWidgetFactory(const char* name)
{
  auto it = getRegisteredWidgets().cbegin();
  for (; it != getRegisteredWidgets().cend(); ++it) {
    if (!strcmp(name, (*it)->getName())) {
      return (*it);
    }
  }
  return nullptr;
}

void WidgetFactory::registerWidget(const WidgetFactory* factory)
{
  auto name = factory->getName();
  auto oldWidget = getWidgetFactory(name);
  if (oldWidget) {
    unregisterWidget(oldWidget);
  }
  for (auto it = getRegisteredWidgets().cbegin();
       it != getRegisteredWidgets().cend(); ++it) {
    if (strcasecmp((*it)->getDisplayName(), factory->getDisplayName()) > 0) {
      getRegisteredWidgets().insert(it, factory);
      return;
    }
  }
  getRegisteredWidgets().push_back(factory);
}

Widget* WidgetFactory::newWidget(const char* name, Window* parent,
                                 const rect_t& rect, int screenNum, int zoneNum)
{
  const WidgetFactory* factory = getWidgetFactory(name);
  if (factory) {
    return factory->create(parent, rect, screenNum, zoneNum, false);
  }
  return nullptr;
}

Widget* WidgetFactory::create(Window* parent, const rect_t& rect,
                int screenNum, int zoneNum,
                bool init) const
{
  auto widgetData = g_model.getWidgetData(screenNum, zoneNum);

  if (init) {
    widgetData->clear();
    parseOptionDefaults();
  }
  if (options) {
    checkOptions(screenNum, zoneNum);
    int i = 0;
    for (const WidgetOption* option = options; option->name; option++, i++) {
      TRACE("WidgetFactory::create() setting option '%s'", option->name);
      widgetData->setDefault(i, option, init);
    }
  }

  return createNew(parent, rect, screenNum, zoneNum);
}
