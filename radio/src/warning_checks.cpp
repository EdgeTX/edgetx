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

#include "warning_checks.h"

#include "edgetx.h"
#include "switches.h"
#include "sdcard.h"
#include "audio.h"
#include "pulses/pulses.h"
#include "tasks/mixer_task.h"
#include "storage/storage.h"
#include "hal/adc_driver.h"
#include "hal/key_driver.h"

#if defined(GUI)
#include "gui/gui_common.h"
#endif

#include <cstdio>
#include <cstring>

// Warning predicates and the input refresh they rely on --------------------

// Refresh the input readings the warning predicates rely on. Kept separate from
// the predicates themselves so they stay pure: the driver (the state machine, or
// the boot/flightReset blocking loops) refreshes once per tick, then queries the
// predicates and the warning views read the same fresh state.
void refreshInputsForWarnings()
{
  if (!mixerTaskRunning()) getADC();
  evalInputs(e_perout_mode_notrainer);
  getMovedSwitch();
}

bool isThrottleWarningAlertNeeded()
{
  if (g_model.disableThrottleWarning) {
    return false;
  }

  uint8_t thr_src = throttleSource2Source(g_model.thrTraceSrc);

  // in case an output channel is choosen as throttle source
  // we assume the throttle stick is the input (no computed channels yet)
  if (thr_src >= MIXSRC_FIRST_CH) {
    thr_src = throttleSource2Source(0);
  }

  int16_t v = getValue(thr_src);

  // TODO: this looks fishy....
  if (g_model.thrTraceSrc && g_model.throttleReversed) {
    v = -v;
  }

  if (g_model.enableCustomThrottleWarning) {
    int16_t idleValue = (int32_t)RESX *
                        (int32_t)g_model.customThrottleWarningPosition /
                        (int32_t)100;
    return abs(v - idleValue) > THRCHK_DEADBAND;
  } else {
#if defined(SURFACE_RADIO) // surface radio, stick centered
    return v > THRCHK_DEADBAND;
#else
    return v > THRCHK_DEADBAND - RESX;
#endif
  }
}

bool isFailsafeWarningRequired()
{
  for (int i=0; i<NUM_MODULES; i++) {
#if defined(MULTIMODULE)
    // use delayed check for MPM
    if (isModuleMultimodule(i)) continue;
#endif
    if (isModuleFailsafeAvailable(i)) {
      ModuleData & moduleData = g_model.moduleData[i];
      if (moduleData.failsafeMode == FAILSAFE_NOT_SET) {
        return true;
      }
    }
  }
  return false;
}

#if defined(MULTIMODULE)
bool isMultiLowPowerWarningRequired()
{
  for (uint8_t i = 0; i < MAX_MODULES; i++) {
    if (isModuleMultimodule(i) &&
        g_model.moduleData[i].multi.lowPowerMode) {
      return true;
    }
  }
  return false;
}
#endif

void checkAlarm() // added by Gohst
{
  if (g_eeGeneral.disableAlarmWarning) {
    return;
  }

  if (IS_SOUND_OFF()) {
    ALERT(STR_ALARMSWARN, STR_ALARMSDISABLED, AU_ERROR);
  }
}

#if defined(GUI)
static void checkRTCBattery()
{
  if (!mixerTaskRunning()) getADC();
  if (getRTCBatteryVoltage() < 200) {
    ALERT(STR_BATTERY, STR_WARN_RTC_BATTERY_LOW, AU_ERROR);
  }
}

// Boot-only steps run in edgeTxInit() before the main loop, without blocking:
// keys already down are silenced (their events must not skip a warning; the
// boot sequence warns if they stay down, see WCS_CHECK_KEYS), and the RTC
// battery is checked (an alert, shown once the main loop runs).
void checkBootSpecificWarnings()
{
  if (keyDown()) {
    killAllEvents();
    pushEvent(0);
  }

  if (!g_eeGeneral.disableRtcWarning) {
    enableVBatBridge();
    checkRTCBattery();
  }
  disableVBatBridge();
}
#endif // GUI

