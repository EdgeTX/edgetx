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

#include "os/sleep.h"
#include "os/time.h"
#if defined(AT32)
#include "at32_cmsis.h"
#elif !defined(SIMU)
#include "stm32_rgbleds.h"
#include "boards/generic_stm32/rgb_leds.h"
#include "stm32_hal.h"
#include "stm32_hal_ll.h"
#endif

#include "edgetx.h"
#if !defined(RTIF_ROLE_RT)
#include "io/frsky_firmware_update.h"
#endif
#include "hal/adc_driver.h"
#include "hal/switch_driver.h"
#include "hal/storage.h"
#include "hal/watchdog_driver.h"
#include "hal/abnormal_reboot.h"
#include "hal/usb_driver.h"
#include "hal/audio_driver.h"
#include "hal/rgbleds.h"

#include "timers_driver.h"

#include "switches.h"
#include "inactivity_timer.h"
#include "input_mapping.h"
#include "trainer.h"

#if defined(VOICE_CONTROL_SENSOR)
#include "drivers/CI1302_voice_integration.h"
#endif

#include "tasks.h"
#include "tasks/mixer_task.h"
#include "os/async.h"

#if defined(BLUETOOTH)
  #include "bluetooth_driver.h"
#endif

#if defined(COLORLCD)
  #include "layout.h"
  #include "radio_calibration.h"
  #include "startup_shutdown.h"
  #include "switch_warn_dialog.h"
  #include "theme_manager.h"
  #include "view_main.h"
  #include "view_text.h"
#endif

#if defined(CROSSFIRE)
#include "telemetry/crossfire.h"
#endif

#if defined(CSD203_SENSOR)
  #include "csd203_sensor.h"
#endif

#if !defined(SIMU)
#include <malloc.h>
#endif

#if defined(LUA)
#include "lua/lua_states.h"
#include "lua/custom_allocator.h"
#endif

#if defined(LUMINOSITY_SENSOR)
#include "luminosity_sensor.h"
#endif

decltype(g_eeGeneral) g_eeGeneral;
decltype(g_model) g_model;

Clipboard clipboard;

GlobalData globalData;

uint32_t maxMixerDuration; // microseconds

constexpr uint8_t HEART_TIMER_10MS = 0x01;
uint8_t heartbeat;

#if defined(OVERRIDE_CHANNEL_FUNCTION)
safetych_t safetyCh[MAX_OUTPUT_CHANNELS];
#endif

union ReusableBuffer reusableBuffer __DMA;

#if defined(DEBUG_LATENCY)
uint8_t latencyToggleSwitch = 0;
#endif

volatile uint8_t rtc_count = 0;
bool suspendI2CTasks = false;

#if defined(DEBUG_LATENCY)
void toggleLatencySwitch()
{
  latencyToggleSwitch ^= 1;

#if defined(PCBHORUS)
  if (latencyToggleSwitch)
    gpio_clear(EXTMODULE_TX_GPIO);
  else
    gpio_set(EXTMODULE_TX_GPIO);
#else
  if (latencyToggleSwitch)
    sportUpdatePowerOn();
  else
    sportUpdatePowerOff();
#endif
}
#endif

void checkValidMCU(void)
{
#if !defined(SIMU) && !defined(BOOT) && !defined(AT32)
  // Checks the radio MCU type matches intended firmware type
  uint32_t idcode = DBGMCU->IDCODE & 0xFFF;

#if defined(RADIO_TLITE)
  #define TARGET_IDCODE_SECONDARY   0x413
  // Tlite ELRS have a CKS F4 run as an F2 (F4 firmware won't run on those)
#endif

#if defined(STM32F205xx)
  #define TARGET_IDCODE   0x411
#elif defined(STM32F407xx)
  #define TARGET_IDCODE   0x413
#elif defined(STM32F429xx)
  #define TARGET_IDCODE   0x419
#elif defined(STM32F413xx)
  #define TARGET_IDCODE   0x463
#elif defined(STM32H750xx) || defined(STM32H747xx) || defined(STM32H743xx)
  #define TARGET_IDCODE   0x450
#elif defined(STM32H5)
  #define TARGET_IDCODE   0x484   // STM32H562/H563/H573
#elif defined(STM32H7RS)
  #define TARGET_IDCODE   0x485
#else
  // Ensure new radio get registered :)
  #warning "Target MCU code undefined"
  #define TARGET_IDCODE   0x0
#endif

#if defined(TARGET_IDCODE_SECONDARY)
  if(idcode != TARGET_IDCODE && idcode != TARGET_IDCODE_SECONDARY) {
    runFatalErrorScreen("Wrong MCU");
  }
#else
  if(idcode != TARGET_IDCODE) {
    runFatalErrorScreen("Wrong MCU");
  }
#endif
#endif
}

void per10ms()
{
  PERF_START(TIMER_10MS);
  PERF_MARK(TIMER_10MS_PERIOD);

  g_tmr10ms++;

#if defined(GUI)
  if (lightOffCounter) lightOffCounter--;
  if (flashCounter) flashCounter--;
#if !defined(COLORLCD)
  if (noHighlightCounter) noHighlightCounter--;
#endif
#endif

  if (trimsCheckTimer) trimsCheckTimer--;
  trainerDecTimer();

  if (trimsDisplayTimer)
    trimsDisplayTimer--;
  else
    trimsDisplayMask = 0;

#if defined(DEBUG_LATENCY_END_TO_END)
  static tmr10ms_t lastLatencyToggle = 0;
  if (g_tmr10ms - lastLatencyToggle == 10) {
    lastLatencyToggle = g_tmr10ms;
    toggleLatencySwitch();
  }
#endif

#if defined(RTCLOCK)
  /* Update global Date/Time every 100 per10ms cycles */
  if (++g_ms100 == 100) {
    g_rtcTime++;   // inc global unix timestamp one second
    g_ms100 = 0;
  }
#endif

  uint8_t keyActivity = keysPollingCycle();
  if (keyActivity & KEY_ACTIVITY_KEYS) {
    inactivityTimerReset(ActivitySource::Keys);
  }
  if (keyActivity & KEY_ACTIVITY_TRIMS) {
    // Trims are controls, not keys, for backlight purposes
    inactivityTimerReset(ActivitySource::MainControls);
  }

#if defined(FUNCTION_SWITCHES) && !defined(RTIF_ROLE_UI)
  evalFunctionSwitches();
#endif

#if defined(ROTARY_ENCODER_NAVIGATION) && !defined(COLORLCD)
  if (rotaryEncoderPollingCycle()) {
    inactivityTimerReset(ActivitySource::Keys);
  }
#endif

#if defined(CSD203_SENSOR) && !defined(SIMU)
  readCSD203();
#endif
#if defined(VOICE_CONTROL_SENSOR) && !defined(SIMU)
  CI1302_voiceIntegrationPer10ms();
#endif

#if !defined(RTIF_ROLE_UI)
  telemetryInterrupt10ms();
#endif

  // These moved here from evalFlightModeMixes() to improve beep trigger reliability.
#if !defined(AUDIO)
  if (mixWarning & 1) if(((g_tmr10ms&0xFF)==  0)) AUDIO_MIX_WARNING(1);
  if (mixWarning & 2) if(((g_tmr10ms&0xFF)== 64) || ((g_tmr10ms&0xFF)== 72)) AUDIO_MIX_WARNING(2);
  if (mixWarning & 4) if(((g_tmr10ms&0xFF)==128) || ((g_tmr10ms&0xFF)==136) || ((g_tmr10ms&0xFF)==144)) AUDIO_MIX_WARNING(3);
#endif

#if defined(LUMINOSITY_SENSOR)
  getPeriodicLuxSensorValue();
#endif

  outputTelemetryBuffer.per10ms();

  heartbeat |= HEART_TIMER_10MS;

  PERF_STOP(TIMER_10MS);
}

FlightModeData *flightModeAddress(uint8_t idx)
{
  return &g_model.flightModeData[idx];
}

ExpoData *expoAddress(uint8_t idx )
{
  return &g_model.expoData[idx];
}

LimitData *limitAddress(uint8_t idx)
{
  return &g_model.limitData[idx];
}

USBJoystickChData *usbJChAddress(uint8_t idx)
{
  return &g_model.usbJoystickCh[idx];
}


void memswap(void * a, void * b, uint8_t size)
{
  uint8_t * x = (uint8_t *)a;
  uint8_t * y = (uint8_t *)b;
  uint8_t temp ;

  while (size--) {
    temp = *x;
    *x++ = *y;
    *y++ = temp;
  }
}

#if defined(PXX2)
void setDefaultOwnerId()
{
  uint8_t ch;
  for (uint8_t i = 0; i < PXX2_LEN_REGISTRATION_ID; i++) {
    ch = ((uint8_t *)cpu_uid)[4+i]&0x7f;
    if(ch<0x20 || ch==0x7f) ch='-';
    g_eeGeneral.ownerRegistrationID[PXX2_LEN_REGISTRATION_ID-1-i] = ch;
  }
}
#endif

// The RT gets its settings from the UI
#if !defined(RTIF_ROLE_RT)
void generalDefaultSwitches()
{
  for (uint8_t sw = 0; sw < switchGetMaxSwitches(); sw += 1) {
    g_eeGeneral.switchConfig[sw].type = switchGetDefaultConfig(sw);
    g_eeGeneral.switchNames[sw][0] = 0;
#if defined(FUNCTION_SWITCHES)
    if (switchIsCustomSwitch(sw))
      g_eeGeneral.switchConfig[sw].start = FS_START_PREVIOUS;
#if defined(FUNCTION_SWITCHES_RGB_LEDS)
      g_eeGeneral.switchConfig[sw].onColor.setColor(0xFFFFFF);
      g_eeGeneral.switchConfig[sw].offColor.setColor(0);
#endif
#endif
  }

#if defined(VOICE_CONTROL_SENSOR)
  CI1302_voiceSwitchSetDefaults();
#endif
}

