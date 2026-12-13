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

#include "switch_warn_dialog.h"

#include "switches.h"

#if defined(RADIO_G11P) && !defined(SIMU)
#include "hal/adc_driver.h"
#include "hal/watchdog_driver.h"
#include "targets/st16/g11p_switch_sample.h"
#include "tasks/mixer_task.h"

extern bool isThrottleWarningAlertNeeded();

namespace {

bool monitorThrottle()
{
  return !g_model.disableThrottleWarning && g_eeGeneral.chkSum == evalChkSum();
}

// Only the controls selected in this model may delay its startup. In
// particular, SW1/K6/K7 are toggles, not 3-position startup checks.
swarnstate_t warningMask(int i)
{
  if (!SWITCH_WARNING_ALLOWED(i)) return 0;
  const auto mask = swarnstate_t(7) << (3 * i);
  return (g_model.switchWarning & mask) ? mask : 0;
}

bool monitored()
{
  if (monitorThrottle()) return true;
  for (int i = 0; i < switchGetMaxSwitches(); ++i)
    if (warningMask(i)) return true;
  if (g_model.potsWarnMode) {
    for (int i = 0; i < adcGetMaxInputs(ADC_INPUT_FLEX); ++i)
      if (IS_POT_SLIDER_AVAILABLE(i) && (g_model.potsWarnEnabled & (1 << i)))
        return true;
  }
  return false;
}

struct Observation {
  bool fresh;
  bool repeat;
  bool match;
  swarnstate_t invalid;
  bool throttle;
};

Observation observe(uint32_t& previous)
{
  // The standard check refreshes ADC itself before the mixer is running.
  // Its normal switch decoder holds a cached position (initially MID) in
  // the gaps between plateaus. A cached match is not a valid observation.
  const bool live = mixerTaskRunning();
  const uint32_t before = g11pInputPublication;
  uint16_t pots = 0;
  bool match = !isSwitchWarningRequired(pots);
  const uint32_t sample = g11pInputPublication;
  swarnstate_t invalid = 0;
  constexpr uint8_t channels[] = {0, g11p_switch::sw2, g11p_switch::sw3,
                                 g11p_switch::sw4, 0, 0, g11p_switch::tr4};
  for (unsigned i = 0; i < DIM(channels); ++i) {
    if (!channels[i] || !warningMask(i)) continue;
    int position = 0;
    if (!g11p_switch::decode(channels[i], getAnalogValue(channels[i]),
                             1, 2, 3, position))
      invalid |= warningMask(i);
  }
  const bool throttle = monitorThrottle() && isThrottleWarningAlertNeeded();
  // Require a new completed scan, not a second poll of the same buffer.
  // Reject a concurrent publication during the observation as well.
  const bool coherent = sample == g11pInputPublication &&
                        (live ? sample == before : sample != before);
  // The mixer can publish more slowly than the GUI polls. A duplicate
  // never advances a timer. The next fresh sample must be within 60 ms.
  const bool repeat = live && coherent && sample == previous;
  const bool fresh = coherent && sample != previous;
  previous = sample;
  return {fresh, repeat, fresh && match && !invalid && !throttle, invalid, throttle};
}
} // namespace

bool SwitchWarnDialog::required()
{
  if (!monitored()) return false;
  // Qualify a correct start quietly. Limit only the time before showing
  // the warning, never how long it stays on screen.
  g11p_control::Stable matched;
  uint32_t publication = g11pInputPublication;
  const uint32_t start = RTOS_GET_MS();
  do {
    WDG_RESET();
    const auto obs = observe(publication);
    const uint32_t now = RTOS_GET_MS();
    if (!obs.repeat) {
      if (matched.update(now, obs.match, g11p_control::stableMs)) return false;
      if (!obs.match && now - start >= 100) return true;
    }
    RTOS_WAIT_MS(10);
  } while (RTOS_GET_MS() - start < 450);
  return true;
}
#endif

SwitchWarnDialog::SwitchWarnDialog() :
#if defined(RADIO_G11P) && !defined(SIMU)
    // An action would create a clickable child with its own close handler.
    FullScreenDialog(WARNING_TYPE_ALERT, STR_SWITCHWARN, "Checking...")
#else
    FullScreenDialog(WARNING_TYPE_ALERT, STR_SWITCHWARN, "",
                     STR_PRESS_ANY_KEY_TO_SKIP)