static WarningCheckState s_state = WCS_IDLE;
static WarningCheckContext s_ctx = WCC_MODEL_SWITCH;  // what armed the machine
static bool s_entered = false;     // entry evaluation done for the current state
static bool s_warnActive = false;  // the current state needs its warning
static prompt_id_t s_prompt = PROMPT_NONE;  // that warning, once posted
static tmr10ms_t s_stateStart;     // when the current state was entered

bool warningChecksIdle() { return s_state == WCS_IDLE; }

WarningCheckState activeWarningCheck()
{
  return s_warnActive ? s_state : WCS_IDLE;
}

static void closeWarning()
{
  promptClose(s_prompt, PROMPT_RESOLVED);
  s_prompt = PROMPT_NONE;
}

void warningChecksStart(WarningCheckContext ctx)
{
  // A sequence still running is replaced: its warning goes away.
  closeWarning();
  s_ctx = ctx;
  // The stick-mode change only needs the throttle check; every other context
  // runs the full sequence from the top.
  switch (ctx) {
    case WCC_STICK_MODE: s_state = WCS_CHECK_THROTTLE; break;
    case WCC_BOOT:       s_state = WCS_CHECK_KEYS;     break;
    default:             s_state = WCS_CHECK_SD;       break;
  }
  s_entered = false;
  s_warnActive = false;
}

static void postWarning(uint8_t kind, const char* title, const char* msg,
                        uint8_t sound)
{
  Prompt p = {};
  p.kind = kind;
  p.level = PROMPT_LEVEL_WARNING;
  p.sound = sound;
  p.flags = PROMPT_FLAG_ERROR_LED;
  p.title = title;
  p.msg = msg;
  p.info = STR_PRESS_ANY_KEY_TO_SKIP;
  s_prompt = promptPost(&p);
}

static void postThrottleWarning()
{
  char text[PROMPT_TEXT_LEN];
  if (g_model.enableCustomThrottleWarning) {
    snprintf(text, sizeof(text), "%s (%d%%)", STR_THROTTLE_NOT_IDLE,
             g_model.customThrottleWarningPosition);
  } else {
    strncpy(text, STR_THROTTLE_NOT_IDLE, sizeof(text) - 1);
    text[sizeof(text) - 1] = '\0';
  }
  postWarning(PROMPT_ALERT, STR_THROTTLE_UPPERCASE, text, AU_THROTTLE_ALERT);
}

static void postChecklist()
{
  Prompt p = {};
  p.kind = PROMPT_CHECKLIST;
  p.level = PROMPT_LEVEL_WARNING;
  p.sound = PROMPT_NO_SOUND;
  s_prompt = promptPost(&p);
}

// The current state's warning: posted on the first tick it is needed (again
// on the next tick if the prompt table was full), then done once the pilot
// acknowledged it (or its owner closed it).
static bool warningDone(void (*post)())
{
  if (s_prompt == PROMPT_NONE) {
    post();
    return false;
  }
  return promptResult(s_prompt) != PROMPT_PENDING;
}

// Keys still down after the grace period: name them.
static void postKeysWarning()
{
  char text[PROMPT_TEXT_LEN];
  char* p = text;
  const char* end = text + sizeof(text) - 1;
  uint32_t keys = readKeys() & keysGetSupported();
  for (int i = 0; i < (int)MAX_KEYS && p < end; i++) {
    const char* l = (keys & (1 << i)) ? keysGetLabel(EnumKeys(i)) : nullptr;
    while (l && *l && p < end) *p++ = *l++;
  }
  *p = '\0';
  postWarning(PROMPT_ALERT, STR_KEYSTUCK, text, AU_ERROR);
}

static void postSdWarning()
{
  postWarning(PROMPT_ALERT, STR_SD_CARD, STR_SDCARD_FULL, AU_ERROR);
}

