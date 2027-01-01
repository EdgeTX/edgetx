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

choice_t editChoice(coord_t x, coord_t y, const char * label, const char *const *values, choice_t value, choice_t min, choice_t max, LcdFlags attr, event_t event, coord_t lblX, IsValueAvailable isValueAvailable)
{
  if (label) {
    lcdDrawText(lblX, y, label);
  }
  if (values) lcdDrawTextAtIndex(x, y, values, value-min, attr);
  if (attr & (~RIGHT)) value = checkIncDec(event, value, min, max, (isModelMenuDisplayed()) ? EE_MODEL : EE_GENERAL, isValueAvailable);
  return value;
}

choice_t editChoice(coord_t x, coord_t y, const char * label, const char *const *values, choice_t value, choice_t min, choice_t max, LcdFlags attr, event_t event, coord_t lblX)
{
  return editChoice(x, y, label, values, value, min, max, attr, event, lblX, nullptr);
}

choice_t editChoice(coord_t x, coord_t y, const char * label, const char *const *values, choice_t value, choice_t min, choice_t max, LcdFlags attr, event_t event)
{
  return editChoice(x, y, label, values, value, min, max, attr, event, 0, nullptr);
}

uint8_t editCheckBox(uint8_t value, coord_t x, coord_t y, const char *label, LcdFlags attr, event_t event, coord_t lblX)
{
  drawCheckBox(x, y, value, attr);
  return editChoice(x, y, label, nullptr, value, 0, 1, attr, event, lblX);
}

uint8_t editCheckBox(uint8_t value, coord_t x, coord_t y, const char *label, LcdFlags attr, event_t event)
{
  return editCheckBox(value, x, y, label, attr, event, 0);
}

swsrc_t editSwitch(coord_t x, coord_t y, swsrc_t value, LcdFlags attr, event_t event)
{
  lcdDrawTextAlignedLeft(y, STR_SWITCH);
  drawSwitch(x,  y, value, attr);
  if (attr & (~RIGHT)) CHECK_INCDEC_MODELSWITCH(event, value, SWSRC_FIRST_IN_MIXES, SWSRC_LAST_IN_MIXES, isSwitchAvailableInMixes);
  return value;
}

uint16_t editSrcVarFieldValue(coord_t x, coord_t y, const char* title, uint16_t value,
                              int16_t min, int16_t max, LcdFlags attr, event_t event,
                              IsValueAvailable isValueAvailable, int16_t sourceMin, int16_t sourceMax)
{
  if (title)
    lcdDrawTextAlignedLeft(y, title);
  SourceNumVal v;
  v.rawValue = value;
  if (v.isSource) {
    drawSource(x, y, v.value, attr);
    if (attr & (~RIGHT)) {
      value = checkIncDec(event, value, sourceMin, sourceMax,
                EE_MODEL|INCDEC_SOURCE|INCDEC_SOURCE_VALUE|INCDEC_SOURCE_INVERT|NO_INCDEC_MARKS, isValueAvailable);
    }
  } else {
    lcdDrawNumber(x, y, v.value, attr);
    if (attr & (~RIGHT)) {
      value = checkIncDec(event, value, min, max, sourceMin, sourceMax,
                EE_MODEL|INCDEC_SOURCE_VALUE|NO_INCDEC_MARKS|INCDEC_SKIP_VAL_CHECK_FUNC,
                isValueAvailable);
    }
  }
  return value;
}

bool editLimitNumSource(coord_t x, coord_t y, uint16_t& value, LcdFlags attr,
                        event_t event)
{
  LimitNumVal v;
  v.rawValue = value;

  // Constants are edited by the caller, only handle the source popup here
  if ((attr & INVERS) && (v.isSource || event == EVT_KEY_LONG(KEY_ENTER) ||
                          checkIncDecSelection != 0)) {
    SourceNumVal s;
    s.rawValue = checkIncDec(event, makeSourceNumVal(v.isSource ? v.value : 0, v.isSource),
                             0, 0, MIXSRC_FIRST, INPUTSRC_LAST,
                             EE_MODEL | INCDEC_SOURCE_VALUE | INCDEC_SOURCE_INVERT |
                                 NO_INCDEC_MARKS,
                             isSourceAvailable);
    if (v.isSource || s.isSource) {
      value = makeLimitNumVal(s.isSource ? s.value : 0, s.isSource);
      v.rawValue = value;
    }
  }

  if (!v.isSource) return false;

  attr &= ~PREC1;
  drawSource(x, y, v.value, attr);
  return true;
}

