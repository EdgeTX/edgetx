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

#include "power_state.h"

#include "edgetx.h"
#include "hal/usb_driver.h"
#include "inactivity_timer.h"
#include "trainer.h"

#if !defined(SIMU) && defined(PWR_BUTTON_PRESS)

uint32_t pwrShutdownDelay()
{
#if defined(PWR_BUTTON_MANAGED)
  // The power controller has already applied the hold delay.
  return 0;
#else
#if !defined(PWR_BUTTON_DUAL)
  // Instant off when both power buttons are pressed.
  if (pwrForcePressed())
    return 0;
#endif
  return pwrDelayTime(g_eeGeneral.pwrOffSpeed);
#endif
}

static uint32_t pwr_press_time = 0;

uint32_t powerOffPressDuration()
{
  if (pwr_press_time == 0)
    return 0;

  return get_tmr10ms() - pwr_press_time;
}

bool pwrOffDueToInactivity()
{
  uint8_t inactivityLimit = g_eeGeneral.pwrOffIfInactive;
  static tmr10ms_t lastConnectedTime = 0;

  tmr10ms_t currentTime = get_tmr10ms();

  if (TELEMETRY_STREAMING() ||
      (usbPlugged() && getSelectedUsbMode() != USB_UNSELECTED_MODE) ||
      isTrainerValid())
    lastConnectedTime = currentTime;

  bool inactivityShutdown =
      inactivityLimit && inactivity.counter > 60u * inactivityLimit &&
      (currentTime - lastConnectedTime) / 100u > 60u * inactivityLimit;

  return inactivityShutdown;
}

// --- state machine ---------------------------------------------------------

enum PwrState : uint8_t {
  PWR_ST_ON,        // powered, button not (yet) held for shutdown
  PWR_ST_PRESSING,  // button held, animation counting down to the shutdown delay
  PWR_ST_CONFIRM,   // delay reached but something still connected: confirm needed
  PWR_ST_PAUSED,    // shutdown cancelled by the user; wait for button release
  PWR_ST_OFF,       // shutdown confirmed; the task loops will tear the radio down
};

static uint8_t s_state = PWR_ST_ON;
static const char* s_message = nullptr;

// Per-prompt "the user already answered yes" flags, so confirming one prompt
// advances to the next instead of re-asking. Reset when the press ends.
static bool s_usbConfirmed = false;
static bool s_modelConfirmed = false;
static bool s_trainerConfirmed = false;
#if defined(SHUTDOWN_CONFIRMATION)
static bool s_shutdownConfirmed = false;
#endif

// Live connection predicates (mirror the disable-*-alarm settings).
static bool usbStillConnected()
{
  return usbPlugged() && getSelectedUsbMode() != USB_UNSELECTED_MODE;
}

static bool modelStillPowered()
{
  return TELEMETRY_STREAMING() && !g_eeGeneral.disableRssiPoweroffAlarm;
}

static bool trainerStillConnected()
{
  return isTrainerConnected() && !g_eeGeneral.disableTrainerPoweroffAlarm;
}

// The confirmation prompt still outstanding, evaluated live each tick so a
// connection that goes away on its own (USB unplugged, telemetry lost) advances
// the sequence without any user action (replaces the old closeCondition poll).
static PowerOffPrompt computePrompt()
{
  if (usbStillConnected() && !s_usbConfirmed) return PWR_PROMPT_USB;
  if (modelStillPowered() && !s_modelConfirmed) return PWR_PROMPT_MODEL;
  if (trainerStillConnected() && !s_trainerConfirmed) return PWR_PROMPT_TRAINER;
#if defined(SHUTDOWN_CONFIRMATION)
  if (!s_shutdownConfirmed) return PWR_PROMPT_SHUTDOWN;
#endif
  return PWR_PROMPT_NONE;
}

static void resetConfirmations()
{
  s_usbConfirmed = false;
  s_modelConfirmed = false;
  s_trainerConfirmed = false;
#if defined(SHUTDOWN_CONFIRMATION)
  s_shutdownConfirmed = false;
#endif
}

static uint32_t enterPowerOff()
{
#if defined(HAPTIC)
  if (!g_eeGeneral.disablePwrOnOffHaptic &&
      (g_eeGeneral.hapticMode != e_mode_quiet))
    haptic.play(15, 3, PLAY_NOW);
#endif
  s_state = PWR_ST_OFF;
  return e_power_off;
}

bool powerOffPending()
{
  return s_state == PWR_ST_PRESSING || s_state == PWR_ST_CONFIRM;
}