void generalDefaultUILanguage()
{
  memcpy(g_eeGeneral.uiLanguage, TRANSLATIONS, 2);
  g_eeGeneral.uiLanguage[0] = tolower(g_eeGeneral.uiLanguage[0]);
  g_eeGeneral.uiLanguage[1] = tolower(g_eeGeneral.uiLanguage[1]);
}

void generalDefaultDisplay()
{
#if defined(COLORLCD)
  g_eeGeneral.blOffBright = 20;
#endif

#if defined(LCD_CONTRAST_DEFAULT)
  g_eeGeneral.contrast = LCD_CONTRAST_DEFAULT;
#endif

#if defined(RADIO_TX15) || defined(RADIO_GX15)
  g_eeGeneral.backlightBright = 50; // Screen looks off if not set high enough
#elif defined(LCD_BRIGHTNESS_DEFAULT)
  g_eeGeneral.backlightBright = LCD_BRIGHTNESS_DEFAULT;
#endif

  g_eeGeneral.backlightMode = e_backlight_mode_all;
  g_eeGeneral.lightAutoOff = 2;
}

void generalDefault()
{
  memclear(&g_eeGeneral, sizeof(g_eeGeneral));

  generalDefaultDisplay();

#if defined(DEFAULT_INTERNAL_MODULE)
    g_eeGeneral.internalModule = DEFAULT_INTERNAL_MODULE;
    if (g_eeGeneral.internalModule == MODULE_TYPE_CROSSFIRE)
      g_eeGeneral.internalModuleBaudrate = CROSSFIRE_INDEX_TO_STORE(
          min<int>(DEFAULT_INT_CROSSFIRE_BR_IDX, (int)CROSSFIRE_MAX_INTERNAL_BAUDRATE));
#endif

  adcCalibDefaults();

  g_eeGeneral.potsConfig = adcGetDefaultPotsConfig();
  generalDefaultSwitches();
#if defined(COLORLCD)
  g_eeGeneral.defaultKeyShortcuts();
#endif

#if defined(STICK_DEAD_ZONE)
  g_eeGeneral.stickDeadZone = DEFAULT_STICK_DEADZONE;
#endif

  // vBatWarn is voltage in 100mV, vBatMin is in 100mV but with -9V offset,
  // vBatMax has a -12V offset
  g_eeGeneral.vBatWarn = BATTERY_WARN;
  if (BATTERY_MIN != 90)
    g_eeGeneral.vBatMin = BATTERY_MIN - 90;
  if (BATTERY_MAX != 120)
    g_eeGeneral.vBatMax = BATTERY_MAX - 120;

#if defined(SURFACE_RADIO)
  g_eeGeneral.stickMode = 0;
  g_eeGeneral.templateSetup = 0;
#elif defined(DEFAULT_MODE)
  g_eeGeneral.stickMode = DEFAULT_MODE - 1;
  g_eeGeneral.templateSetup = DEFAULT_TEMPLATE_SETUP;
#endif

  g_eeGeneral.inactivityTimer = 10;

  generalDefaultUILanguage();
  g_eeGeneral.ttsLanguage[0] = 'e';
  g_eeGeneral.ttsLanguage[1] = 'n';
  g_eeGeneral.wavVolume = 2;
  g_eeGeneral.backgroundVolume = 1;

  auto controls = adcGetMaxInputs(ADC_INPUT_MAIN);
  for (int i = 0; i < controls; ++i) {
    g_eeGeneral.trainer.mix[i].mode = 2;
    g_eeGeneral.trainer.mix[i].srcChn = inputMappingChannelOrder(i);
    g_eeGeneral.trainer.mix[i].studWeight = 100;
  }

#if defined(PCBX9E)
  const int8_t defaultName[] = { 20, -1, -18, -1, -14, -9, -19 };
  memcpy(g_eeGeneral.bluetoothName, defaultName, sizeof(defaultName));
#endif

#if defined(STORAGE_MODELSLIST)
  strcpy(g_eeGeneral.currModelFilename, DEFAULT_MODEL_FILENAME);
#endif

#if defined(PXX2)
  setDefaultOwnerId();
#endif

#if defined(RADIOMASTER_RTF_RELEASE)
  // Those settings are for headless radio
  g_eeGeneral.USBMode = USB_JOYSTICK_MODE;
  g_eeGeneral.disableRtcWarning = 1;
  g_eeGeneral.splashMode = 3; // Disable splash
  g_eeGeneral.pwrOnSpeed = 1; // 1 second
#endif

#if defined(IFLIGHT_RELEASE)
  g_eeGeneral.splashMode = 3;
  g_eeGeneral.pwrOnSpeed = 2;
  g_eeGeneral.pwrOffSpeed = 2;
#endif

#if defined(RADIO_C14)
  g_eeGeneral.rotEncMode = ROTARY_ENCODER_MODE_INVERT_BOTH;
#endif

#if defined(MANUFACTURER_RADIOMASTER)
  g_eeGeneral.audioMuteEnable = 1;
#endif

  // disable Custom Script
  g_eeGeneral.modelCustomScriptsDisabled = true;

#if defined(USE_HATS_AS_KEYS)
  g_eeGeneral.hatsMode = HATSMODE_SWITCHABLE;
#endif

#if defined(DEFAULT_6POS_CALIB)
  uint8_t defaultCalib[] = DEFAULT_6POS_CALIB;
  StepsCalibData* calib = (StepsCalibData*)&g_eeGeneral.calib[DEFAULT_6POS_IDX];

  calib->count = XPOTS_MULTIPOS_COUNT - 1;
  for (int i = 0; i < 5; i++) {
    calib->steps[i] = defaultCalib[i];
  }
#endif

  g_eeGeneral.chkSum = 0xFFFF;
}
#endif

uint16_t evalChkSum()
{
  uint16_t sum = 0;
  auto main_calib_bytes = adcGetMaxInputs(ADC_INPUT_MAIN) * sizeof(CalibData);

  const uint8_t *calibValues = (const uint8_t *)&g_eeGeneral.calib[0];
  for (unsigned i = 0; i < main_calib_bytes; i++) {
    sum += calibValues[i];
  }
  return sum;
}

bool isInputRecursive(int index)
{
  ExpoData * line = expoAddress(0);
  for (int i=0; i<MAX_EXPOS; i++, line++) {
    if (line->chn > index)
      break;
    else if (line->chn < index)
      continue;
    else if (line->srcRaw >= MIXSRC_FIRST_LOGICAL_SWITCH)
      return true;
  }
  return false;
}

#if defined(AUTOSOURCE)
constexpr int MULTIPOS_STEP_SIZE = (2 * RESX) / XPOTS_MULTIPOS_COUNT;

int8_t getMovedSource(uint8_t min)
{
  int8_t result = 0;
  static tmr10ms_t s_move_last_time = 0;

  static int16_t inputsStates[MAX_INPUTS];
  if (min <= MIXSRC_FIRST_INPUT) {
    for (uint8_t i = 0; i < MAX_INPUTS; i++) {
      if (abs(anas[i] - inputsStates[i]) > MULTIPOS_STEP_SIZE) {
        if (!isInputRecursive(i)) {
          result = MIXSRC_FIRST_INPUT + i;
          break;
        }
      }
    }
  }

  static int16_t trimStates[MAX_TRIMS];
  if (result == 0) {
    for (uint8_t i = 0; i < MAX_TRIMS; i++) {
      if (abs(getTrimValue(mixerCurrentFlightMode, i) - trimStates[i]) > 0) {
        result = MIXSRC_FIRST_TRIM + i;
        break;
      }
    }
  }

  static int16_t sourcesStates[MAX_ANALOG_INPUTS];
  if (result == 0) {
    for (uint8_t i = 0; i < MAX_ANALOG_INPUTS; i++) {
      if (abs(calibratedAnalogs[i] - sourcesStates[i]) > MULTIPOS_STEP_SIZE) {
        auto offset = adcGetInputOffset(ADC_INPUT_FLEX);
        if (i >= offset) {
          result = MIXSRC_FIRST_POT + i - offset;
          break;
        }
        result = MIXSRC_FIRST_STICK + inputMappingConvertMode(i);
        break;
      }
    }
  }

  bool recent = ((tmr10ms_t)(get_tmr10ms() - s_move_last_time) > 10);
  if (recent) {
    result = 0;
  }

  if (result || recent) {
    memcpy(inputsStates, anas, sizeof(inputsStates));
    memcpy(sourcesStates, calibratedAnalogs, sizeof(sourcesStates));
	for (uint8_t i = 0; i < MAX_TRIMS; i++) trimStates[i] = getTrimValue(mixerCurrentFlightMode, i);
  }

  s_move_last_time = get_tmr10ms();

  return result;
}
#endif

#if defined(FLIGHT_MODES)
uint8_t getFlightMode()
{
  for (uint8_t i=1; i<MAX_FLIGHT_MODES; i++) {
    FlightModeData *phase = &g_model.flightModeData[i];
    if (phase->swtch && getSwitch(phase->swtch)) {
      return i;
    }
  }
  return 0;
}
#endif

trim_t getRawTrimValue(uint8_t phase, uint8_t idx)
{
  FlightModeData * p = flightModeAddress(phase);
  return p->trim[idx];
}

int getTrimValue(uint8_t phase, uint8_t idx)
{
  int result = 0;
  for (uint8_t i=0; i<MAX_FLIGHT_MODES; i++) {
    trim_t v = getRawTrimValue(phase, idx);
    if (v.mode == TRIM_MODE_NONE || v.mode == TRIM_MODE_3POS) {
      return result;
    }
    else {
      unsigned int p = v.mode >> 1;
      if (p == phase || phase == 0) {
        return result + v.value;
      }
      else {
        phase = p;
        if (v.mode % 2 != 0) {
          result += v.value;
        }
      }
    }
  }
  return 0;
}

