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

static void drawPromptMessageBox(const Prompt* p)
{
  drawMessageBox(p->msg ? p->msg : p->title);
  if (p->info) {
    lcdDrawText(WARNING_LINE_X, WARNING_LINE_Y + FH, p->info);
  }
  lcdDrawText(WARNING_LINE_X, WARNING_LINE_Y + 4 * FH + 2,
              p->kind == PROMPT_CONFIRM ? STR_POPUPS_ENTER_EXIT : STR_EXIT_BTN);
}

bool runPromptView(event_t event)
{
  prompt_id_t id;
  const Prompt* p = promptShown(&id);
  if (!p) return false;

  switch (p->kind) {
    case PROMPT_MESSAGE:
    case PROMPT_CONFIRM:
      drawPromptMessageBox(p);
      if (event == EVT_KEY_BREAK(KEY_ENTER)) {
        promptAnswer(id, PROMPT_OK);
      } else if (event == EVT_KEY_BREAK(KEY_EXIT)) {
        promptAnswer(id, p->kind == PROMPT_CONFIRM ? PROMPT_CANCEL : PROMPT_OK);
      }
      break;

    default:  // PROMPT_ALERT
      drawAlertBox(p->title, p->msg, p->info ? p->info : STR_PRESSANYKEY);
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