#endif
{
#if !defined(RADIO_G11P) || defined(SIMU)
  last_bad_switches = 0xff;
  last_bad_pots = 0x0;
#endif
  setCloseCondition(std::bind(&SwitchWarnDialog::warningInactive, this));
}

void SwitchWarnDialog::delayedInit()
{
  lv_label_set_long_mode(messageLabel->getLvObj(), LV_LABEL_LONG_WRAP);
  AUDIO_ERROR_MESSAGE(AU_SWITCH_ALERT);
}

bool SwitchWarnDialog::warningInactive()
{
#if defined(RADIO_G11P) && !defined(SIMU)
  const auto obs = observe(publication);
  const auto now = RTOS_GET_MS();
  if (obs.repeat) {
    if (now - matched.previous > 60) fresh = false;
    return false;
  }
  fresh = obs.fresh;
  invalid = obs.invalid;
  throttleAlert = obs.throttle;
  if (!matched.update(now, obs.match, g11p_control::stableMs)) return false;
  // Do not leak this screen's queued key or a held key into the next alert.
  killAllEvents();
  (void)getEvent();
  return true;
#else
  uint16_t bad_pots = 0;

  if (!isSwitchWarningRequired(bad_pots)) return true;

  if (last_bad_switches != switches_states || last_bad_pots != bad_pots) {
    last_bad_pots = bad_pots;
    last_bad_switches = switches_states;
  }

  return false;
#endif
}

void SwitchWarnDialog::checkEvents()
{
  if (!running) return;

  FullScreenDialog::checkEvents();

  std::string warn_txt;
  swarnstate_t states = g_model.switchWarning;
  for (int i = 0; i < MAX_SWITCHES; ++i) {
    if (SWITCH_WARNING_ALLOWED(i)) {
      swarnstate_t mask = ((swarnstate_t)0x07 << (i * 3));
      if (states & mask) {
#if defined(RADIO_G11P) && !defined(SIMU)
        const bool unknown = (invalid & mask) != 0;
#else
        constexpr bool unknown = false;
#endif
        if (unknown || (switches_states & mask) != (states & mask)) {
          swarnstate_t state = (states >> (i * 3)) & 0x07;
          warn_txt +=
              getSwitchPositionName(SWSRC_FIRST_SWITCH + i * 3 + state - 1);
          warn_txt += unknown ? "? " : " ";
        }
      }
    }
  }

  if (g_model.potsWarnMode) {
    if (!warn_txt.empty()) {
      warn_txt += '\n';
    }
    for (int i = 0; i < MAX_POTS; i++) {
      if (!IS_POT_SLIDER_AVAILABLE(i)) {
        continue;
      }
      if ((g_model.potsWarnEnabled & (1 << i))) {
        if (abs(g_model.potsWarnPosition[i] - GET_LOWRES_POT_POSITION(i)) > 1) {
          warn_txt += STR_CHAR_POT;
          warn_txt += getPotLabel(i);
          warn_txt += " ";
        }
      }
    }
  }

#if defined(RADIO_G11P) && !defined(SIMU)
  if (throttleAlert) {
    if (!warn_txt.empty()) warn_txt += '\n';
    if (g_model.enableCustomThrottleWarning) {
      warn_txt += "TH idle: " + std::to_string(int(g_model.customThrottleWarningPosition)) + "%";
    } else if (g_model.thrTraceSrc && throttleSource2Source(g_model.thrTraceSrc) < MIXSRC_FIRST_CH) {
      warn_txt += "TH source: idle";
    } else {
      warn_txt += "Center trigger";
    }
  }
  if (!fresh) warn_txt = "Waiting for ADC";
  else if (warn_txt.empty()) warn_txt = "Checking...";
#endif
  messageLabel->setText(warn_txt);
}

ThrottleWarnDialog::ThrottleWarnDialog(const char* msg) :
    FullScreenDialog(WARNING_TYPE_ALERT, TR_THROTTLE_UPPERCASE, msg,
                     STR_PRESS_ANY_KEY_TO_SKIP)
{
  setCloseCondition(std::bind(&ThrottleWarnDialog::warningInactive, this));
}

void ThrottleWarnDialog::delayedInit()
{
  lv_label_set_long_mode(messageLabel->getLvObj(), LV_LABEL_LONG_WRAP);
  AUDIO_ERROR_MESSAGE(AU_THROTTLE_ALERT);
}

bool ThrottleWarnDialog::warningInactive()
{
  extern bool isThrottleWarningAlertNeeded();
  return !isThrottleWarningAlertNeeded();
}