PowerOffPrompt activePowerPrompt()
{
  return (s_state == PWR_ST_CONFIRM) ? computePrompt() : PWR_PROMPT_NONE;
}

const char* powerShutdownMessage() { return s_message; }

void acknowledgePowerOff()
{
  // Confirm the prompt currently being shown; computePrompt() returns the same
  // prompt the view is displaying (machine and view are in lockstep per tick).
  switch (computePrompt()) {
    case PWR_PROMPT_USB:     s_usbConfirmed = true; break;
    case PWR_PROMPT_MODEL:   s_modelConfirmed = true; break;
    case PWR_PROMPT_TRAINER: s_trainerConfirmed = true; break;
#if defined(SHUTDOWN_CONFIRMATION)
    case PWR_PROMPT_SHUTDOWN: s_shutdownConfirmed = true; break;
#endif
    default: break;
  }
}

void cancelPowerOff()
{
  // Abort the shutdown entirely; stay on until the button is released.
  s_state = PWR_ST_PAUSED;
}

uint32_t pwrCheck()
{
  if (s_state == PWR_ST_OFF)
    return e_power_off;

  bool inactivityShutdown = pwrOffDueToInactivity();

#if defined(PWR_BUTTON_MANAGED)
  // Off at once unless something still connected needs confirming.
  if (pwrPressed() && !usbStillConnected() && !modelStillPowered() &&
      !trainerStillConnected())
    return enterPowerOff();
#endif

  bool pressed = pwrDelayHoldActive();

  if (!pressed && !inactivityShutdown) {
    // Button released / nothing forcing a shutdown: back to the resting state.
    if (s_state != PWR_ST_ON) {
      s_state = PWR_ST_ON;
      pwr_press_time = 0;
      s_message = nullptr;
      resetConfirmations();
    }
    return e_power_on;
  }

  if (!inactivityShutdown) {
    inactivityTimerReset(ActivitySource::Keys);
#if defined(PWR_BUTTON_DUAL_KEY1)
    // The chord keys must not also act as normal keys.
    killEvents(PWR_BUTTON_DUAL_KEY1);
#if defined(PWR_BUTTON_DUAL_KEY2)
    killEvents(PWR_BUTTON_DUAL_KEY2);
#endif
#endif
  }

  // Cancelled: keep the radio on, just wait for the button to be released
  // (handled by the !pressed branch above).
  if (s_state == PWR_ST_PAUSED)
    return e_power_on;

  // Label shown over the animation while a model is still powered.
  s_message = TELEMETRY_STREAMING() ? STR_MODEL_STILL_POWERED : nullptr;

  if (s_state == PWR_ST_ON) {
    if (pwr_press_time == 0) {
      // First tick of a fresh press: arm the timer and announce "still powered".
      // Stay on the main view for this tick (no animation yet), like the old code.
      pwr_press_time = get_tmr10ms();
      if (s_message && !g_eeGeneral.disableRssiPoweroffAlarm)
        audioEvent(AU_MODEL_STILL_POWERED);
      return e_power_on;
    }
    // Held into a second tick: start counting down / animating.
    s_state = PWR_ST_PRESSING;
  }

  if (g_eeGeneral.backlightMode != e_backlight_mode_off)
    BACKLIGHT_ENABLE();

  if (s_state == PWR_ST_PRESSING) {
    if (get_tmr10ms() - pwr_press_time > pwrShutdownDelay()) {
      // Delay reached: confirm if anything is still connected, else power off.
      if (computePrompt() != PWR_PROMPT_NONE) {
        s_state = PWR_ST_CONFIRM;
        return e_power_press;
      }
      return enterPowerOff();
    }
    return e_power_press;  // still animating
  }

  // PWR_ST_CONFIRM: the view shows the dialog; power off once every outstanding
  // prompt has been confirmed or has cleared on its own.
  if (computePrompt() == PWR_PROMPT_NONE)
    return enterPowerOff();

  return e_power_press;
}

#else  // SIMU or hard power switch: no shutdown state machine to drive.

bool powerOffPending() { return false; }
PowerOffPrompt activePowerPrompt() { return PWR_PROMPT_NONE; }
const char* powerShutdownMessage() { return nullptr; }
void acknowledgePowerOff() {}
void cancelPowerOff() {}

// No animation here; return 0 so the views' drawShutdownAnimation() no-ops.
uint32_t powerOffPressDuration() { return 0; }
uint32_t pwrShutdownDelay() { return 0; }

#endif  // !SIMU && PWR_BUTTON_PRESS

#if !defined(GUI)
// No GUI: nothing to render, and shutdown is immediate anyway.
bool drawPowerOffView() { return false; }
#endif
