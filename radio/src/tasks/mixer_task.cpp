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

#include "tasks.h"
#include "storage/persistent_ram.h"
#include "mixer_task.h"
#include "mixer_scheduler.h"

#include "os/task.h"

#include "edgetx.h"
#include "switches.h"
#include "hal/usb_driver.h"

#include "hal/watchdog_driver.h"

#if defined(HALL_SYNC) && !defined(SIMU)
#include "stm32_gpio.h"
#include "hal/gpio.h"
#endif

#if defined(FLYSKY_GIMBAL)
  #include "flysky_gimbal_driver.h"
#endif

task_handle_t mixerTaskId;
TASK_DEFINE_STACK(mixerStack, MIXER_STACK_SIZE);

// mixer hold this mutex while computing
// channels and sending them out
static mutex_handle_t mixerMutex;

// The mixer will start in 'paused' mode
// and start working properly once
// mixerTaskStart() has been called.
static bool _mixer_started = false;
static bool _mixer_running = false;
static bool _mixer_initialized = false;

void mixerTaskLock()
{
  mutex_lock(&mixerMutex);
}

// returns true if the lock could be acquired
bool mixerTaskTryLock()
{
  return mutex_trylock(&mixerMutex);
}

void mixerTaskUnlock()
{
  mutex_unlock(&mixerMutex);
}

void mixerTaskInit()
{
  mixerSchedulerInit();
  mutex_create(&mixerMutex);
  _mixer_initialized = true;
  task_create(&mixerTaskId, mixerTask, "mixer", mixerStack, MIXER_STACK_SIZE,
              MIXER_TASK_PRIO);
  mixerSchedulerStart();
}

bool mixerTaskStarted()
{
  return _mixer_started;
}

void mixerTaskStart()
{
  _mixer_started = true;
  _mixer_running = true;
}

void mixerTaskStop()
{
  mixerTaskLock();
  _mixer_running = false;
  mixerTaskUnlock();
}

bool mixerTaskRunning()
{
  return _mixer_running;
}

MixerPause::MixerPause() : _paused(_mixer_initialized && _mixer_running)
{
  if (_paused) mixerTaskStop();
  // Data the mixer reads is about to move: not usable after a reset
  persistentRamBeginChange();
}

MixerPause::~MixerPause()
{
  persistentRamEndChange();
  if (_paused) mixerTaskStart();
}

volatile uint16_t timeForcePowerOffPressed = 0;

bool isForcePowerOffRequested()
{
  if (pwrOffPressed()) {
    if (timeForcePowerOffPressed == 0) {
      timeForcePowerOffPressed = timersGet10msTick();
    }
    else {
      uint16_t delay = (uint16_t)timersGet10msTick() - timeForcePowerOffPressed;
      if (delay > 1000/*10s*/) {
        return true;
      }
    }
  }
  else {
    resetForcePowerOffRequest();
  }
  return false;
}

constexpr uint8_t MIXER_FREQUENT_ACTIONS_PERIOD = 5 /*ms*/;
constexpr uint8_t MIXER_MAX_PERIOD = MAX_REFRESH_RATE / 1000 /*ms*/;

void execMixerFrequentActions()
{
#if defined(IMU)
  gyroWakeup();
#endif

#if defined(BLUETOOTH)
  bluetooth.wakeup();
#endif
}

__attribute__((weak)) void customMixerActions() {}

void mixerTask()
{
  while (task_running()) {

    int timeout = 0;
    for (; timeout < MIXER_MAX_PERIOD; timeout += MIXER_FREQUENT_ACTIONS_PERIOD) {

      // run periodicals before waiting for the trigger
      // to keep the delay short
      execMixerFrequentActions();

      // mixer flag triggered?
      if (!mixerSchedulerWaitForTrigger(MIXER_FREQUENT_ACTIONS_PERIOD)) {
        break;
      }
    }

#if defined(DEBUG_MIXER_SCHEDULER)
    gpio_set(EXTMODULE_TX_GPIO);
    gpio_clear(EXTMODULE_TX_GPIO);
#endif

#if defined(SIMU)
    if (pwrCheck() == e_power_off) {
      return;
    }
#else
    // Emergency power OFF: in case the UI is not functional anymore
    // or maybe locked, this will effectively shutdown and cut power.
    if (isForcePowerOffRequested()) {
      boardOff();
    }
#endif

    if (_mixer_running) {

      uint32_t t0 = timersGetUsTick();
      PERF_MARK(MIXER_PERIOD);
      PERF_START(MIXER);

      mixerTaskLock();

      bool outputs = doMixerCalculations();

      // Radio specific mixer actions
      customMixerActions();

      // nothing to send while the mixer primes after a boot or model load;
      // periodic updates wait too: s_mixer_first_run_done must stay false
      // until the first real pass (startup special functions, SWSRC_ONE)
      if (outputs) {
        pulsesSendChannels();
        doMixerPeriodicUpdates();
      }

      mixerTaskUnlock();

#if defined(STM32) && !defined(SIMU)
      if (getSelectedUsbMode() == USB_JOYSTICK_MODE) {
        usbJoystickUpdate();
      }
#endif

      // we are the main actor to reset the watchdog timer
      // so let's do it here.
      WDG_RESET();

      PERF_STOP(MIXER);
      t0 = timersGetUsTick() - t0;
      if (t0 > maxMixerDuration)
        maxMixerDuration = t0;
    }

    // Re-arm the trigger only now: when the run took longer than the period,
    // the next one waits for the next period instead of starting right away
    // (back to back runs would starve every lower priority task)
    if (mixerSchedulerRearmTrigger()) mixerSchedulerOverrun();
  }
}

bool doMixerCalculations()
{
  static tmr10ms_t lastTMR = 0;

  tmr10ms_t tmr10ms = timersGet10msTick();

#if defined(HALL_SYNC) && !defined(SIMU)
  gpio_set(HALL_SYNC);
#endif

#if defined(DEBUG_LATENCY_MIXER_RF) || defined(DEBUG_LATENCY_RF_ONLY)
  static tmr10ms_t lastLatencyToggle = 0;
  if (tmr10ms - lastLatencyToggle >= 10) {
    lastLatencyToggle = tmr10ms;
    toggleLatencySwitch();
  }
#endif

  tmr10ms_t elapsed = tmr10ms - lastTMR;  // wrap safe
  uint8_t tick10ms = elapsed > 255 ? 255 : elapsed;
  lastTMR = tmr10ms;

  PERF_START(MIXER_ADC);
  getADC();
  PERF_STOP(MIXER_ADC);

  PERF_START(MIXER_SWITCHES);
  getSwitchesPosition(!s_mixer_first_run_done);
  PERF_STOP(MIXER_SWITCHES);

  bool outputs = evalMixes(tick10ms);

#if defined(HALL_SYNC) && !defined(SIMU)
  gpio_clear(HALL_SYNC);
#endif

  return outputs;
}
