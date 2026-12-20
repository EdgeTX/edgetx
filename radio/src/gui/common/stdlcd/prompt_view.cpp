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

// B&W view of the prompts (see prompts.h). Called by guiMain() after the
// current menu was drawn; the menu gets no key event while a prompt is shown
// (isEventCaughtByPopup()).

#include "edgetx.h"
#include "menus_common.h"

#if LCD_W >= 212
  #define SWITCH_WARNING_LIST_X        60
  #define SWITCH_WARNING_LIST_Y        4*FH+4
#else
  #define SWITCH_WARNING_LIST_X        4
  #define SWITCH_WARNING_LIST_Y        4*FH+4
#endif

// PROMPT_SWITCH_WARNING: the alert plus the switches/pots not in position.
static void drawSwitchWarningScreen(const Prompt* p)
{
  drawAlertBox(p->title, nullptr, p->info);

  int x = SWITCH_WARNING_LIST_X;
  int y = SWITCH_WARNING_LIST_Y;
  int numWarnings = 0;
  for (int i = 0; i < switchGetMaxAllSwitches(); ++i) {
    if (SWITCH_WARNING_ALLOWED(i)) {
      uint8_t warnState = g_model.getSwitchWarning(i);
      if (warnState) {
        swarnstate_t swState = g_model.getSwitchStateForWarning(i);
        if (warnState != swState) {
          if (++numWarnings < 6) {
            const char* s = getSwitchWarnSymbol(warnState);
            drawSource(x, y, MIXSRC_FIRST_SWITCH + i, INVERS);
            lcdDrawText(lcdNextPos, y, s, INVERS);
            x = lcdNextPos + 3;
          }
        }
      }
    }
  }

  if (g_model.potsWarnMode) {
    for (int i = 0; i < MAX_POTS; i++) {
      if (!IS_POT_SLIDER_AVAILABLE(i)) continue;
      if (g_model.potsWarnEnabled & (1 << i)) {
        if (abs(g_model.potsWarnPosition[i] - GET_LOWRES_POT_POSITION(i)) > 1) {
          if (++numWarnings < 6) {
            drawSource(x, y, MIXSRC_FIRST_POT + i, INVERS);
            const char* symbol;
            auto warn_pos = g_model.potsWarnPosition[i];
            if (IS_SLIDER(i)) {
              symbol =  warn_pos > GET_LOWRES_POT_POSITION(i)
                ? CHAR_UP
                : CHAR_DOWN;
            } else {
              symbol =  warn_pos > GET_LOWRES_POT_POSITION(i)
                ? CHAR_RIGHT
                : CHAR_LEFT;
            }
            lcdDrawText(lcdNextPos, y, symbol, INVERS);
            x = lcdNextPos + 3;
          }
        }
      }
    }
  }

  if (numWarnings >= 6) {
    lcdDrawText(x, y, "...", 0);
  }
}

static void drawPromptMessageBox(const Prompt* p)
{
  drawMessageBox(p->msg ? p->msg : p->title);
  if (p->info) {
    lcdDrawText(WARNING_LINE_X, WARNING_LINE_Y + FH, p->info);
  }
  lcdDrawText(WARNING_LINE_X, WARNING_LINE_Y + 4 * FH + 2,
              p->kind == PROMPT_CONFIRM ? STR_POPUPS_ENTER_EXIT : STR_EXIT_BTN);
}

// PROMPT_CHOICE: the choices in a message box, one selected.
static void runPromptChoice(const Prompt* p, prompt_id_t id, bool entering,
                            event_t event)
{
  static uint8_t selected;
  if (entering) selected = 0;

  drawMessageBox(p->title);
  for (uint8_t i = 0; i < p->choicesCount && i < 3; i++) {
    lcdDrawText(WARNING_LINE_X, WARNING_LINE_Y + (i + 1) * FH, p->choices[i],
                i == selected ? INVERS : 0);
  }

  if (IS_NEXT_EVENT(event)) {
    if (++selected >= p->choicesCount) selected = 0;
  } else if (IS_PREVIOUS_EVENT(event)) {
    selected = (selected ? selected : p->choicesCount) - 1;
  } else if (event == EVT_KEY_BREAK(KEY_ENTER)) {
    promptAnswer(id, PROMPT_CHOICE_FIRST + selected);
  }
}

bool runPromptView(event_t event)
{
  static prompt_id_t lastId = PROMPT_NONE;

  prompt_id_t id;
  const Prompt* p = promptShown(&id);
  if (!p) {
    lastId = PROMPT_NONE;
    return false;
  }
  bool entering = (id != lastId);
  lastId = id;

  switch (p->kind) {
    case PROMPT_CHECKLIST:
      // The text viewer takes the screen and the keys until read.
      if (entering) setModelChecklistFilename();
      reusableBuffer.viewText.pushMenu = false;
      lcdClear();
      menuTextView(entering ? EVT_ENTRY : event);
      if (reusableBuffer.viewText.checklistComplete) promptAnswer(id, PROMPT_OK);
      break;

    case PROMPT_CHOICE:
      runPromptChoice(p, id, entering, event);
      break;

    case PROMPT_MESSAGE:
    case PROMPT_CONFIRM:
      drawPromptMessageBox(p);
      if (event == EVT_KEY_BREAK(KEY_ENTER)) {
        promptAnswer(id, PROMPT_OK);
      } else if (event == EVT_KEY_BREAK(KEY_EXIT)) {
        promptAnswer(id, p->kind == PROMPT_CONFIRM ? PROMPT_CANCEL : PROMPT_OK);
      }
      break;

    default:  // PROMPT_ALERT, PROMPT_SWITCH_WARNING
      if (p->kind == PROMPT_SWITCH_WARNING) {
        drawSwitchWarningScreen(p);
      } else {
        drawAlertBox(p->title, p->msg, p->info ? p->info : STR_PRESSANYKEY);
      }
      // Only a real key press: not EVT_ENTRY, not the rotary encoder. The
      // rest of that key's events must not reach the menu below.
      if (IS_KEY_EVENT(event) && IS_KEY_FIRST(event)) {
        killEvents(event);
        promptAnswer(id, PROMPT_OK);
      }
      break;
  }
  return true;
}