bool setTrimValue(uint8_t phase, uint8_t idx, int trim)
{
  for (uint8_t i=0; i<MAX_FLIGHT_MODES; i++) {
    trim_t & v = flightModeAddress(phase)->trim[idx];
    if (v.mode == TRIM_MODE_NONE || v.mode == TRIM_MODE_3POS)
      return false;
    unsigned int p = v.mode >> 1;
    if (p == phase || phase == 0) {
      v.value = trim;
      break;
    }
    else if (v.mode % 2 == 0) {
      phase = p;
    }
    else {
      v.value = limit<int>(TRIM_EXTENDED_MIN, trim - getTrimValue(p, idx), TRIM_EXTENDED_MAX);
      break;
    }
  }
  storageDirty(EE_MODEL);
  return true;
}

getvalue_t convert16bitsTelemValue(source_t channel, ls_telemetry_value_t value)
{
  return value;
}

ls_telemetry_value_t maxTelemValue(source_t channel)
{
  return MIXSRC_MAX_VALUE;
}

#if !defined(RTIF_ROLE_RT)
void calcBacklightValue(int16_t source)
{
  getvalue_t raw = getValue(source);
#if defined(COLORLCD)
  requiredBacklightBright = BACKLIGHT_LEVEL_MAX - (g_eeGeneral.blOffBright +
      ((1024 + raw) * ((BACKLIGHT_LEVEL_MAX - g_eeGeneral.backlightBright) - g_eeGeneral.blOffBright) / 2048));
#elif OLED_SCREEN
  requiredBacklightBright = (raw + 1024) * 254 / 2048;
#else
  requiredBacklightBright = (1024 - raw) * 100 / 2048;
#endif
}
#endif

#define VOLUME_SOURCE_DEADZONE 10       // how much must a input value change to actually be considered for new volume setting

void calcVolumeValue(int16_t source)
{
  int32_t shifted = 1024 + getValue(source);
  int32_t v;
  if (shifted < VOLUME_SOURCE_DEADZONE) {
    v = 0;
  } else {
    v = 1 + ((shifted - VOLUME_SOURCE_DEADZONE) * (VOLUME_LEVEL_MAX - 1)) /
            (2048 - VOLUME_SOURCE_DEADZONE);
    if (v > VOLUME_LEVEL_MAX) v = VOLUME_LEVEL_MAX;
  }
  requiredSpeakerVolume = (int16_t)v;
}

#if defined(STATUS_LED_PWM)
void calcStatusLedBright(int16_t source)
{
  int32_t v = (1024 + getValue(source)) * STATUS_LED_BRIGHT_MAX / 2048;
  requiredStatusLedBright = limit<int32_t>(0, v, STATUS_LED_BRIGHT_MAX);
}
#endif

#if defined(STATUS_LED_COLORS)
static uint8_t _statusLedPhase = STATUS_LED_PHASE_BOOT;
static uint8_t _statusLedColor = STATUS_LED_COLOR_DEFAULT;

bool statusLedColorAvailable(int color)
{
  switch (color) {
    case STATUS_LED_COLOR_RED:   return STATUS_LED_HAS_RED;
    case STATUS_LED_COLOR_GREEN: return STATUS_LED_HAS_GREEN;
    case STATUS_LED_COLOR_BLUE:  return STATUS_LED_HAS_BLUE;
    default:                     return false;
  }
}

uint8_t statusLedPhaseColor(uint8_t phase)
{
  // the stored choice, else the phase default, else whatever the radio has
  static const uint8_t fallback[][3] = {
    {STATUS_LED_COLOR_RED, STATUS_LED_COLOR_BLUE, STATUS_LED_COLOR_GREEN},
    {STATUS_LED_COLOR_BLUE, STATUS_LED_COLOR_GREEN, STATUS_LED_COLOR_RED},
    {STATUS_LED_COLOR_GREEN, STATUS_LED_COLOR_BLUE, STATUS_LED_COLOR_RED},
  };

  uint8_t color, row;
  switch (phase) {
    case STATUS_LED_PHASE_ERROR: color = g_eeGeneral.statusLedError; row = 0; break;
    case STATUS_LED_PHASE_EMIT:  color = g_eeGeneral.statusLedEmit;  row = 2; break;
    default:                     color = g_eeGeneral.statusLedReady; row = 1; break;
  }

  if (statusLedColorAvailable(color)) return color;
  for (auto c : fallback[row])
    if (statusLedColorAvailable(c)) return c;
  return STATUS_LED_COLOR_RED;
}

static bool statusLedEmitting()
{
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    if (moduleState[i].protocol != PROTOCOL_CHANNELS_NONE) return true;
  }
  return false;
}

void checkStatusLed()
{
  // boot lights every LED, until the radio reports itself ready
  if (_statusLedPhase == STATUS_LED_PHASE_BOOT) return;

  uint8_t phase = _statusLedPhase;
  if (phase != STATUS_LED_PHASE_ERROR)
    phase = statusLedEmitting() ? STATUS_LED_PHASE_EMIT : STATUS_LED_PHASE_READY;

  uint8_t color = statusLedPhaseColor(phase);
  if (color != _statusLedColor) {
    _statusLedColor = color;
    switch (color) {
      case STATUS_LED_COLOR_RED:   ledRed(); break;
      case STATUS_LED_COLOR_GREEN: ledGreen(); break;
      default:                     ledBlue(); break;
    }
  }

#if defined(STATUS_LED_PWM)
  ledSetBrightness(requiredStatusLedBright);
#endif
}

void statusLedInvalidate()
{
  // the LED was turned off behind our back (e.g. RGB strip cleared):
  // force the next checkStatusLed() to rewrite it
  _statusLedColor = STATUS_LED_COLOR_DEFAULT;

  // checkStatusLed() leaves the boot colour alone, so restore it here
  // (the boot model load clears the strip)
  if (_statusLedPhase == STATUS_LED_PHASE_BOOT) ledBoot();
}

void statusLedSetPhase(uint8_t phase)
{
  // perMain does not run during the long operations that report an error
  _statusLedPhase = phase;
  checkStatusLed();
}
#endif

#if !defined(RTIF_ROLE_RT)
void checkBacklight()
{
  static uint8_t tmr10ms ;

  uint8_t x = g_blinkTmr10ms;
  if (tmr10ms != x) {
    tmr10ms = x;
    if (inactivityCheckInputs()) {
      inactivityTimerReset(ActivitySource::MainControls);
    }

    if (requiredBacklightBright == BACKLIGHT_FORCED_ON) {
      currentBacklightBright = g_eeGeneral.getBrightness();
      BACKLIGHT_ENABLE();
    } else {
      bool backlightOn = ((g_eeGeneral.backlightMode == e_backlight_mode_on) ||
                          (g_eeGeneral.backlightMode != e_backlight_mode_off &&
                           lightOffCounter) ||
                          (g_eeGeneral.backlightMode == e_backlight_mode_off &&
                           isFunctionActive(FUNCTION_BACKLIGHT)));

      if (flashCounter) {
        backlightOn = !backlightOn;
      }
      if (backlightOn) {
        currentBacklightBright = requiredBacklightBright;
        BACKLIGHT_ENABLE();
      } else {
        BACKLIGHT_DISABLE();
      }
    }
  }
}

void resetBacklightTimeout()
{
  uint16_t autoOff = g_eeGeneral.lightAutoOff;
#if defined(COLORLCD)
  // prevent the timeout from being 0 seconds on color lcd radios
  autoOff = std::max<uint16_t>(1, autoOff);
#endif
  lightOffCounter = (autoOff*250) << 1;
}
#endif

#if defined(MULTIMODULE)
void checkMultiLowPower()
{
  bool low_power_warning = false;
  for (uint8_t i = 0; i < MAX_MODULES; i++) {
    if (isModuleMultimodule(i) &&
        g_model.moduleData[i].multi.lowPowerMode) {
      low_power_warning = true;
    }
  }

  if (low_power_warning) {
    ALERT("MULTI", STR_WARN_MULTI_LOWPOWER, AU_ERROR);
  }
}
#endif

#if defined(GUI)
static void checkRTCBattery()
{
#if !defined(RTIF_ROLE_UI)
  if (!mixerTaskRunning()) getADC();
  if (getRTCBatteryVoltage() < 200) {
    ALERT(STR_BATTERY, STR_WARN_RTC_BATTERY_LOW, AU_ERROR);
  }
#endif
}

void checkSDfreeStorage() {
  if(sdIsFull()) {
    ALERT(STR_SD_CARD, STR_SDCARD_FULL, AU_ERROR);
  }
}

static void checkFailsafe()
{
  for (int i=0; i<NUM_MODULES; i++) {
#if defined(MULTIMODULE)
    // use delayed check for MPM
    if (isModuleMultimodule(i)) continue;
#endif
    if (isModuleFailsafeAvailable(i)) {
      ModuleData & moduleData = g_model.moduleData[i];
      if (moduleData.failsafeMode == FAILSAFE_NOT_SET) {
        ALERT(STR_FAILSAFEWARN, STR_NO_FAILSAFE, AU_ERROR);
        break;
      }
    }
  }
}

void checkAll(bool isBootCheck)
{
  checkSDfreeStorage();

#if !defined(RTIF_ROLE_UI)  // there rtifUiEvalStart() does it
  // we don't check the throttle stick if the radio is not calibrated
  if (g_eeGeneral.chkSum == evalChkSum()) {
    checkThrottleStick();
  }

  checkSwitches();
#endif
  checkFailsafe();

  if (isBootCheck && !g_eeGeneral.disableRtcWarning) {
    // only done once at board start
    enableVBatBridge();
    checkRTCBattery();
  }
  disableVBatBridge();

  if (g_model.displayChecklist && modelHasNotes()) {
    cancelSplash();
#if defined(COLORLCD)
    readChecklist();
#else
    readModelNotes();
#endif
  }

#if defined(MULTIMODULE)
  checkMultiLowPower();
#endif

#if defined(COLORLCD)
  if (!waitKeysReleased()) {
    auto dlg = new FullScreenDialog(WARNING_TYPE_ALERT, STR_KEYSTUCK);
    LED_ERROR_BEGIN();
    AUDIO_ERROR_MESSAGE(AU_ERROR);

    tmr10ms_t tgtime = get_tmr10ms() + 500;
    uint32_t keys = readKeys();

    std::string strKeys;
    for (int i = 0; i < (int)MAX_KEYS; i++) {
      if (keys & (1 << i)) {
        strKeys += std::string(keysGetLabel(EnumKeys(i)));
      }
    }

    dlg->setMessage(strKeys.c_str());
    MainWindow::instance()->blockUntilClose(true, [=]() {
      if (dlg->deleted()) return true;
      if ((tgtime < get_tmr10ms()) || !keyDown()) {
        dlg->closeWindow();
        return true;
      }
      return false;
    });
    LED_ERROR_END();
  }
#else
  if (!waitKeysReleased()) {
    showMessageBox(STR_KEYSTUCK);
    tmr10ms_t tgtime = get_tmr10ms() + 500;
    while (tgtime != get_tmr10ms()) {
      sleep_ms(1);
      WDG_RESET();
    }
  }
#endif

#if defined(EXTERNAL_ANTENNA)
  checkExternalAntenna();
#endif

  START_SILENCE_PERIOD();
}
#endif // GUI