#if defined(GVARS)
void editGVarValue(coord_t x, coord_t y, event_t event, uint8_t gvar, uint8_t flightMode, LcdFlags flags)
{
  FlightModeData * fm = &g_model.flightModeData[flightMode];
  gvar_t * v = &fm->gvars[gvar];
  int16_t vmin, vmax;
  if (*v > GVAR_MAX) {
    uint8_t fm = *v - GVAR_MAX - 1;
    if (fm >= flightMode) fm++;
    drawFlightMode(x, y, fm + 1, flags&(~LEFT));
    vmin = GVAR_MAX + 1;
    vmax = GVAR_MAX + MAX_FLIGHT_MODES - 1;
  }
  else {
    vmin = GVAR_MIN + g_model.gvars[gvar].min;
    vmax = GVAR_MAX - g_model.gvars[gvar].max;
    if (*v < vmin) {
      *v = vmin;
      storageDirty(EE_MODEL);
    } else if (*v > vmax) {
      *v = vmax;
      storageDirty(EE_MODEL);
    }
    drawGVarValue(x, y, gvar, *v, flags);
  }

  if (flags & INVERS) {
    if (event == EVT_KEY_LONG(KEY_ENTER) && flightMode > 0) {
      killEvents(event);
      *v = (*v > GVAR_MAX ? 0 : GVAR_MAX+1);
      storageDirty(EE_MODEL);
    }
    else if (s_editMode > 0) {
      *v = checkIncDec(event, *v, vmin, vmax, EE_MODEL);
    }
  }
}
#endif

void editSingleName(coord_t x, coord_t y, const char * label, char *name, uint8_t size, event_t event, uint8_t active, uint8_t old_editMode, coord_t lblX)
{
  lcdDrawText(lblX, y, label);
  editName(x, y, name, size, event, active, 0, old_editMode);
}

// Edits a copy, as the names have no trailing spaces. While editing it is
// filled with spaces: a '\0' would cut what is typed after it.
void editStoredName(coord_t x, coord_t y, NameKind kind, uint8_t index,
                    uint8_t size, event_t event, uint8_t active,
                    LcdFlags attr, uint8_t old_editMode)
{
  char name[NAME_MAX_LEN + 1];
  char* end = nameCopy(name, kind, index);
  if (active && s_editMode > 0) {
    while (end < name + size) *end++ = ' ';
  }

  editName(x, y, name, size, event, active, attr, old_editMode);
  if (active) nameSet(kind, index, name, size);
}

void editSingleStoredName(coord_t x, coord_t y, const char *label,
                          NameKind kind, uint8_t index, uint8_t size,
                          event_t event, uint8_t active, uint8_t old_editMode,
                          coord_t lblX)
{
  lcdDrawText(lblX, y, label);
  editStoredName(x, y, kind, index, size, event, active, 0, old_editMode);
}

uint8_t editDelay(coord_t y, event_t event, uint8_t attr, const char * str, uint8_t delay, uint8_t prec)
{
  lcdDrawTextAlignedLeft(y, str);
  lcdDrawNumber(MIXES_2ND_COLUMN, y, delay, attr|prec|LEFT);
  if (attr) CHECK_INCDEC_MODELVAR_ZERO(event, delay, DELAY_MAX);
  return delay;
}

int editNumberField(const char* name, coord_t lx, coord_t vx, coord_t y, int val,
                    int min, int max, LcdFlags attr, event_t event, const char* zeroStr, int ofst)
{
  lcdDrawText(lx, y, name);
  if (zeroStr && val == 0)
    lcdDrawText(vx, y, zeroStr, attr & (~PREC1));
  else
    lcdDrawNumber(vx, y, val + ofst, LEFT|attr);
  if (attr & INVERS) CHECK_INCDEC_MODELVAR(event, val, min, max);
  return val;
}
