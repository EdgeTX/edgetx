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

// Editing of sources and switches on the B&W radios

#include "edgetx.h"
#include "navigation.h"

#include "hal/switch_driver.h"
#include "switches.h"

// What was chosen in the popup opened by a long press on ENTER
enum PopupChoice : uint8_t {
  POPUP_CHOICE_NONE,
  POPUP_CHOICE_REF,       // popupSource or popupSwitch
  POPUP_CHOICE_INVERT,
  POPUP_CHOICE_CONSTANT,  // back to a number
};

static uint8_t popupChoice = POPUP_CHOICE_NONE;
static SourceRef popupSource;
static SwitchRef popupSwitch;
static IsSourceAvailable popupSourceAvailable;
static IsSwitchAvailable popupSwitchAvailable;

struct PopupCategory {
  uint8_t type;
  const char* title;
  uint8_t index;  // starts here
};

static const PopupCategory sourceCategories[] = {
  { SOURCE_TYPE_INPUT, STR_MENU_INPUTS },
#if defined(LUA_MODEL_SCRIPTS)
  { SOURCE_TYPE_LUA, STR_MENU_LUA },
#endif
  { SOURCE_TYPE_STICK, STR_MENU_STICKS },
  { SOURCE_TYPE_POT, STR_MENU_POTS },
  { SOURCE_TYPE_CONSTANT, STR_MENU_MIN, CONSTANT_MIN },
  { SOURCE_TYPE_CONSTANT, STR_MENU_MAX, CONSTANT_MAX },
#if defined(HELI)
  { SOURCE_TYPE_HELI, STR_MENU_HELI },
#endif
  { SOURCE_TYPE_TRIM, STR_MENU_TRIMS },
  { SOURCE_TYPE_SWITCH, STR_MENU_SWITCHES },
  { SOURCE_TYPE_TRAINER, STR_MENU_TRAINER },
  { SOURCE_TYPE_CHANNEL, STR_MENU_CHANNELS },
  { SOURCE_TYPE_GVAR, STR_MENU_GVARS },
  { SOURCE_TYPE_TELEMETRY, STR_MENU_TELEMETRY },
};

static const PopupCategory switchCategories[] = {
  { SWITCH_TYPE_SWITCH, STR_MENU_SWITCHES },
  { SWITCH_TYPE_TRIM, STR_MENU_TRIMS },
  { SWITCH_TYPE_LOGICAL, STR_MENU_LOGICAL_SWITCHES },
  { SWITCH_TYPE_STATE, STR_MENU_OTHER, STATE_ON },
};

// The first source of this category that can be selected, NONE if there is none
static SourceRef firstSource(const PopupCategory& category, IsSourceAvailable isAvailable)
{
  SourceRef source = SourceRef_(category.type, category.index);
  do {
    if (isAvailable(source)) return source;
  } while (nextSource(source) && source.type == category.type);
  return {};
}

static SwitchRef firstSwitch(const PopupCategory& category, IsSwitchAvailable isAvailable)
{
  SwitchRef swtch = SwitchRef_(category.type, category.index);
  do {
    if (isAvailable(swtch)) return swtch;
  } while (nextSwitch(swtch) && swtch.type == category.type);
  return {};
}

// Goes the given number of steps, then on to the first one that can be
// selected. Before the end of the list, stays on the last one.
template <class T>
static bool stepRef(T& ref, int steps, bool (*isAvailable)(const T&),
                    bool (*next)(T&), bool (*prev)(T&))
{
  T current = ref;
  bool found = false;
  for (int n = abs(steps); (steps > 0 ? next : prev)(current); n--) {
    if (isAvailable(current)) {
      ref = current;
      found = true;
      if (n <= 1) break;
    }
  }
  return found;
}

static void endOfListReached(event_t event)
{
#if defined(NAVIGATION_9X) || defined(NAVIGATION_XLITE)
  killEvents(event);
#endif
  AUDIO_KEY_ERROR();
}

static void refEdited(event_t event, unsigned int flags, bool changed)
{
  checkIncDec_Ret = changed;
  if (changed) {
#if !defined(ROTARY_ENCODER_NAVIGATION)
    if (!IS_KEY_REPT(event)) {
      AUDIO_KEY_PRESS();
    }
#endif
    storageDirty(flags & (EE_GENERAL|EE_MODEL));
  }
}

void onSourceLongEnterPress(const char * result)
{
  if (result == STR_MENU_INVERT) {
    popupChoice = POPUP_CHOICE_INVERT;
  } else if (result == STR_CONSTANT) {
    popupChoice = POPUP_CHOICE_CONSTANT;
  } else {
    for (const auto& category : sourceCategories) {
      if (result == category.title) {
        popupSource = firstSource(category, popupSourceAvailable);
        popupChoice = POPUP_CHOICE_REF;
      }
    }
  }
}

static void openSourcePopup(unsigned int flags, IsSourceAvailable isAvailable)
{
  popupChoice = POPUP_CHOICE_NONE;
  popupSourceAvailable = isAvailable;

  if (flags & INCDEC_SOURCE_VALUE) POPUP_MENU_ADD_ITEM(STR_CONSTANT);
  for (const auto& category : sourceCategories) {
    if (!firstSource(category, isAvailable).isNone())
      POPUP_MENU_ADD_ITEM(category.title);
  }
  if (flags & INCDEC_SOURCE_INVERT) POPUP_MENU_ADD_ITEM(STR_MENU_INVERT);
  POPUP_MENU_START(onSourceLongEnterPress);
}