#if !defined(RTIF_ROLE_RT)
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

#if !defined(RTIF_ROLE_UI)  // the RT has just done it
  if (!mixerTaskRunning()) getADC();
  evalInputs(e_perout_mode_notrainer); // let do evalInputs do the job
#endif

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

#if defined(COLORLCD)
void checkThrottleStick()
{
  char throttleNotIdle[strlen(STR_THROTTLE_NOT_IDLE) + 9];
  if (isThrottleWarningAlertNeeded()) {
    if (g_model.enableCustomThrottleWarning) {
    sprintf(throttleNotIdle, "%s (%d%%)", STR_THROTTLE_NOT_IDLE, g_model.customThrottleWarningPosition);
    }
    else {
      strcpy(throttleNotIdle, STR_THROTTLE_NOT_IDLE);
    }
    LED_ERROR_BEGIN();
    auto dialog = new ThrottleWarnDialog(throttleNotIdle);
    MainWindow::instance()->blockUntilClose(true, [=]() {
      return dialog->deleted();
    });
    LED_ERROR_END();
  }
}
#else
void checkThrottleStick()
{
  char throttleNotIdle[strlen(STR_THROTTLE_NOT_IDLE) + 9];
  if (!isThrottleWarningAlertNeeded()) {
    return;
  }
  if (g_model.enableCustomThrottleWarning) {
    sprintf(throttleNotIdle, "%s (%d%%)", STR_THROTTLE_NOT_IDLE, g_model.customThrottleWarningPosition);
  }
  else {
    strcpy(throttleNotIdle, STR_THROTTLE_NOT_IDLE);
  }
  // first - display warning; also deletes inputs if any have been before
  LED_ERROR_BEGIN();
  RAISE_ALERT(STR_THROTTLE_UPPERCASE, throttleNotIdle, STR_PRESS_ANY_KEY_TO_SKIP, AU_THROTTLE_ALERT);

#if defined(PWR_BUTTON_PRESS)
  bool refresh = false;
#endif

  while (!keyDown()) {
    if (!isThrottleWarningAlertNeeded()) {
      return;
    }

#if defined(PWR_BUTTON_PRESS)
    uint32_t power = pwrCheck();
    if (power == e_power_off) {
      drawSleepBitmap();
      boardOff();
      break;
    }
    else if (power == e_power_press) {
      refresh = true;
    }
    else if (power == e_power_on && refresh) {
      RAISE_ALERT(STR_THROTTLE_UPPERCASE, throttleNotIdle, STR_PRESS_ANY_KEY_TO_SKIP, AU_NONE);
      refresh = false;
    }
#else
    if (pwrCheck() == e_power_off) {
      break;
    }
#endif

    checkBacklight();

    WDG_RESET();
    sleep_ms(10);
  }

  LED_ERROR_END();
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
#endif

#if !defined(COLORLCD) && !defined(RTIF_ROLE_RT)
void alert(const char * title, const char * msg , uint8_t sound)
{
  LED_ERROR_BEGIN();

  TRACE("ALERT %s: %s", title, msg);

  RAISE_ALERT(title, msg, STR_PRESSANYKEY, sound);

#if defined(PWR_BUTTON_PRESS)
  bool refresh = false;
#endif

  while (true) {
    sleep_ms(10);

    if (getEvent())  // wait for key release
      break;

    checkBacklight();

    WDG_RESET();

    const uint32_t pwr_check = pwrCheck();
    if (pwr_check == e_power_off) {
      drawSleepBitmap();
      boardOff();
      return;   // only happens in SIMU, required for proper shutdown
    }
#if defined(PWR_BUTTON_PRESS)
    else if (pwr_check == e_power_press) {
      refresh = true;
    }
    else if (pwr_check == e_power_on && refresh) {
      RAISE_ALERT(title, msg, STR_PRESSANYKEY, AU_NONE);
      refresh = false;
    }
#endif
  }

  LED_ERROR_END();
}
#endif

#if defined(GVARS)
#if MAX_TRIMS == 8
  int8_t trimGvar[MAX_TRIMS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
#elif MAX_TRIMS == 6
  int8_t trimGvar[MAX_TRIMS] = { -1, -1, -1, -1, -1, -1 };
#elif MAX_TRIMS == 4
  int8_t trimGvar[MAX_TRIMS] = { -1, -1, -1, -1 };
#elif MAX_TRIMS == 2
  int8_t trimGvar[MAX_TRIMS] = { -1, -1 };
#endif
#endif

void checkTrims()
{
  event_t event = getTrimEvent();
  // Only use press and repeat trim events
  if (event && (IS_KEY_FIRST(event) || IS_KEY_REPT(event))) {
    int8_t k = EVT_KEY_MASK(event);
    uint8_t idx = inputMappingConvertMode(uint8_t(k / 2));
    uint8_t phase;
    int before;
    bool thro;
    trim_t tmode = getRawTrimValue(mixerCurrentFlightMode, idx);

    trimsDisplayTimer = 200; // 2 seconds
    trimsDisplayMask |= (1<<idx);
    RTIF_TRIM_MOVED(idx);

#if defined(GVARS)
    if (TRIM_REUSED(idx)) {
      phase = getGVarFlightMode(mixerCurrentFlightMode, trimGvar[idx]);
      before = GVAR_VALUE(trimGvar[idx], phase);
      thro = false;
    }
    else {
      phase = getTrimFlightMode(mixerCurrentFlightMode, idx);
      before = getTrimValue(phase, idx);
      thro = (idx == (g_model.getThrottleStickTrimSource() - MIXSRC_FIRST_TRIM) && g_model.thrTrim);
    }
#else
    phase = getTrimFlightMode(mixerCurrentFlightMode, idx);
    before = getTrimValue(phase, idx);
    thro = (idx==inputMappingConvertMode(inputMappingGetThrottle()) && g_model.thrTrim);
#endif
    int8_t trimInc = g_model.trimInc + 1;
    int16_t v = (trimInc==-1) ? min(32, abs(before)/4+1) : (1 << trimInc); // TODO flash saving if (trimInc < 0)
    if (thro) v = 4; // if throttle trim and trim throttle then step=4
#if defined(GVARS)
    if (TRIM_REUSED(idx)) v = tmode.mode == TRIM_MODE_3POS ? RESX : 1;
#endif
    int16_t after = (k&1) ? before + v : before - v;   // positive = k&1
    bool beepTrim = true;

    if (!thro && before!=0 && tmode.mode != TRIM_MODE_3POS &&
        ((!(after < 0) == (before < 0)) || after==0)) { //forcing a stop at centered trim when changing sides
      after = 0;
      AUDIO_TRIM_MIDDLE();
      pauseTrimEvents(event);
    }

#if defined(GVARS)
    if (TRIM_REUSED(idx)) {
      int8_t gvar = trimGvar[idx];
      int16_t vmin = GVAR_MIN + g_model.gvars[gvar].min;
      int16_t vmax = GVAR_MAX - g_model.gvars[gvar].max;
      if (after < vmin) {
        after = vmin;
        beepTrim = false;
        AUDIO_TRIM_MIN();
        killTrimEvents(event);
      }
      else if (after > vmax) {
        after = vmax;
        beepTrim = false;
        AUDIO_TRIM_MAX();
        killTrimEvents(event);
      }

      setGVarValue(gvar, after, mixerCurrentFlightMode);
    }
    else
#endif
    {
      // Determine Max and Min trim values based on Extended Trim setting
      int16_t tMax = g_model.extendedTrims ? TRIM_EXTENDED_MAX : TRIM_MAX;
      int16_t tMin = g_model.extendedTrims ? TRIM_EXTENDED_MIN : TRIM_MIN;

      // With extended trims, also stop at the normal limit so that holding the
      // trim does not run straight into the extended range. Releasing and
      // pressing again continues. Only the normal trim beep is played here, as
      // the min/max trim announcement is reserved for the extended limits.
      if (g_model.extendedTrims &&
          ((before < TRIM_MAX && after >= TRIM_MAX) ||
           (before > TRIM_MIN && after <= TRIM_MIN))) {
        killTrimEvents(event);
      }

      // Play warning whe going past limits and remove any buffered trim moves
      if (before >= tMin && after <= tMin) {
        beepTrim = false;
        AUDIO_TRIM_MIN();
        killTrimEvents(event);
      }
      else if (before <= tMax && after >= tMax) {
        beepTrim = false;
        AUDIO_TRIM_MAX();
        killTrimEvents(event);
      }

      // If the new value is outside the limit, set it to the limit. This could have
      // been done while playing the warning above but this way it catches any other
      // scenarios
      if (after < tMin) {
        after = tMin;
      }
      else if (after > tMax) {
        after = tMax;
      }

      if (!setTrimValue(phase, idx, after)) {
        // we don't play a beep, so we exit now the function
        return;
      }
    }

    if (beepTrim) {
      AUDIO_TRIM_PRESS(after);
    }
  }
}

uint8_t g_vbat100mV = 0;
uint16_t lightOffCounter;
uint8_t flashCounter = 0;

uint16_t sessionTimer;
uint16_t s_timeCumThr;    // THR in 1/16 sec
uint16_t s_timeCum16ThrP; // THR% in 1/16 sec

uint8_t trimsCheckTimer = 0;
uint8_t trimsDisplayTimer = 0;
uint8_t trimsDisplayMask = 0;

void flightReset(uint8_t check)
{
#if defined(RTIF_ROLE_UI)
  if (check) {
    // The RT does the other parts
    rtifUiFlightReset();
    START_SILENCE_PERIOD();
    RESET_THR_TRACE();
    if (rtifUiRfIsOn() && g_eeGeneral.chkSum == evalChkSum()) {
      checkThrottleStick();
      checkSwitches();
    }
    checkAll();
    return;
  }
#endif

  // we don't reset the whole audio here (the hello.wav would be cut, if a prompt is queued before FlightReset, it should be played)
  // TODO check if the vario / background music are stopped correctly if switching to a model which doesn't have these functions enabled

  if (!IS_MANUAL_RESET_TIMER(0)) {
    timerReset(0);
  }

#if TIMERS > 1
  if (!IS_MANUAL_RESET_TIMER(1)) {
    timerReset(1);
  }
#endif

#if TIMERS > 2
  if (!IS_MANUAL_RESET_TIMER(2)) {
    timerReset(2);
  }
#endif

  telemetryReset();

  s_mixer_first_run_done = false;
  mixerPrimeNextRun();

  START_SILENCE_PERIOD();

#if defined(VOICE_CONTROL_SENSOR) && !defined(SIMU)
  CI1302_voiceIntegrationOnFlightReset();
#endif

  RESET_THR_TRACE();

  logicalSwitchesReset();

#if !defined(RTIF_ROLE_RT)  // the UI has the warnings
  if (check) {
    checkAll();
  }
#endif
}

#if !defined(RTIF_ROLE_RT)
void edgeTxClose(uint8_t shutdown)
{
  TRACE("edgeTxClose");

  watchdogSuspend(2000/*20s*/);
  suspendI2CTasks = true;
  suspendUISpecialFunctions(true);

  if (shutdown) {
#if !defined(RTIF_ROLE_UI)
    pulsesStop();
#endif
#if !defined(SIMU)
    // Audio task has been stopped so this will not play
    // when closing the simulator
    AUDIO_BYE();
#endif
    // TODO needed? telemetryEnd();
#if defined(HAPTIC)
    hapticOff();
#endif
  }

  logsClose();

  storageFlushCurrentModel();

#if defined(RTIF_ROLE_UI)
  // First of all, because the supply can end at any moment
  storageCheck(true);
  if (const uint16_t session = rtifUiTakeSession()) {
    g_eeGeneral.globalTimer += session;
    storageDirty(EE_GENERAL);
  }
  // Also what the RT has reported since then
  storageCheck(true);
  if (shutdown) rtifUiStop();
#else
  if (sessionTimer > 0) {
    g_eeGeneral.globalTimer += sessionTimer;
    sessionTimer = 0;
    storageDirty(EE_GENERAL);
  }

  storageCheck(true);

  uint32_t bye_start = time_get_ms();
  while (IS_PLAYING(ID_PLAY_PROMPT_BASE + AU_BYE)) {
    if (time_get_ms() - bye_start > 5000/*5s*/) {
      TRACE("shutdown: bye audio timeout");
      break;
    }
    sleep_ms(10);
  }
#endif

  sleep_ms(100);

#if defined(COLORLCD)
  cancelShutdownAnimation();  // To prevent simulator crash
  MainWindow::instance()->shutdown();
#if defined(LUA)
  extern void unloadLuaTools();
  unloadLuaTools();
  luaUnregisterWidgets();
#endif
#endif

#if defined(LUA)
  luaClose();
#endif

  sdDone();

#if defined(RGB_LEDS)
  turnOffRGBLeds();
#endif
}

void edgeTxResume()
{
  TRACE("edgeTxResume");

  suspendI2CTasks = false;
  if (!sdMounted()) sdInit();

  luaInitMainState();
#if defined(COLORLCD) && defined(LUA)
  // reload widgets
  luaInitThemesAndWidgets();
#endif

  storageReadAll();

#if defined(COLORLCD)
  //TODO: needs to go into storageReadAll()
  TRACE("reloading theme");
  ThemePersistance::instance()->loadDefaultTheme();
  LayoutFactory::loadCustomScreens();
  ViewMain::instance()->show();
#endif

  referenceSystemAudioFiles();

  suspendUISpecialFunctions(false);
}
#endif // !RTIF_ROLE_RT

#define INSTANT_TRIM_MARGIN 10 /* around 1% */

void instantTrim()
{
  int16_t anas_0[MAX_INPUTS];
  evalInputs(e_perout_mode_notrainer | e_perout_mode_nosticks);
  memcpy(anas_0, anas, sizeof(anas_0));

  evalInputs(e_perout_mode_notrainer);

  auto controls = adcGetMaxInputs(ADC_INPUT_MAIN);
  for (uint8_t st = 0; st < controls; st++) {
    uint8_t stick = inputMappingConvertMode(st);
    if (stick != inputMappingGetThrottle()) { // don't instant trim the throttle stick
      bool addTrim = false;
      int16_t delta = 0;
      uint8_t trimFlightMode = getTrimFlightMode(mixerCurrentFlightMode, stick);
      for (uint8_t i = 0; i < MAX_EXPOS; i++) {
        ExpoData * expo = expoAddress(i);
        if (!EXPO_VALID(expo))
          break; // end of list
        if (stick == expo->srcRaw - MIXSRC_FIRST_STICK) {
          if (expo->trimSource < 0) {
            // only default trims will be taken into account
            continue;
          }
          auto newDelta = anas[expo->chn] - anas_0[expo->chn];
          // trim is reversed along with the input, see getSourceTrimValue()
          if (virtualInputsTrimsReversed[expo->chn]) newDelta = -newDelta;
          if (addTrim && delta != newDelta) {
            // avoid 2 different delta values
            addTrim = false;
            break;
          }
          addTrim = true;
          delta = newDelta;
        }
      }
      if (addTrim && abs(delta) >= INSTANT_TRIM_MARGIN) {
        int16_t trim = limit<int16_t>(
            TRIM_EXTENDED_MIN, (delta + trims[stick]) / 2, TRIM_EXTENDED_MAX);
        setTrimValue(trimFlightMode, stick, trim);
      }
    }
  }

  storageDirty(EE_MODEL);
  AUDIO_WARNING2();
}

#if !defined(RTIF_ROLE_UI)
void copySticksToOffset(uint8_t ch)
{
  mixerTaskStop();
  int32_t zero = (int32_t)channelOutputs[ch];

  evalFlightModeMixes(e_perout_mode_nosticks+e_perout_mode_notrainer, 0);
  int32_t val = chans[ch];
  LimitData *ld = limitAddress(ch);
  limit_min_max_t lim = LIMIT_MIN(ld);
  if (val < 0) {
    val = -val;
    lim = LIMIT_MIN(ld);
  }
  zero = (zero*256000 - val*lim) / (1024*256-val);
  ld->offset = makeLimitNumVal(ld->revert ? -zero : zero);

  mixerTaskStart();
  RTIF_PATCH(RTIF_TARGET_MODEL, ld, sizeof(LimitData));
  storageDirty(EE_MODEL);
}

void copyTrimsToOffset(uint8_t ch)
{
  int16_t zero;

  mixerTaskStop();

  evalFlightModeMixes(e_perout_mode_noinput, 0); // do output loop - zero input sticks and trims
  zero = applyLimits(ch, chans[ch]);

  evalFlightModeMixes(e_perout_mode_noinput-e_perout_mode_notrims, 0); // do output loop - only trims

  int16_t output = applyLimits(ch, chans[ch]) - zero;
  LimitData* ld = limitAddress(ch);
  LimitNumVal ofs;
  ofs.rawValue = ld->offset;
  if (!ofs.isSource) {
    int16_t v = ofs.value;
    if (ld->revert)
      output = -output;
    v += (output * 125) / 128;
    ld->offset = makeLimitNumVal(limit((int16_t)-1000, (int16_t)v, (int16_t)1000)); // make sure the offset doesn't go haywire
  }

  mixerTaskStart();
  RTIF_PATCH(RTIF_TARGET_MODEL, &g_model.limitData[ch], sizeof(LimitData));
  storageDirty(EE_MODEL);
}

void copyMinMaxToOutputs(uint8_t ch)
{
  LimitData *ld = limitAddress(ch);
  int16_t min = ld->min;
  int16_t max = ld->max;
  int16_t center = ld->ppmCenter;

  mixerTaskStop();

  for (uint8_t chan = 0; chan < MAX_OUTPUT_CHANNELS; chan++) {
    ld = limitAddress(chan);
    ld->min = min;
    ld->max = max;
    ld->ppmCenter = center;
  }

  mixerTaskStart();
  RTIF_PATCH(RTIF_TARGET_MODEL, g_model.limitData, sizeof(g_model.limitData));
  storageDirty(EE_MODEL);
}
#endif // !RTIF_ROLE_UI

#if defined(PWR_BUTTON_PRESS) || defined(STARTUP_ANIMATION)
uint32_t pwrDelayTime(int delay)
{
  static uint8_t vals[] = { 0, 5, 10, 20, 30 };
  return vals[pwrDelayFromYaml(delay)] * 10;
}

// On radios requiring a two-button chord as accidental-activation
// protection, only the chord itself should start/continue the on/off delay
// countdown; a single button held alone must not.
inline bool pwrDelayHoldActive()
{
#if defined(PWR_BUTTON_DUAL)
  return pwrForcePressed();
#else
  return pwrPressed();
#endif
}
#endif

#if defined(STARTUP_ANIMATION)

inline uint32_t PWR_PRESS_DURATION_MIN()
{
  return pwrDelayTime(g_eeGeneral.pwrOnSpeed);
}

constexpr uint32_t PWR_PRESS_DURATION_MAX = 500; // 5s

void runStartupAnimation()
{
  tmr10ms_t start = get_tmr10ms();
  tmr10ms_t duration = 0;
  bool isPowerOn = false;

  while (pwrDelayHoldActive()) {
    duration = get_tmr10ms() - start;
    if (duration < PWR_PRESS_DURATION_MIN()) {
      drawStartupAnimation(duration, PWR_PRESS_DURATION_MIN());
    }
    else if (duration >= PWR_PRESS_DURATION_MAX) {
      drawSleepBitmap();
      backlightDisable();
    }
    else if (!isPowerOn) {
      isPowerOn = true;
      pwrOn();
#if defined(HAPTIC)
      if (!g_eeGeneral.disablePwrOnOffHaptic &&
          (g_eeGeneral.hapticMode != e_mode_quiet))
        haptic.play(15, 3, PLAY_NOW);
#endif
    }
  }

  if (duration <= PWR_PRESS_DURATION_MIN() || duration >= PWR_PRESS_DURATION_MAX) {
    boardOff();
  }
}
#endif

#if !defined(RTIF_ROLE_UI)
void moveTrimsToOffsets() // copy state of 3 primary to subtrim
{
  int16_t zeros[MAX_OUTPUT_CHANNELS];

  mixerTaskStop();

  evalFlightModeMixes(e_perout_mode_noinput, 0); // do output loop - zero input sticks and trims

  for (uint8_t i = 0; i < MAX_OUTPUT_CHANNELS; i++) {
    zeros[i] = applyLimits(i, chans[i]);
  }

  evalFlightModeMixes(e_perout_mode_noinput-e_perout_mode_notrims, 0); // do output loop - only trims

  for (uint8_t i = 0; i < MAX_OUTPUT_CHANNELS; i++) {
    int16_t diff = applyLimits(i, chans[i]) - zeros[i];
    LimitData* ld = limitAddress(i);
    LimitNumVal ofs;
    ofs.rawValue = ld->offset;
    if (ofs.isSource) continue;
    int16_t v = ofs.value;
    if (ld->revert)
      diff = -diff;
    v += (diff * 125) / 128;

    ld->offset = makeLimitNumVal(limit((int16_t) -1000, (int16_t) v, (int16_t) 1000)); // make sure the offset doesn't go haywire
  }

  // reset all trims, except throttle (if throttle trim)
  for (uint8_t i = 0; i < keysGetMaxTrims(); i++) {
    auto thrStick = g_model.getThrottleStickTrimSource() - MIXSRC_FIRST_TRIM;
    if (i != thrStick || !g_model.thrTrim) {
      int16_t original_trim = getTrimValue(mixerCurrentFlightMode, i);
      for (uint8_t fm=0; fm<MAX_FLIGHT_MODES; fm++) {
        trim_t trim = getRawTrimValue(fm, i);
        if (trim.mode / 2 == fm)
          setTrimValue(fm, i, trim.value - original_trim);
      }
    }
  }

  mixerTaskStart();

  RTIF_PATCH(RTIF_TARGET_MODEL, g_model.limitData, sizeof(g_model.limitData));
  storageDirty(EE_MODEL);
  AUDIO_WARNING2();
}
#endif // !RTIF_ROLE_UI

// Overridden by simulator startup
uint8_t startOptions = 0;

void edgeTxInit()
{
  TRACE("edgeTxInit");

#if !defined(RTIF_ROLE_RT)
  // the simulator can be restarted after edgeTxClose()
  suspendUISpecialFunctions(false);
#endif

#if defined(RTIF_ROLE_UI)
  rtifUiStart();
#endif

#if defined(COLORLCD)
  // SD_CARD_PRESENT() does not work properly on most
  // B&W targets, so that we need to delay the detection
  // until the SD card is mounted (requires RTOS scheduler running)
  if (!SD_CARD_PRESENT() && !UNEXPECTED_SHUTDOWN()) {
    runFatalErrorScreen(STR_NO_SDCARD);
  }
#endif

#if !defined(RTIF_ROLE_RT)
  // Show splash screen (color LCD)
  if (!(startOptions & OPENTX_START_NO_SPLASH))
    startSplash();
#endif

#if !defined(COLORLCD) && !defined(RTIF_ROLE_RT)
  // TODO add a function for this (duplicated)
  menuHandlers[0] = menuMainView;
  menuHandlers[1] = menuModelSelect;

  lcdRefreshWait();
  lcdClear();
  lcdRefresh();
  lcdRefreshWait();
#endif

#if defined(RTIF_ROLE_RT)
  WDG_RESET();
  rtStorageLoad();
  WDG_RESET();
#if defined(RT_USB_JOYSTICK)
  usbJoystickStart();
#endif
#else
  // Load radio.yml so radio settings can be used
#if defined(RTC_BACKUP_RAM)
  // Skip loading if EM startup and radio has RTC backup data
  if (!UNEXPECTED_SHUTDOWN())
    storageReadRadioSettings(false);
#else
  // No RTC backup - try and load even for EM startup
  storageReadRadioSettings(false);
#endif
#endif // RTIF_ROLE_RT

#if defined(GUI) && !defined(COLORLCD)
#if LCD_W == 128
  lcdSetInvert(g_eeGeneral.invertLCD);
#endif
  lcdSetContrast();
#endif

#if !defined(RTIF_ROLE_RT)
  currentBacklightBright = requiredBacklightBright = g_eeGeneral.getBrightness();
  BACKLIGHT_ENABLE(); // we start the backlight during the startup animation
#endif

#if defined(STARTUP_ANIMATION)
  if (WAS_RESET_BY_WATCHDOG_OR_SOFTWARE()) {
    pwrOn();
  }
  else {
    runStartupAnimation();
  }
#else // defined(STARTUP_ANIMATION)
  pwrOn();
#if defined(HAPTIC)
  if (!g_eeGeneral.disablePwrOnOffHaptic &&
      (g_eeGeneral.hapticMode != e_mode_quiet))
    haptic.play(15, 3, PLAY_NOW);
#endif
#endif

#if !defined(RTIF_ROLE_RT)
  // SDCARD related stuff, only enable if normal boot
  if (!UNEXPECTED_SHUTDOWN()) {

    if (!sdMounted())
      sdInit();

#if !defined(COLORLCD)
    if (!sdMounted()) {
      g_eeGeneral.pwrOffSpeed = 2;
      runFatalErrorScreen(STR_NO_SDCARD);
    }
#endif // !defined(COLORLCD)

#if defined(AUTOUPDATE)
    sportStopSendByteLoop();
    if (f_stat(AUTOUPDATE_FILENAME, nullptr) == FR_OK) {
      FrSkyFirmwareInformation information;
      if (readFrSkyFirmwareInformation(AUTOUPDATE_FILENAME, information) == nullptr) {
#if defined(BLUETOOTH)
        if (information.productFamily == FIRMWARE_FAMILY_BLUETOOTH_CHIP) {
          if (bluetooth.flashFirmware(AUTOUPDATE_FILENAME) == nullptr)
            f_unlink(AUTOUPDATE_FILENAME);
        }
#endif // defined(BLUETOOTH)
      }
    }
#endif // defined(AUTOUPDATE)

    logsInit();
  }
#endif // !RTIF_ROLE_RT

#if defined(LUA)
  luaInitMainState();
#endif
#if defined(COLORLCD) && defined(LUA)
  if (!UNEXPECTED_SHUTDOWN()) {
    // lua widget state must be prepared before the call to storageReadAll()
    luaInitThemesAndWidgets();
  }
#endif

#if !defined(RTIF_ROLE_RT)
  // handling of storage for radios
#if defined(RTC_BACKUP_RAM) && !defined(SIMU)
  if (UNEXPECTED_SHUTDOWN()) {
    // SDCARD not available, try to restore last model from RAM
    TRACE("rambackupRestore");
    rambackupRestore();
    logicalSwitchesInit(true);
  }
  else {
    storageReadAll();
  }
#else
  storageReadAll();
#endif
#endif // !RTIF_ROLE_RT

#if defined(GUI) && !defined(COLORLCD) && defined(STARTUP_ANIMATION)
  // Re-apply in case the early radio settings read failed
  lcdSetContrast();
#endif

#if !defined(RTIF_ROLE_UI)
  initSerialPorts();
#endif

#if !defined(RTIF_ROLE_RT)
#if defined(AUDIO)
  currentSpeakerVolume = requiredSpeakerVolume =
      limit<int>(0, g_eeGeneral.speakerVolume + VOLUME_LEVEL_DEF, VOLUME_LEVEL_MAX);
#if !defined(SOFTWARE_VOLUME)
  audioSetVolume(currentSpeakerVolume);
#endif
#endif

  referenceSystemAudioFiles();
  audioQueue.start();

#if defined(COLORLCD)
  ThemePersistance::instance()->loadDefaultTheme();
  if (g_eeGeneral.backlightMode == e_backlight_mode_off) {
    // no backlight mode off on color lcd radios
    g_eeGeneral.backlightMode = e_backlight_mode_keys;
  }
  if (g_eeGeneral.backlightBright > BACKLIGHT_LEVEL_MAX - BACKLIGHT_LEVEL_MIN)
    g_eeGeneral.backlightBright = BACKLIGHT_LEVEL_MAX - BACKLIGHT_LEVEL_MIN;
  if (g_eeGeneral.lightAutoOff < 1)
    g_eeGeneral.lightAutoOff = 1;
#endif

  if (g_eeGeneral.backlightMode != e_backlight_mode_off) {
    // on Tx start turn the light on
    resetBacklightTimeout();
  }

  if (!UNEXPECTED_SHUTDOWN()) {

    uint8_t calibration_needed = !(startOptions & OPENTX_START_NO_CALIBRATION) && (g_eeGeneral.chkSum != evalChkSum());

#if defined(GUI)
    if (!calibration_needed && !(startOptions & OPENTX_START_NO_SPLASH)) {
      if (!g_eeGeneral.dontPlayHello) AUDIO_HELLO();

      waitSplash();
    }
#endif // defined(GUI)

#if defined(COLORLCD)
    LayoutFactory::loadCustomScreens();
#endif

#if defined(BLUETOOTH_PROBE)
    extern volatile uint8_t btChipPresent;
    auto oldBtMode = g_eeGeneral.bluetoothMode;
    g_eeGeneral.bluetoothMode = BLUETOOTH_TELEMETRY;
#endif

#if defined(DEBUG_TRACE_BUFFER)
    trace_event(trace_start, 0x12345678);
#endif

#if defined(TEST_BUILD_WARNING)
    ALERT(STR_TEST_WARNING, STR_TEST_NOTSAFE, AU_ERROR);
#endif

#if defined(FUNCTION_SWITCHES)
    setFSStartupPosition();
#endif

#if defined(GUI)
    if (calibration_needed) {
      cancelSplash();
#if defined(COLORLCD)
      startCalibration();
#else
      chainMenu(menuFirstCalib);
#endif // defined(COLORLCD)
    }
    else if (!(startOptions & OPENTX_START_NO_CHECKS)) {
      checkAlarm();
      checkAll(true);
      PLAY_MODEL_NAME();
    }
#endif // defined(GUI)

#if defined(BLUETOOTH_PROBE)
    if (bluetooth.localAddr[0] != '\0')
      btChipPresent = 1;
    g_eeGeneral.bluetoothMode = oldBtMode;
#endif
  }

#if defined(GUI) && !defined(COLORLCD) && !defined(STARTUP_ANIMATION)
  lcdSetContrast();
#endif

  resetBacklightTimeout();
#endif // !RTIF_ROLE_RT

  LED_ERROR_END();

#if defined(RTIF_ROLE_UI)
  mixerTaskStart();  // only marks the start-up as complete
#elif defined(RTIF_ROLE_RT)
  if (rtContinues()) pulsesStart();  // else the UI starts them
#else
  pulsesStart();
#endif
  WDG_ENABLE(WDG_DURATION);
}

#if defined(SEMIHOSTING)
extern "C" void initialise_monitor_handles();
#endif

#if defined(SIMU)
void simuMain()
#else
int main()
#endif
{
#if defined(RTIF_ROLE_RT)
  WDG_ENABLE(WDG_DURATION);
#endif

#if defined(SEMIHOSTING)
  initialise_monitor_handles();
#endif

#if defined(DEBUG_SEGGER_SYSVIEW)
  SEGGER_SYSVIEW_Conf();
  SEGGER_SYSVIEW_Start();
#endif

#if !defined(SIMU)
  /* Ensure all priority bits are assigned as preemption priority bits. */
#if defined(AT32)
  NVIC_SetPriorityGrouping( NVIC_PRIORITY_GROUP_4 );
#else
  NVIC_SetPriorityGrouping( NVIC_PRIORITYGROUP_4 );
#endif
#endif

  // G: The WDT remains active after a WDT reset -- at maximum clock speed. So it's
  // important to disable it before commencing with system initialisation (or
  // we could put a bunch more WDG_RESET()s in. But I don't like that approach
  // during boot up.)

#if !defined(RTIF_ROLE_RT)
  // after an unexpected reset the radio settings are not read
  generalDefaultDisplay();
#endif

  boardInit();
#if defined(RTIF_ROLE_RT)
  WDG_RESET();
#endif

  modulePortInit();
  pulsesInit();

#if defined(COLORLCD)
  // Do all lvgl init in case of fatal error on startup
  extern void initLvgl();
  initLvgl();
#endif

#if !defined(DISABLE_MCUCHECK)
  checkValidMCU();
#endif

#if defined(IS_FIRMWARE_COMPATIBLE_WITH_BOARD)
  if (!IS_FIRMWARE_COMPATIBLE_WITH_BOARD()) {
    runFatalErrorScreen(STR_WRONG_PCBREV);
  }
#endif

#if defined(RTIF_ROLE_RT)
  WDG_RESET();
#endif
  tasksStart();
}

#if defined(PWR_BUTTON_PRESS)
int pwrDelayFromYaml(int delay)
{
  static int8_t vals[] = { 1, 4, 3, 2, 0 };
  return vals[delay + 2];
}

int pwrDelayToYaml(int delay)
{
  static int8_t vals[] = { 2, -2, 1, 0, -1 };
  return vals[delay];
}
#endif

#if !defined(SIMU)
#if defined(RTIF_ROLE_RT)
// The RT does not switch the radio off
uint32_t pwrCheck() { return e_power_on; }
#elif defined(PWR_BUTTON_PRESS)

inline uint32_t PWR_PRESS_SHUTDOWN_DELAY()
{
#if defined(PWR_BUTTON_MANAGED)
  return 0;
#else
#if !defined(PWR_BUTTON_DUAL)
  if (pwrForcePressed())
    return 0;
#endif
  return pwrDelayTime(g_eeGeneral.pwrOffSpeed);
#endif
}

uint32_t pwr_press_time = 0;

uint32_t pwrPressedDuration()
{
  if (pwr_press_time == 0)
    return 0;

  return get_tmr10ms() - pwr_press_time;
}

#if defined(COLORLCD)
inline tmr10ms_t getTicks() { return g_tmr10ms; }
#endif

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

uint32_t pwrCheck()
{
  const char * message = nullptr;

  enum PwrCheckState {
    PWR_CHECK_ON,
    PWR_CHECK_OFF,
    PWR_CHECK_PAUSED,
  };

  static uint8_t pwr_check_state = PWR_CHECK_ON;

  bool inactivityShutdown = pwrOffDueToInactivity();

  if (pwr_check_state == PWR_CHECK_OFF) {
    return e_power_off;
  }

#if defined(PWR_BUTTON_MANAGED)
  if (pwrPressed()) {
    bool needConfirm =
        (TELEMETRY_STREAMING() && !g_eeGeneral.disableRssiPoweroffAlarm) ||
        (usbPlugged() && getSelectedUsbMode() != USB_UNSELECTED_MODE) ||
        (isTrainerConnected() && !g_eeGeneral.disableTrainerPoweroffAlarm);
    if (!needConfirm) {
#if defined(HAPTIC)
      if (!g_eeGeneral.disablePwrOnOffHaptic &&
          (g_eeGeneral.hapticMode != e_mode_quiet))
        haptic.play(15, 3, PLAY_NOW);
#endif
      pwr_check_state = PWR_CHECK_OFF;
      return e_power_off;
    }
  }
#endif

  if (pwrDelayHoldActive() || inactivityShutdown) {
    if (!inactivityShutdown)
      inactivityTimerReset(ActivitySource::Keys);
#if defined(PWR_BUTTON_DUAL_KEY1)
    if (!inactivityShutdown) {
      killEvents(PWR_BUTTON_DUAL_KEY1);
#if defined(PWR_BUTTON_DUAL_KEY2)
      killEvents(PWR_BUTTON_DUAL_KEY2);
#endif
    }
#endif
    if (TELEMETRY_STREAMING()) {
      message = STR_MODEL_STILL_POWERED;
    }
    if (pwr_check_state == PWR_CHECK_PAUSED) {
      // nothing
    }
    else if (pwr_press_time == 0) {
      pwr_press_time = get_tmr10ms();
      if (message && !g_eeGeneral.disableRssiPoweroffAlarm) {
        audioEvent(AU_MODEL_STILL_POWERED);
      }
    }
    else {
      if (g_eeGeneral.backlightMode != e_backlight_mode_off) {
        BACKLIGHT_ENABLE();
      }
      if (get_tmr10ms() - pwr_press_time > PWR_PRESS_SHUTDOWN_DELAY()) {
#if defined(COLORLCD)
        bool usbConfirmed = !usbPlugged() || getSelectedUsbMode() == USB_UNSELECTED_MODE;
        bool modelConnectedConfirmed = !TELEMETRY_STREAMING() || g_eeGeneral.disableRssiPoweroffAlarm;
        bool trainerConfirmed = !isTrainerConnected();
#endif
#if defined(SHUTDOWN_CONFIRMATION)
        while (1)
#else
        while (
            (usbPlugged() && getSelectedUsbMode() != USB_UNSELECTED_MODE) ||
            (TELEMETRY_STREAMING() && !g_eeGeneral.disableRssiPoweroffAlarm) ||
            (isTrainerConnected() && !g_eeGeneral.disableTrainerPoweroffAlarm))
#endif
        {

#if !defined(COLORLCD)

          lcdRefreshWait();
          lcdClear();

          POPUP_CONFIRMATION(STR_MODEL_SHUTDOWN, nullptr);

          const char* msg = STR_MODEL_STILL_POWERED;
          uint8_t msg_len = strlen(STR_MODEL_STILL_POWERED);
          if (usbPlugged() && getSelectedUsbMode() != USB_UNSELECTED_MODE) {
            msg = STR_USB_STILL_CONNECTED;
            msg_len = strlen(STR_USB_STILL_CONNECTED);
          }
          else if (isTrainerConnected() && !g_eeGeneral.disableTrainerPoweroffAlarm) {
            msg = STR_TRAINER_STILL_CONNECTED;
            msg_len = strlen(STR_TRAINER_STILL_CONNECTED);
          }
          event_t evt = getEvent();
          SET_WARNING_INFO(msg, msg_len, 0);
          DISPLAY_WARNING(evt);
          LED_ERROR_BEGIN();

          WDG_RESET();
          lcdRefresh();

          if (warningResult) {
            pwr_check_state = PWR_CHECK_OFF;
            return e_power_off;
          }
          else if (!warningText) {
            // shutdown has been cancelled
            pwr_check_state = PWR_CHECK_PAUSED;
            LED_ERROR_END();
            return e_power_on;
          }
#else  // COLORLCD

          cancelShutdownAnimation();

          const char* message = nullptr;
          std::function<bool(void)> closeCondition = nullptr;
          if (!usbConfirmed) {
            message = STR_USB_STILL_CONNECTED;
            closeCondition = [](){
              return !usbPlugged();
            };
          }
          else if (!modelConnectedConfirmed) {
            message = STR_MODEL_STILL_POWERED;
            closeCondition = []() {
              tmr10ms_t startTime = getTicks();
              while (!TELEMETRY_STREAMING()) {
                if (getTicks() - startTime > TELEMETRY_CHECK_DELAY10ms) break;
              }
              return !TELEMETRY_STREAMING() || g_eeGeneral.disableRssiPoweroffAlarm;
            };
          }
          else if (!trainerConfirmed && !g_eeGeneral.disableTrainerPoweroffAlarm) {
            message = STR_TRAINER_STILL_CONNECTED;
            closeCondition = [](){
              return !isTrainerConnected();
            };
          }

          // TODO: abort dialog condition (here, RSSI lost / USB connected)
          if (confirmationDialog(STR_MODEL_SHUTDOWN, message, false, closeCondition)) {
            if( message == STR_USB_STILL_CONNECTED)
              usbConfirmed=true;
            if( message == STR_MODEL_STILL_POWERED)
              modelConnectedConfirmed = true;

            if(!usbConfirmed || !modelConnectedConfirmed)
              continue;

            pwr_check_state = PWR_CHECK_OFF;
            return e_power_off;
          } else {
            // shutdown has been cancelled
            pwr_check_state = PWR_CHECK_PAUSED;
            LED_ERROR_END();
            return e_power_on;
          }

#endif // COLORLCD
        }

#if defined(HAPTIC)
        if (!g_eeGeneral.disablePwrOnOffHaptic &&
            (g_eeGeneral.hapticMode != e_mode_quiet))
          haptic.play(15, 3, PLAY_NOW);
#endif
        pwr_check_state = PWR_CHECK_OFF;
        return e_power_off;
      }
      else {
        drawShutdownAnimation(pwrPressedDuration(), PWR_PRESS_SHUTDOWN_DELAY(), message);
        return e_power_press;
      }
    }
  }
  else {
#if defined(COLORLCD)
    cancelShutdownAnimation();
#endif
    pwr_check_state = PWR_CHECK_ON;
    pwr_press_time = 0;
  }

  return e_power_on;
}
#else
uint32_t pwrCheck()
{
#if defined(SOFT_PWR_CTRL)
  if (pwrPressed()) {
    return e_power_on;
  }
#endif

  if (usbPlugged()) {
    return e_power_usb;
  }

  if (!g_eeGeneral.disableRssiPoweroffAlarm) {
    if (TELEMETRY_STREAMING()) {
      RAISE_ALERT(STR_MODEL, STR_MODEL_STILL_POWERED, STR_PRESS_ENTER_TO_CONFIRM, AU_MODEL_STILL_POWERED);
      while (TELEMETRY_STREAMING()) {
        resetForcePowerOffRequest();
        sleep_ms(20);
        if (pwrPressed()) {
          return e_power_on;
        }
        else if (readKeys() == (1 << KEY_ENTER)) {
          return e_power_off;
        }
      }
    }
  }

  return e_power_off;
}
#endif  // defined(PWR_BUTTON_PRESS)
#endif  // !defined(SIMU)

uint32_t availableMemory()
{
#if defined(SIMU)
  return 1000;
#else
  extern unsigned char *heap;
  extern int _heap_end;

  struct mallinfo info = mallinfo();

#if defined(USE_CUSTOM_ALLOCATOR)
  return ((uint32_t)((unsigned char *)&_heap_end - heap)) + info.fordblks + custom_avail();
#else
  return ((uint32_t)((unsigned char *)&_heap_end - heap)) + info.fordblks;
#endif
#endif
}

#define FEATURE_ENABLED(f) (g_model.f == OVERRIDE_GLOBAL && g_eeGeneral.f == 0) || (g_model.f == OVERRIDE_ON)

// Radio menu tab state
#if defined(COLORLCD)
bool radioThemesEnabled() {
  return FEATURE_ENABLED(radioThemesDisabled);
}
#endif
bool radioGFEnabled() {
  return FEATURE_ENABLED(radioGFDisabled);
}
#if !defined(RTIF_ROLE_RT)
bool radioTrainerEnabled() {
  return FEATURE_ENABLED(radioTrainerDisabled);
}
#endif

// Model menu tab state
bool modelHeliEnabled() {
  return FEATURE_ENABLED(modelHeliDisabled);
}
#if !defined(RTIF_ROLE_RT)
bool modelFMEnabled() {
  return FEATURE_ENABLED(modelFMDisabled);
}
bool modelCurvesEnabled() {
  return FEATURE_ENABLED(modelCurvesDisabled);
}
bool modelGVEnabled() {
  return FEATURE_ENABLED(modelGVDisabled);
}
bool modelLSEnabled() {
  return FEATURE_ENABLED(modelLSDisabled);
}
#endif

bool modelSFEnabled() {
  return FEATURE_ENABLED(modelSFDisabled);
}
#if !defined(RTIF_ROLE_RT)
bool modelCustomScriptsEnabled() {
  return FEATURE_ENABLED(modelCustomScriptsDisabled);
}
bool modelTelemetryEnabled() {
  return FEATURE_ENABLED(modelTelemetryDisabled);
}
#endif

void getMixSrcRange(const int source, int16_t & valMin, int16_t & valMax, LcdFlags * flags)
{
  int asrc = abs(source);

  if (asrc >= MIXSRC_FIRST_TRIM && asrc <= MIXSRC_LAST_TRIM) {
    valMax = g_model.extendedTrims ? TRIM_EXTENDED_MAX : TRIM_MAX;
    valMin = -valMax;
  }
#if defined(LUA_INPUTS)
  else if (asrc >= MIXSRC_FIRST_LUA && asrc <= MIXSRC_LAST_LUA) {
    valMax = MIXSRC_MAX_VALUE;
    valMin = -valMax;
  }
#endif
  else if (asrc < MIXSRC_FIRST_CH) {
    valMax = 100;
    valMin = -valMax;
  }
  else if (asrc <= MIXSRC_LAST_CH) {
    valMax = g_model.extendedLimits ? LIMIT_EXT_PERCENT : 100;
    valMin = -valMax;
  }
#if defined(GVARS)
  else if (asrc >= MIXSRC_FIRST_GVAR && asrc <= MIXSRC_LAST_GVAR) {
    valMax = min<int>(CFN_GVAR_CST_MAX, MODEL_GVAR_MAX(asrc-MIXSRC_FIRST_GVAR));
    valMin = max<int>(CFN_GVAR_CST_MIN, MODEL_GVAR_MIN(asrc-MIXSRC_FIRST_GVAR));
    if (flags && g_model.gvars[asrc-MIXSRC_FIRST_GVAR].prec)
      *flags |= PREC1;
  }
#endif
  else if (asrc == MIXSRC_TX_VOLTAGE) {
    valMax =  255;
    valMin = 0;
    if (flags)
      *flags |= PREC1;
  }
#if defined(MODULE_BATTERY_SENSOR)
  else if (asrc == MIXSRC_TX_BAT_CURRENT) {
    valMax = 330;
    valMin = -valMax;
    if (flags)
      *flags |= PREC1;
  }
  else if (asrc == MIXSRC_TX_BAT_POWER) {
    valMax = 30000;
    valMin = -valMax;
    if (flags)
      *flags |= PREC2;
  }
#endif
#if defined(LUMINOSITY_SENSOR)
  else if (asrc == MIXSRC_LIGHT) {
    valMax = 100;
    valMin = -valMax;
  }
#endif
  else if (asrc == MIXSRC_TX_TIME) {
    valMax =  23 * 60 + 59;
    valMin = 0;
  }
  else if (asrc >= MIXSRC_FIRST_TIMER && asrc <= MIXSRC_LAST_TIMER) {
    valMax =  9 * 60 * 60 - 1;
    valMin = -valMax;
    if (flags)
      *flags |= TIMEHOUR;
  }
  else {
    valMax = MIXSRC_MAX_VALUE;
    valMin = -valMax;
  }
}

bool validateLSV2Range(LogicalSwitchData* cs, int16_t& v2_min, int16_t& v2_max, LcdFlags* lf)
{
  getMixSrcRange(cs->v1, v2_min, v2_max, lf);
  if ((cs->func == LS_FUNC_APOS) || (cs->func == LS_FUNC_ANEG)) {
    if (v2_min >= 0) {
      // min >= 0 && max >= 0
    } else if (v2_max < 0) {
      // min < 0 && max < 0
      int16_t v = v2_min;
      v2_min = -v2_max;
      v2_max = -v;
    } else {
      // min < 0 && max >= 0
      v2_min = 0;
    }
  } else {
    uint16_t v = v2_max - v2_min;
    if (v > MIXSRC_MAX_VALUE) v = MIXSRC_MAX_VALUE;
    if (cs->func == LS_FUNC_DIFFEGREATER) {
      // delta range (min - max) .. (max - min)
      v2_max = v;
      v2_min = -v;
    } else if (cs->func == LS_FUNC_ADIFFEGREATER) {
      // abs delta range 0 .. (max - min)
      v2_max = v;
      v2_min = 0;
    }
  }

  bool rv = false;

  if (cs->v2 < v2_min) { cs->v2 = v2_min; rv = true; }
  else if (cs->v2 > v2_max) { cs->v2 = v2_max; rv = true; }

  return rv;
}

bool validateSFGV(CustomFunctionData* cfn)
{
  bool rv = false;

  if (CFN_FUNC(cfn) == FUNC_ADJUST_GVAR && CFN_GVAR_MODE(cfn) == FUNC_ADJUST_GVAR_CONSTANT) {
    int16_t v = CFN_PARAM(cfn);
    int16_t vmin, vmax;
    getMixSrcRange(CFN_GVAR_INDEX(cfn) + MIXSRC_FIRST_GVAR, vmin, vmax);
    if (v < vmin) v = vmin;
    else if (v > vmax) v = vmax;
    if (CFN_PARAM(cfn) != v) rv = true;
    CFN_PARAM(cfn) = v;
  }

  return rv;
}
