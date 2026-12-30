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

#include <stdlib.h>
#include <string.h>

#include "edgetx.h"
#include "rtif/rtif_proto.h"
#include "rtif/ui/rtif_ui.h"

using namespace rtif;

template <class T>
static T as(const uint8_t* p)
{
  T value;
  memcpy(&value, p, sizeof(value));
  return value;
}

// A repetition of a sound that still plays is dropped, as on a radio without a
// split. The RT does not know what plays.
static void playFile(const uint8_t* p, uint8_t len)
{
  const auto e = as<EvPlayFile>(p);
  if (IS_PLAYING(e.playId)) return;
  CustomFunctionData cfn = {};
  cfn.func = e.background ? FUNC_BACKGND_MUSIC : FUNC_PLAY_TRACK;
  memcpy(cfn.play.name, p + sizeof(e), len - sizeof(e));
  playCustomFunctionFile(&cfn, e.playId);
}

static void playSnapshot(const EvPlayValue& e)
{
  if (abs(e.source) > MIXSRC_LAST_TELEM || IS_PLAYING(e.playId)) return;
  playValue(e.source, e.value, e.playId, USE_SETTINGS_VOLUME);
}

static void play(const uint8_t* p, uint8_t len)
{
  switch (p[0]) {
    case PLAY_FILE:
      playFile(p, len);
      break;
    case PLAY_VALUE:
      playSnapshot(as<EvPlayValue>(p));
      break;
    case PLAY_DURATION:
      playDuration(as<EvPlayDuration>(p).seconds, 0, 0);
      break;
    case PLAY_MODEL_EVENT: {
      const auto e = as<EvPlayModelEvent>(p);
      playModelEvent(e.category, e.index, e.on);
      break;
    }
    case PLAY_TRIM:
      audioTrimPress(as<EvPlayTrim>(p).value);
      break;
    case PLAY_COUNTDOWN: {
      const auto e = as<EvPlayCountdown>(p);
      audioTimerCountdown(e.timer, e.value);
      break;
    }
  }
}

// These wait for the user. Meanwhile the main loop polls the link.
static void popup(uint8_t msgId)
{
  cancelSplash();  // it would cover the popup
  switch (msgId) {
    case RTIF_POPUP_BIND_OK:
      POPUP_INFORMATION(STR_BIND_OK);
      break;
    case RTIF_POPUP_REGISTER_OK:
      POPUP_INFORMATION(STR_REG_OK);
      break;
    case RTIF_POPUP_MODULE_INFO_UPGRADE:
    case RTIF_POPUP_MODULE_AUTH_UPGRADE:
      POPUP_WARNING(STR_MODULE_UPGRADE_ALERT);
      break;
    case RTIF_POPUP_MODULE_AUTH_FAILURE:
      POPUP_INFORMATION(STR_AUTH_FAILURE);
      break;
    case RTIF_POPUP_ANTENNA:
      POPUP_WARNING(STR_WARNING, STR_ANTENNAPROBLEM);
      break;
    case RTIF_POPUP_TELEMETRY_FULL:
      POPUP_WARNING(STR_TELEMETRYFULL);
      break;
    case RTIF_POPUP_MULTI_NO_FAILSAFE:
      ALERT(STR_FAILSAFEWARN, STR_NO_FAILSAFE, AU_ERROR);
      break;
  }
}

void rtifUiEvent(uint8_t type, const uint8_t* p, uint8_t len)
{
  switch (type) {
    case MSG_EV_PLAY:
      play(p, len);
      break;
#if defined(HAPTIC)
    case MSG_EV_HAPTIC:
      haptic.event(as<EvHaptic>(p).event);
      break;
#endif
    case MSG_EV_DISPLAY:
      trimsDisplayTimer = 200;  // 2 seconds
      trimsDisplayMask |= as<EvDisplay>(p).trims;
      break;
#if defined(MULTIMODULE)
    case MSG_EV_MODULE:
      setMultiBindStatus(as<EvModule>(p).module, MULTI_BIND_FINISHED);
      break;
#endif
    case MSG_EV_POPUP:
      popup(as<EvPopup>(p).msgId);
      break;
  }
}