// Takes over the source chosen in the popup, if there is one
static void takePopupSource(SourceRef& source)
{
  if (popupChoice == POPUP_CHOICE_INVERT) {
    if (!source.isNone()) source.flags ^= SOURCE_FLAG_INVERTED;
  } else if (popupChoice == POPUP_CHOICE_REF) {
    source = popupSource;
  } else {
    return;
  }
  // There is nothing to choose for MIN and MAX
  if (source.type != SOURCE_TYPE_CONSTANT)
    s_editMode = EDIT_MODIFY_FIELD;
  popupChoice = POPUP_CHOICE_NONE;
}

SourceRef checkIncDecSource(event_t event, const SourceRef& source,
                            unsigned int flags, IsSourceAvailable isAvailable)
{
  SourceRef newSource = source;

  if (s_editMode > 0) {
    const int steps = getIncDecSteps(event);
    if (steps && !stepRef(newSource, steps, isAvailable, nextSource, prevSource))
      endOfListReached(event);

#if defined(AUTOSOURCE)
    SourceRef moved = getMovedSource(SOURCE_TYPE_STICK);
#if defined(AUTOSWITCH)
    if (moved.isNone()) {
      SwitchRef swtch = getMovedSwitch();
      if (swtch.type == SWITCH_TYPE_SWITCH)
        moved = SourceRef_(SOURCE_TYPE_SWITCH, swtch.index);
    }
#endif
    if (!moved.isNone() && isAvailable(moved)) {
      moved.flags = source.flags;
      newSource = moved;
    }
#endif
  }

  if (event == EVT_KEY_LONG(KEY_ENTER)) openSourcePopup(flags, isAvailable);
  takePopupSource(newSource);

  refEdited(event, flags, newSource != source);
  return newSource;
}

bool checkValueSourcePopup(event_t event, ValueOrSource& value, unsigned int flags)
{
  if (event == EVT_KEY_LONG(KEY_ENTER))
    openSourcePopup(0, isValueSourceAvailable);
  if (popupChoice != POPUP_CHOICE_REF) return false;

  SourceRef source;
  takePopupSource(source);
  value.setSource(source);
  refEdited(event, flags, true);
  return true;
}

ValueOrSource checkIncDecValueOrSource(event_t event, const ValueOrSource& value,
                                       int i_min, int i_max, unsigned int flags)
{
  ValueOrSource newValue = value;

  if (value.isSource) {
    const SourceRef source = value.toSourceRef();
    const SourceRef newSource =
        checkIncDecSource(event, source, flags | INCDEC_SOURCE_VALUE | INCDEC_SOURCE_INVERT,
                          isValueSourceAvailable);
    if (popupChoice == POPUP_CHOICE_CONSTANT) {
      popupChoice = POPUP_CHOICE_NONE;
      s_editMode = EDIT_MODIFY_FIELD;
      newValue.setNumeric(0);
      refEdited(event, flags, true);
    } else if (newSource != source) {
      newValue.setSource(newSource);
    }
  } else if (!checkValueSourcePopup(event, newValue, flags)) {
    newValue.setNumeric(checkIncDec(event, value.value, i_min, i_max, flags));
  }

  return newValue;
}

static void onSwitchLongEnterPress(const char * result)
{
  if (result == STR_MENU_INVERT) {
    popupChoice = POPUP_CHOICE_INVERT;
  } else {
    for (const auto& category : switchCategories) {
      if (result == category.title) {
        popupSwitch = firstSwitch(category, popupSwitchAvailable);
        popupChoice = POPUP_CHOICE_REF;
      }
    }
  }
}

static void openSwitchPopup(const SwitchRef& swtch, IsSwitchAvailable isAvailable)
{
  popupChoice = POPUP_CHOICE_NONE;
  popupSwitchAvailable = isAvailable;

  for (const auto& category : switchCategories) {
    if (!firstSwitch(category, isAvailable).isNone())
      POPUP_MENU_ADD_ITEM(category.title);
  }
  SwitchRef inverted = swtch;
  inverted.flags ^= SWITCH_FLAG_INVERTED;
  if (isAvailable(inverted)) POPUP_MENU_ADD_ITEM(STR_MENU_INVERT);
  POPUP_MENU_START(onSwitchLongEnterPress);
  s_editMode = EDIT_MODIFY_FIELD;
}

SwitchRef checkIncDecSwitch(event_t event, const SwitchRef& swtch,
                            unsigned int flags, IsSwitchAvailable isAvailable)
{
  SwitchRef newSwitch = swtch;

  if (s_editMode > 0) {
    const int steps = getIncDecSteps(event);
    if (steps && !stepRef(newSwitch, steps, isAvailable, nextSwitch, prevSwitch))
      endOfListReached(event);

#if defined(AUTOSWITCH)
    SwitchRef moved = getMovedSwitch();
    if (moved.type == SWITCH_TYPE_SWITCH && IS_CONFIG_TOGGLE(moved.index)) {
      // Only pressing a toggle switch counts, twice for its other position
      if (moved.modifier == SWITCH_HW_UP)
        moved.clear();
      else if (moved == newSwitch)
        moved.modifier = SWITCH_HW_UP;
    }
    if (!moved.isNone() && isAvailable(moved)) newSwitch = moved;
#endif
  }

  if (event == EVT_KEY_LONG(KEY_ENTER)) openSwitchPopup(newSwitch, isAvailable);
  if (popupChoice != POPUP_CHOICE_NONE) {
    if (popupChoice == POPUP_CHOICE_REF)
      newSwitch = popupSwitch;
    else if (!newSwitch.isNone())
      newSwitch.flags ^= SWITCH_FLAG_INVERTED;
    s_editMode = EDIT_MODIFY_FIELD;
    popupChoice = POPUP_CHOICE_NONE;
  }

  refEdited(event, flags, newSwitch != swtch);
  return newSwitch;
}
