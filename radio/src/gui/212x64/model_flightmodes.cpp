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

void displayFlightModes(coord_t x, coord_t y, FlightModesType value)
{
  lcdDrawText(x, y, STR_FM);
  x = lcdNextPos + 1;
  for (uint8_t p=0; p<getFlightModeCount(); p++) {
    lcdDrawChar(x, y, ((value & (1<<p)) ? '-' : '0'+p));
    x += 5;
  }
}

enum FlightModesItems {
  ITEM_FLIGHT_MODES_NAME,
  ITEM_FLIGHT_MODES_SWITCH,
  ITEM_FLIGHT_MODES_TRIM_RUD,
  ITEM_FLIGHT_MODES_TRIM_ELE,
  ITEM_FLIGHT_MODES_TRIM_THR,
  ITEM_FLIGHT_MODES_TRIM_AIL,
  ITEM_FLIGHT_MODES_FADE_IN,
  ITEM_FLIGHT_MODES_FADE_OUT,
  ITEM_FLIGHT_MODES_COUNT,
  ITEM_FLIGHT_MODES_LAST = ITEM_FLIGHT_MODES_COUNT-1
};

bool isTrimModeAvailable(int mode)
{
  if (mode < 0 || mode == TRIM_MODE_3POS) return true;
  if (menuVerticalPosition == 0) return mode == 0;
  return (mode%2) == 0 || (mode/2) != menuVerticalPosition;
}

void menuModelFlightModesAll(event_t event)
{
  uint8_t old_editMode = s_editMode;

  // Reclaim flight modes left at their defaults once no field is edited
  if (s_editMode <= 0) flightModesGVarsTrimTrailing();

  // Flight modes that exist + one line to create a new one
  uint8_t fmRows = min<uint8_t>(flightModesAllocated() + 1, getFlightModeCount());

  MENU(STR_MENUFLIGHTMODES, menuTabModel, MENU_MODEL_FLIGHT_MODES, fmRows+1, { NAVIGATION_LINE_BY_LINE|(ITEM_FLIGHT_MODES_LAST-1), NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, NAVIGATION_LINE_BY_LINE|NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, NAVIGATION_LINE_BY_LINE|ITEM_FLIGHT_MODES_LAST, 0 });

  int8_t sub = menuVerticalPosition;

  horzpos_t posHorz = menuHorizontalPosition;
  if (sub==0 && posHorz > 0) { posHorz += 1; }

  if (sub<fmRows && posHorz>=0) {
    drawColumnHeader(STR_PHASES_HEADERS, posHorz);
  }

  for (uint8_t i=0; i<LCD_LINES-1; i++) {
    coord_t y = MENU_HEADER_HEIGHT + 1 + i*FH;
    uint8_t k = i+menuVerticalOffset;

    if (k == fmRows) {
      // last line available - add the "check trims" line
      lcdDrawText(CENTER_OFS, y, STR_CHECKTRIMS);
      drawFlightMode(OFS_CHECKTRIMS, y, mixerCurrentFlightMode+1);
      if (sub == fmRows) {
        if (!trimsCheckTimer) {
          if (event == EVT_KEY_BREAK(KEY_ENTER)) {
            trimsCheckTimer = 200; // 2 seconds trims cancelled
            s_editMode = 1;
          }
          else {
            lcdInvertLine((y - 1) / FH);
            s_editMode = 0;
          }
        }
        else {
          if (event == EVT_KEY_BREAK(KEY_EXIT)) {
            trimsCheckTimer = 0;
            s_editMode = 0;
          }
        }
      }
      return;
    }

    // the flight mode is allocated when one of its fields is edited
    FlightModeData *p = const_cast<FlightModeData*>(flightModeAddress(k));
    if (sub == k && s_editMode > 0) {
      p = flightModeAllocAt(k);
      if (!p) {
        s_editMode = 0;
        POPUP_WARNING(STR_MODEL_MEMORY_FULL);
        p = const_cast<FlightModeData*>(flightModeAddress(k));
      }
    }

    drawFlightMode(0, y, k+1, (getFlightMode()==k ? BOLD : 0) | ((sub==k && menuHorizontalPosition<0) ? INVERS : 0));

    for (uint8_t j=0; j<ITEM_FLIGHT_MODES_COUNT; j++) {
      uint8_t attr = ((sub==k && posHorz==j) ? ((s_editMode>0) ? BLINK|INVERS : INVERS) : 0);
      uint8_t active = (attr && s_editMode>0) ;
      switch (j) {
        case ITEM_FLIGHT_MODES_NAME:
          editStoredName(4*FW-1, y, NAME_FLIGHT_MODE, k, LEN_FLIGHT_MODE_NAME, event, active, attr, old_editMode);
          break;

        case ITEM_FLIGHT_MODES_SWITCH:
          if (k>0) {
            drawSwitch((4+LEN_FLIGHT_MODE_NAME)*FW+FW/2, y, p->swtch, attr);
            if (active) {
              p->swtch = checkIncDecSwitch(event, p->swtch, SWMASK_ALL, EE_MODEL, isSwitchAvailableInMixes);
            }
          }
          break;

        case ITEM_FLIGHT_MODES_TRIM_RUD:
        case ITEM_FLIGHT_MODES_TRIM_ELE:
        case ITEM_FLIGHT_MODES_TRIM_THR:
        case ITEM_FLIGHT_MODES_TRIM_AIL:
        {
          uint8_t t = j-ITEM_FLIGHT_MODES_TRIM_RUD;
          drawTrimMode((4+LEN_FLIGHT_MODE_NAME)*FW+j*(5*FW/2), y, k, t, attr);
          if (active) {
            trim_t & v = p->trim[t];
            v.mode = checkIncDec(event, v.mode==TRIM_MODE_NONE ? -1 : v.mode, -1, 2*getFlightModeCount(), EE_MODEL, isTrimModeAvailable);
          }
          break;
        }

        case ITEM_FLIGHT_MODES_FADE_IN:
          lcdDrawNumber(32*FW-2, y, p->fadeIn, attr|PREC1|RIGHT);
          if (active) p->fadeIn = checkIncDec(event, p->fadeIn, 0, DELAY_MAX, EE_MODEL|NO_INCDEC_MARKS);
          break;

        case ITEM_FLIGHT_MODES_FADE_OUT:
          lcdDrawNumber(35*FW, y, p->fadeOut, attr|PREC1|RIGHT);
          if (active) p->fadeOut = checkIncDec(event, p->fadeOut, 0, DELAY_MAX, EE_MODEL|NO_INCDEC_MARKS);
          break;

      }
    }
  }
}