static void postSwitchWarning()
{
  postWarning(PROMPT_SWITCH_WARNING, STR_SWITCHWARN, nullptr, AU_SWITCH_ALERT);
}

static void postFailsafeWarning()
{
  postWarning(PROMPT_ALERT, STR_FAILSAFEWARN, STR_NO_FAILSAFE, AU_ERROR);
}

#if defined(MULTIMODULE)
static void postMultiWarning()
{
  postWarning(PROMPT_ALERT, "MULTI", STR_WARN_MULTI_LOWPOWER, AU_ERROR);
}
#endif

#if defined(EXTERNAL_ANTENNA)
static AntennaPrompt s_antennaPrompt = ANTENNA_PROMPT_NONE;

static void postAntennaWarning()
{
  s_prompt = postAntennaPrompt(s_antennaPrompt);
}
#endif

static void gotoNextState()
{
  s_entered = false;
  s_warnActive = false;
  s_prompt = PROMPT_NONE;
  // The stick-mode context only runs the throttle check, then terminates.
  if (s_ctx == WCC_STICK_MODE) {
    s_state = WCS_COMPLETE;
    return;
  }
  switch (s_state) {
    case WCS_CHECK_KEYS:      s_state = WCS_CHECK_SD;        break;
    case WCS_CHECK_SD:        s_state = WCS_CHECK_THROTTLE;  break;
    case WCS_CHECK_THROTTLE:  s_state = WCS_CHECK_SWITCHES;  break;
    case WCS_CHECK_SWITCHES:  s_state = WCS_CHECK_FAILSAFE;  break;
    case WCS_CHECK_FAILSAFE:  s_state = WCS_CHECK_MULTI;     break;
    case WCS_CHECK_MULTI:     s_state = WCS_CHECK_CHECKLIST; break;
    case WCS_CHECK_CHECKLIST: s_state = WCS_CHECK_ANTENNA; break;
    case WCS_CHECK_ANTENNA:   s_state = WCS_COMPLETE;    break;
    default:                  s_state = WCS_COMPLETE;    break;
  }
}

