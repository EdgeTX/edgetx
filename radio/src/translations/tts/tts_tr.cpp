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

enum TurkishPrompts {
  TR_PROMPT_HUNDRED = 100,
  TR_PROMPT_THOUSAND = 109,
  TR_PROMPT_MINUS = 111,
  TR_PROMPT_POINT = 112,
  TR_PROMPT_MILLION = 113,
  TR_PROMPT_BILLION = 114,
  TR_PROMPT_PER_SECOND = 115,
  TR_PROMPT_PER_HOUR = 116,
  TR_PROMPT_PER_MINUTE = 117,
};

static void tr_playInteger(uint32_t number, uint8_t id, int8_t fragmentVolume)
{
  if (number == 0) {
    PUSH_NUMBER_PROMPT(0);
    return;
  }

  static const uint16_t scales[] = {
    TR_PROMPT_BILLION, TR_PROMPT_MILLION, TR_PROMPT_THOUSAND
  };
  uint32_t divisor = 1000000000;
  for (auto scale : scales) {
    uint32_t group = number / divisor;
    if (group) {
      // "bir milyon", but "bin" and "yüz" without "bir".
      if (group > 1 || scale != TR_PROMPT_THOUSAND)
        tr_playInteger(group, id, fragmentVolume);
      PUSH_NUMBER_PROMPT(scale);
      number %= divisor;
    }
    divisor /= 1000;
  }

  if (number >= 100) {
    if (number >= 200)
      PUSH_NUMBER_PROMPT(number / 100);
    PUSH_NUMBER_PROMPT(TR_PROMPT_HUNDRED);
    number %= 100;
  }
  if (number >= 10)
    PUSH_NUMBER_PROMPT(number / 10 * 10);
  if (number % 10)
    PUSH_NUMBER_PROMPT(number % 10);
}

I18N_PLAY_FUNCTION(tr, playNumber, getvalue_t number, uint8_t unit, uint8_t att)
{
  switch (unit) {
    case UNIT_METERS_PER_SECOND:
    case UNIT_FEET_PER_SECOND:
      PUSH_NUMBER_PROMPT(TR_PROMPT_PER_SECOND);
      break;
    case UNIT_KMH:
    case UNIT_MPH:
      PUSH_NUMBER_PROMPT(TR_PROMPT_PER_HOUR);
      break;
    case UNIT_RPMS:
    case UNIT_MILLILITERS_PER_MINUTE:
      PUSH_NUMBER_PROMPT(TR_PROMPT_PER_MINUTE);
      break;
  }

  if (number < 0)
    PUSH_NUMBER_PROMPT(TR_PROMPT_MINUS);
  if (unit == UNIT_PERCENT)
    PUSH_UNIT_PROMPT(unit, 0);

  uint32_t value = number < 0 ? -uint32_t(number) : uint32_t(number);
  int mode = MODE(att);
  unsigned divisor = mode == 2 ? 100 : mode == 1 ? 10 : 1;
  tr_playInteger(value / divisor, id, fragmentVolume);
  unsigned fraction = value % divisor;
  if (fraction) {
    PUSH_NUMBER_PROMPT(TR_PROMPT_POINT);
    if (mode == 2) {
      if (fraction < 10)
        PUSH_NUMBER_PROMPT(0);
      else if (fraction % 10 == 0)
        fraction /= 10;
    }
    tr_playInteger(fraction, id, fragmentVolume);
  }

  if (unit && unit != UNIT_PERCENT)
    PUSH_UNIT_PROMPT(unit, 0);
}

I18N_PLAY_FUNCTION(tr, playDuration, int seconds PLAY_DURATION_ATT)
{
  if (seconds < 0)
    PUSH_NUMBER_PROMPT(TR_PROMPT_MINUS);

  uint32_t duration = seconds < 0 ? -uint32_t(seconds) : uint32_t(seconds);
  if (IS_PLAY_LONG_TIMER())
    duration += 30;

  unsigned hours = duration / 3600;
  unsigned minutes = duration / 60 % 60;
  if (IS_PLAY_TIME()) {
    PUSH_UNIT_PROMPT(UNIT_HOURS, 0);
    tr_playInteger(hours, id, fragmentVolume);
    if (minutes) {
      if (minutes < 10)
        PUSH_NUMBER_PROMPT(0);
      tr_playInteger(minutes, id, fragmentVolume);
    }
    return;
  }

  if (hours)
    PLAY_NUMBER(hours, UNIT_HOURS, 0);
  if (minutes)
    PLAY_NUMBER(minutes, UNIT_MINUTES, 0);
  if (!IS_PLAY_LONG_TIMER() && duration % 60)
    PLAY_NUMBER(duration % 60, UNIT_SECONDS, 0);
  else if (!hours && !minutes)
    PUSH_NUMBER_PROMPT(0);
}

LANGUAGE_PACK_DECLARE(tr, STR_VOICE_TURKISH);
