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

#include "rtif/rt/rtif_rt_audio.h"

#include <string.h>

#include "edgetx.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rtif_config.h"

using namespace rtif;

tmr10ms_t timeAutomaticPromptsSilence = 0;

template <class T>
static void sendPlay(const T& payload)
{
  rtifEvent(MSG_EV_PLAY, &payload, sizeof(payload));
}

// The radio plays the sound with its present setting
static bool isSoundOn(unsigned int index)
{
  return g_eeGeneral.beepMode >=
         (index <= AU_ERROR ? e_mode_alarms : e_mode_nokeys);
}

static bool isAlarm(unsigned int index)
{
  switch (index) {
    case AU_TX_BATTERY_LOW:
    case AU_RSSI_ORANGE:
    case AU_RSSI_RED:
    case AU_TELEMETRY_LOST:
    case AU_TIMER1_ELAPSED:
    case AU_TIMER2_ELAPSED:
    case AU_TIMER3_ELAPSED:
      return true;
  }
  return false;
}

void audioEvent(unsigned int index)
{
  if (index == AU_NONE) return;
  if (isAlarm(index) && isSoundOn(index) && !rtifUiInformed())
    boardPattern(PATTERN_ALARM);
#if defined(HAPTIC)
  haptic.event(index);
#endif
  const EvAudio e = {(uint8_t)index};
  rtifEvent(MSG_EV_AUDIO, &e, sizeof(e));
}

void audioTrimPress(int value)
{
  sendPlay(EvPlayTrim{PLAY_TRIM, (int16_t)value});
}

void audioTimerCountdown(uint8_t timer, int value)
{
  sendPlay(EvPlayCountdown{PLAY_COUNTDOWN, timer, value});
#if defined(HAPTIC)
  countdownHaptic(timer, value);
#endif
}

void playModelEvent(uint8_t category, uint8_t index, event_t event)
{
  if (IS_SILENCE_PERIOD_ELAPSED())
    sendPlay(
        EvPlayModelEvent{PLAY_MODEL_EVENT, category, index, (uint8_t)event});
}

void rtifPlayDuration(int seconds, uint8_t, uint8_t)
{
  sendPlay(EvPlayDuration{PLAY_DURATION, seconds});
}

void rtifPlayFile(const char* name, uint8_t flags, uint8_t id)
{
  struct {
    EvPlayFile head;
    char name[LEN_FUNCTION_NAME];
  } e;
  e.head = {PLAY_FILE, id, (uint8_t)((flags & PLAY_BACKGROUND) != 0)};
  const uint8_t len = strnlen(name, sizeof(e.name));
  memcpy(e.name, name, len);
  rtifEvent(MSG_EV_PLAY, &e, sizeof(e.head) + len);
}

void rtifPlayValue(mixsrc_t source, uint8_t id)
{
  sendPlay(EvPlayValue{PLAY_VALUE, id, (int16_t)source, getValue(source)});
}

void rtifHaptic(uint8_t event)
{
#if defined(HAPTIC)
  haptic.event(event);
#else
  const EvHaptic e = {event};
  rtifEvent(MSG_EV_HAPTIC, &e, sizeof(e));
#endif
}