void warningChecksRun()
{
  if (s_state == WCS_IDLE) return;

  // Refresh the input readings once per tick, then query the pure predicates
  // below; the warning views read the same fresh state.
  refreshInputsForWarnings();

  // Loop so that any run of states that don't need a warning collapses into a
  // single tick (the no-warning case reaches WCS_COMPLETE immediately).
  for (;;) {
    switch (s_state) {
      case WCS_IDLE:
        return;

      case WCS_CHECK_KEYS:
        // Boot only. Keys held at power on get 3 s to be released; still down
        // after that, they are named until released, skipped, or for 5 s.
        if (!s_entered) {
          s_entered = true;
          s_stateStart = get_tmr10ms();
        }
        if (!keyDown()) {
          closeWarning();
          gotoNextState();
          continue;
        }
        if (!s_warnActive) {
          if (get_tmr10ms() - s_stateStart < 300) return;
          s_warnActive = true;
          s_stateStart = get_tmr10ms();
        }
        if (get_tmr10ms() - s_stateStart >= 500) {
          closeWarning();
          gotoNextState();
          continue;
        }
        if (warningDone(postKeysWarning)) { gotoNextState(); continue; }
        return;

      case WCS_CHECK_SD:
        if (!s_entered) { s_entered = true; s_warnActive = sdIsFull(); }
        if (!s_warnActive || warningDone(postSdWarning)) {
          gotoNextState();
          continue;
        }
        return;

      case WCS_CHECK_THROTTLE:
        if (!s_entered) {
          s_entered = true;
          // Don't check the throttle stick if the radio is not calibrated; the
          // stick-mode change is exempt (it always runs the throttle check).
          s_warnActive = (s_ctx == WCC_STICK_MODE ||
                          g_eeGeneral.chkSum == evalChkSum()) &&
                         isThrottleWarningAlertNeeded();
        }
        if (!s_warnActive) { gotoNextState(); continue; }
        // Advance when the stick is lowered (pure predicate, evaluated on this
        // tick's fresh inputs), or when the pilot skips the warning.
        if (!isThrottleWarningAlertNeeded()) {
          closeWarning();
          gotoNextState();
          continue;
        }
        if (warningDone(postThrottleWarning)) { gotoNextState(); continue; }
        return;

      case WCS_CHECK_SWITCHES: {
        uint16_t bad_pots = 0;
        if (!s_entered) {
          s_entered = true;
          s_warnActive = isSwitchWarningRequired(bad_pots);
        }
        if (!s_warnActive) { gotoNextState(); continue; }
        // Advance when the switches/pots are corrected, or when the pilot
        // skips the warning.
        if (!isSwitchWarningRequired(bad_pots)) {
          closeWarning();
          gotoNextState();
          continue;
        }
        if (warningDone(postSwitchWarning)) { gotoNextState(); continue; }
        return;
      }

      case WCS_CHECK_FAILSAFE:
        if (!s_entered) { s_entered = true; s_warnActive = isFailsafeWarningRequired(); }
        if (!s_warnActive || warningDone(postFailsafeWarning)) {
          gotoNextState();
          continue;
        }
        return;

      case WCS_CHECK_MULTI:
#if defined(MULTIMODULE)
        if (!s_entered) { s_entered = true; s_warnActive = isMultiLowPowerWarningRequired(); }
        if (!s_warnActive || warningDone(postMultiWarning)) {
          gotoNextState();
          continue;
        }
        return;
#else
        gotoNextState();
        continue;
#endif

      case WCS_CHECK_CHECKLIST:
#if defined(GUI)
        if (!s_entered) {
          s_entered = true;
          s_warnActive = (g_model.displayChecklist && modelHasNotes());
        }
        if (!s_warnActive || warningDone(postChecklist)) {
          gotoNextState();
          continue;
        }
        return;
#else
        gotoNextState();
        continue;
#endif

      case WCS_CHECK_ANTENNA:
#if defined(EXTERNAL_ANTENNA)
        if (!s_entered) {
          s_entered = true;
          // Applies the flag directly for the silent cases; only a question
          // (confirm/select) needs a prompt.
          s_antennaPrompt = evalAntennaCheck();
          s_warnActive = (s_antennaPrompt != ANTENNA_PROMPT_NONE);
        }
        // The prompt's done function applies the answer before we advance.
        if (!s_warnActive || warningDone(postAntennaWarning)) {
          gotoNextState();
          continue;
        }
        return;
#else
        gotoNextState();
        continue;
#endif

      case WCS_COMPLETE:
        // All checks cleared. Settle into the silence period, announce the
        // model, then run the context-specific terminal action (restart
        // pulses/mixer and/or the model-load tail). The silence period must be
        // started before PLAY_MODEL_NAME() and the terminal action so the model
        // announcement and any startup audio aren't clipped.
        if (s_ctx != WCC_STICK_MODE) START_SILENCE_PERIOD();
        if (s_ctx == WCC_MODEL_SWITCH || s_ctx == WCC_BOOT) PLAY_MODEL_NAME();
        switch (s_ctx) {
          case WCC_MODEL_SWITCH:
            // runtime switch: pulses were stopped in preModelLoad; restart them
            // and run the rest of the model-load tail (audio refs, LUA, failsafe)
            postModelLoadFinish();
            break;
          case WCC_BOOT:
            // boot: postModelLoadFinish() already ran at load time (with the
            // mixer not yet started, so it skipped pulses); just start pulses now
            pulsesStart();
            break;
          case WCC_STICK_MODE:
            // stick-mode change: the caller stopped the mixer; restart it
            mixerTaskStart();
            break;
          case WCC_FLIGHT_RESET:
            // flight reset never stopped pulses and must not reload the model
            break;
        }
        s_state = WCS_IDLE;
        s_warnActive = false;
        s_entered = false;
        s_prompt = PROMPT_NONE;
        return;
    }
  }
}
