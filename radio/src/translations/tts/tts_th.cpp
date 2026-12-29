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

// Thai number prompts in SOUNDS/th/ (the same numbers as the Chinese pack):
//   0-99     whole words, 21 = ยี่สิบเอ็ด
//   100-108  หนึ่งร้อย .. เก้าร้อย
//   109      พัน (thousand; 15000 is read สิบห้าพัน)
//   110      เอ็ด (a final one after a hundred or a thousand: 101 = หนึ่งร้อยเอ็ด)
//   111      ลบ (minus)
//   167-176  จุดศูนย์ .. จุดเก้า (.0 - .9)
// Thai nouns have no plural: a unit always plays its first form.
enum ThaiPrompts {
  TH_PROMPT_NUMBERS_BASE = 0,
  TH_PROMPT_ZERO = TH_PROMPT_NUMBERS_BASE + 0,
  TH_PROMPT_HUNDRED = TH_PROMPT_NUMBERS_BASE + 100,
  TH_PROMPT_THOUSAND = TH_PROMPT_NUMBERS_BASE + 109,
  TH_PROMPT_ET = TH_PROMPT_NUMBERS_BASE + 110,
  TH_PROMPT_MINUS = TH_PROMPT_NUMBERS_BASE + 111,
  TH_PROMPT_POINT_BASE = TH_PROMPT_NUMBERS_BASE + 167,
};

I18N_PLAY_FUNCTION(th, playNumber, getvalue_t number, uint8_t unit, uint8_t att)
{
  if (number < 0) {
    PUSH_NUMBER_PROMPT(TH_PROMPT_MINUS);
    number = -number;
  }

  int8_t mode = MODE(att);
  if (mode > 0) {
    uint8_t rem2 = 0;
    if (mode == 2) {
      div_t qr2 = div((int)number, 10);
      number = qr2.quot;
      rem2 = qr2.rem;
    }
    div_t qr = div((int)number, 10);
    if (qr.rem || (mode == 2 && rem2)) {
      PLAY_NUMBER(qr.quot, 0, 0);
      PUSH_NUMBER_PROMPT(TH_PROMPT_POINT_BASE + qr.rem);
      if (mode == 2 && rem2) {
        PLAY_NUMBER(rem2, 0, 0);
      }
      number = -1;
    } else {
      number = qr.quot;
    }
  }

  bool after = false;  // a thousand or a hundred came before
  if (number >= 1000) {
    PLAY_NUMBER(number / 1000, 0, 0);
    PUSH_NUMBER_PROMPT(TH_PROMPT_THOUSAND);
    number %= 1000;
    if (number == 0) number = -1;
    after = true;
  }
  if (number >= 100) {
    PUSH_NUMBER_PROMPT(TH_PROMPT_HUNDRED + (number / 100) - 1);
    number %= 100;
    if (number == 0) number = -1;
    after = true;
  }
  if (number == 1 && after) {
    PUSH_NUMBER_PROMPT(TH_PROMPT_ET);
  } else if (number >= 0) {
    PUSH_NUMBER_PROMPT(TH_PROMPT_ZERO + number);
  }

  if (unit) {
    PUSH_UNIT_PROMPT(unit, 0);
  }
}

I18N_PLAY_FUNCTION(th, playDuration, int seconds PLAY_DURATION_ATT)
{
  if (seconds == 0) {
    PLAY_NUMBER(seconds, 0, 0);
    return;
  }

  if (seconds < 0) {
    PUSH_NUMBER_PROMPT(TH_PROMPT_MINUS);
    seconds = -seconds;
  }

  if (IS_PLAY_LONG_TIMER()) {
    seconds += 30;
  }

  int hours = seconds / 3600;
  seconds = seconds % 3600;
  int minutes = seconds / 60;
  seconds = seconds % 60;

  if (hours > 0 || IS_PLAY_TIME()) {
    PLAY_NUMBER(hours, UNIT_HOURS, 0);
  }
  if (minutes > 0) {
    PLAY_NUMBER(minutes, UNIT_MINUTES, 0);
  }
  if (!IS_PLAY_LONG_TIMER() && seconds > 0) {
    PLAY_NUMBER(seconds, UNIT_SECONDS, 0);
  }
}

LANGUAGE_PACK_DECLARE(th, STR_VOICE_THAI);
