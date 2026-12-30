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

#include "tests/rt_host/test_images.h"

#include <string.h>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "hal/switch_driver.h"
#include "telemetry/crossfire.h"
#include "telemetry/telemetry.h"
#include "telemetry/telemetry_sensors.h"
#include "trainer.h"

extern uint8_t trainerStatus;

static_assert(TEST_SOUND_1 == AU_SPECIAL_SOUND_FIRST);
static_assert(TEST_VIBRATION == AU_SPECIAL_SOUND_LAST);
static_assert(TEST_LUA_1 == MIXSRC_FIRST_LUA);
static_assert(TEST_STICK_1 == MIXSRC_FIRST_STICK);
static_assert(TEST_CROSSFIRE == MODULE_TYPE_CROSSFIRE);
static_assert(TEST_MUSIC_ACTIVE == FUNCTION_BACKGND_MUSIC);

static_assert(TEST_ALARMS[0] == AU_TX_BATTERY_LOW &&
              TEST_ALARMS[1] == AU_RSSI_ORANGE &&
              TEST_ALARMS[2] == AU_RSSI_RED &&
              TEST_ALARMS[3] == AU_TELEMETRY_LOST &&
              TEST_ALARMS[4] == AU_TIMER1_ELAPSED &&
              TEST_ALARMS[6] == AU_TIMER3_ELAPSED);
static_assert(TEST_SKIP_KEYS == RTIF_SKIP_KEYS);
static_assert(TEST_CONFIRM_KEYS == RTIF_CONFIRM_KEYS);

static int switchDown(int sw) { return SWSRC_FIRST_SWITCH + 3 * sw + 2; }

static CustomFunctionData& addFunction(int swtch, Functions func, int repeat,
                                       int param)
{
  int i = 0;
  while (g_model.customFn[i].swtch) i++;
  CustomFunctionData& cfn = g_model.customFn[i];
  cfn.swtch = swtch;
  cfn.func = func;
  cfn.all.val = param;
  cfn.active = 1;
  cfn.repeat = repeat;
  return cfn;
}

static void loadFunctions()
{
  addFunction(switchDown(TEST_SW_SOUND), FUNC_PLAY_SOUND, 0, 0);
  addFunction(switchDown(TEST_SW_SOUND), FUNC_PLAY_SOUND,
              CFN_PLAY_REPEAT_NOSTART, 1);
  memcpy(
      addFunction(switchDown(TEST_SW_TRACK), FUNC_PLAY_TRACK, 1, 0).play.name,
      TEST_TRACK, sizeof(TEST_TRACK) - 1);
  addFunction(switchDown(TEST_SW_VALUE), FUNC_PLAY_VALUE, 0,
              MIXSRC_FIRST_STICK);
  memcpy(addFunction(switchDown(TEST_SW_MUSIC), FUNC_BACKGND_MUSIC, 0, 0)
             .play.name,
         TEST_MUSIC, sizeof(TEST_MUSIC) - 1);
  addFunction(switchDown(TEST_SW_HAPTIC), FUNC_HAPTIC, 0, 0);
  addFunction(switchDown(TEST_SW_TRIM), FUNC_INSTANT_TRIM, 0, 0);
  addFunction(switchDown(TEST_SW_RESET), FUNC_RESET, 0, FUNC_RESET_FLIGHT);
  addFunction(SWSRC_FIRST_LOGICAL_SWITCH, FUNC_PLAY_SOUND, 0, 2);

  // Instant trim works on the inputs
  ExpoData& expo = g_model.expoData[0];
  expo.mode = 3;
  expo.srcRaw = MIXSRC_FIRST_STICK;
  expo.weight = 100;
}

static void loadBasic(int sensorStep)
{
  for (int i = 0; i < adcGetMaxCalibratedInputs(); i++) {
    const TestCalib calib = testCalib(i);
    g_eeGeneral.calib[i] = {calib.mid, calib.spanNeg, calib.spanPos};
  }
  StepsCalibData steps = {DIM(TEST_MULTIPOS_STEPS), {}};
  memcpy(steps.steps, TEST_MULTIPOS_STEPS, sizeof(steps.steps));
  memcpy(&g_eeGeneral.calib[TEST_MULTIPOS_INPUT], &steps, sizeof(steps));
  g_eeGeneral.potsConfig = adcGetDefaultPotsConfig();
  g_eeGeneral.chkSum = evalChkSum();
  g_eeGeneral.vBatWarn = 65;
  for (int i = 0; i < switchGetMaxSwitches(); i++)
    g_eeGeneral.switchConfig[i].type = SWITCH_3POS;

  for (int i = 0; i < 4; i++) {
    MixData& mix = g_model.mixData[i];
    mix.destCh = i;
    mix.srcRaw = MIXSRC_FIRST_STICK + i;
    mix.weight = 100;
  }
  for (int i = 0; i < TEST_LOGICAL_SWITCHES; i++) {
    LogicalSwitchData& ls = g_model.logicalSw[i];
    ls.func = LS_FUNC_VPOS;
    ls.v1 = MIXSRC_FIRST_STICK;
    ls.v2 = 0;
  }
  g_model.logicalSw[TEST_STICKY_SWITCH].func = LS_FUNC_STICKY;
  g_model.flightModeData[1].swtch =
      SWSRC_FIRST_SWITCH + 3 * TEST_FLIGHT_MODE_SWITCH + 1;
  loadFunctions();

  g_model.timers[0].mode = TMRMODE_ON;
  TimerData& countdown = g_model.timers[1];
  countdown.mode = TMRMODE_ON;
  countdown.swtch = switchDown(TEST_SW_TIMERS);
  countdown.start = TEST_COUNTDOWN_START;
  countdown.countdownStart = -1;  // the last 10 seconds
  countdown.countdownBeep = COUNTDOWN_BEEPS;
  countdown.extraHaptic = 1;
  TimerData& minutes = g_model.timers[2];
  minutes.mode = TMRMODE_ON;
  minutes.swtch = switchDown(TEST_SW_TIMERS);
  minutes.start = TEST_MINUTES_START;
  minutes.minuteBeep = 1;
  timerReset(1);
  timerReset(2);

  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i += sensorStep)
    g_model.telemetrySensors[i].label[0] = 'S';
  g_model.telemetrySensors[TEST_CELLS_SENSOR].unit = UNIT_CELLS;
  g_model.telemetrySensors[TEST_GPS_SENSOR].unit = UNIT_GPS;
  g_model.telemetrySensors[TEST_DATETIME_SENSOR].unit = UNIT_DATETIME;
  g_model.telemetrySensors[TEST_TEXT_SENSOR].unit = UNIT_TEXT;
}

static void loadChecks()
{
  loadBasic(1);
  for (CustomFunctionData& cfn : g_model.customFn)
    if (cfn.func == FUNC_INSTANT_TRIM) cfn.repeat = CFN_PLAY_REPEAT_NOSTART;
}

static void loadUncalibrated()
{
  loadBasic(1);
  g_eeGeneral.chkSum++;
}

void setTestState()
{
  for (int i = 0; i < 2; i++) {
    const TestModule& module = TEST_MODULES[i];
    moduleState[i].protocol = module.protocol;
    moduleState[i].mode = module.mode;
    CrossfireModuleStatus& crsf = crossfireModuleStatus[i];
    crsf.isELRS = module.isELRS;
    crsf.major = module.major;
    crsf.minor = module.minor;
    crsf.revision = module.revision;
    strcpy(crsf.name, module.name);
  }
  allowNewSensors = true;
  trainerStatus = TEST_TRAINER_STATE;
  outputTelemetryBuffer.destination = TELEMETRY_ENDPOINT_SPORT;
  sessionTimer = TEST_SESSION_TIME;
  s_timeCumThr = TEST_THROTTLE_TIME;
  s_timeCum16ThrP = TEST_THROTTLE_PERCENT_TIME;
}

void setTestField(TestField field, int index, int value)
{
  ModuleData& module = g_model.moduleData[index % NUM_MODULES];
  TelemetrySensor& sensor = g_model.telemetrySensors[index];
  LuaFallbackData& luaOutput =
      g_model.splitExt.scripts[index / MAX_SCRIPT_OUTPUTS % MAX_SCRIPTS]
          .outputs[index % MAX_SCRIPT_OUTPUTS];
  customSwitch& cfs = g_model.customSwitches[index % DATA_FUNCTION_SWITCHES];
  switch (field) {
    case FIELD_BATTERY_WARNING:
      g_eeGeneral.vBatWarn = value;
      break;
    case FIELD_CALIB_MID:
      g_eeGeneral.calib[index].mid = value;
      g_eeGeneral.chkSum = evalChkSum();
      break;
    case FIELD_POT_TYPE:
      g_eeGeneral.potsConfig = bfSet<potconfig_t>(
          g_eeGeneral.potsConfig, value, POT_CFG_BITS * index,
          POT_CFG_TYPE_BITS);
      break;
    case FIELD_SERIAL_PORT:
      g_eeGeneral.serialPort = value;
      break;
    case FIELD_TRAINER_CONTACTS:
      g_eeGeneral.trainerTipOnly = value;
      break;
    case FIELD_FLEX_INPUT:
      g_eeGeneral.flexSwitchInputs[index] = value;
      break;
    case FIELD_SWITCH_TYPE:
      g_eeGeneral.switchConfig[index].type = value;
      break;
    case FIELD_SWITCH_START:
      g_eeGeneral.switchConfig[index].start = value;
      break;
    case FIELD_BAUDRATE:
      g_eeGeneral.internalModuleBaudrate = value;
      break;
    case FIELD_POWER_OFF:
      g_eeGeneral.pwrOffIfInactive = value;
      break;
    case FIELD_USB_MODE:
      g_eeGeneral.USBMode = value;
      break;
    case FIELD_MIX_WEIGHT:
      g_model.mixData[index].weight = value;
      break;
    case FIELD_MIX_SWITCH:
      g_model.mixData[index].swtch = switchDown(value);
      break;
    case FIELD_MIX_SOURCE:
      memset(&g_model.mixData[index], 0, sizeof(MixData));
      if (value) {
        g_model.mixData[index].destCh = index;
        g_model.mixData[index].srcRaw = value;
        g_model.mixData[index].weight = 100;
      }
      break;
    case FIELD_LUA_FALLBACK:
      luaOutput.mode =
          value == TEST_LUA_HOLD ? LUA_FALLBACK_HOLD : LUA_FALLBACK_VALUE;
      luaOutput.value = value == TEST_LUA_HOLD ? 0 : value;
      break;
    case FIELD_LUA_THROTTLE:
      luaOutput.throttle = value;
      break;
    case FIELD_FAILSAFE_MODE:
      module.failsafeMode = value;
      break;
    case FIELD_CHANNELS_COUNT:
      module.channelsCount = value;
      break;
    case FIELD_SUB_TYPE:
      module.subType = value;
      break;
    case FIELD_MODULE_ID:
      g_model.header.modelId[index] = value;
      break;
    case FIELD_PHY_MODE:
      module.afhds3.phyMode = value;
      break;
    case FIELD_MULTI_PROTOCOL:
      module.multi.rfProtocol = value;
      break;
    case FIELD_CRSF_BAUDRATE:
      module.crsf.telemetryBaudrate = CROSSFIRE_INDEX_TO_STORE(value);
      break;
    case FIELD_SENSOR_ID:
      sensor.id = value;
      break;
    case FIELD_SENSOR_LABEL:
      sensor.label[0] = value;
      break;
    case FIELD_SENSOR_CONSUMPTION:
      sensor.type = TELEM_TYPE_CALCULATED;
      sensor.formula = TELEM_FORMULA_CONSUMPTION;
      sensor.persistent = 1;
      sensor.persistentValue = value;
      break;
    case FIELD_TIMER:
      g_model.timers[index].persistent = 2;
      g_model.timers[index].value = value;
      break;
    case FIELD_STICKY:
      g_model.logicalSw[TEST_STICKY_SWITCH].lsPersist = 1;
      g_model.logicalSw[TEST_STICKY_SWITCH].lsState = value;
      break;
    case FIELD_STICKY_OFF:
      g_model.logicalSw[TEST_STICKY_SWITCH].v2 = value;
      break;
    case FIELD_GVAR_LIMIT:
      g_model.gvars[index].max = GVAR_MAX - value;
      break;
    case FIELD_TRIM_MODE:
      g_model.flightModeData[0].trim[index].mode = value;
      break;
    case FIELD_CURVES: {
      int8_t* point = g_model.points;
      for (int i = 0; i < 3; i++) {
        const int n = value + 2 * i;
        g_model.curves[i].points = n - 5;
        for (int j = 0; j < n; j++) *point++ = (17 * i + 31 * j) % 101 - 50;
        g_model.mixData[i].curve.type = CURVE_REF_CUSTOM;
        g_model.mixData[i].curve.value = i + 1;
      }
      break;
    }
    case FIELD_JOYSTICK_EXT_MODE:
      g_model.usbJoystickExtMode = value;
      break;
    case FIELD_JOYSTICK_IF_MODE:
      g_model.usbJoystickIfMode = value;
      break;
    case FIELD_JOYSTICK_CIRCULAR_CUT:
      g_model.usbJoystickCircularCut = value;
      break;
    case FIELD_JOYSTICK_CHANNEL:
      static_assert(sizeof(USBJoystickChData) == 2);
      memcpy(&g_model.usbJoystickCh[index], &value, 2);
      break;
    case FIELD_CFS_TYPE:
      cfs.type = value;
      break;
    case FIELD_CFS_GROUP:
      cfs.group = value;
      break;
    case FIELD_CFS_START:
      cfs.start = value;
      break;
    case FIELD_CFS_ALWAYS_ON:
      g_model.cfsSetGroupAlwaysOn(index, value);
      break;
    case FIELD_CFS_PUSH: {
      CustomFunctionData& cfn = g_model.customFn[9];
      cfn.swtch = switchDown(TEST_SW_SOUND);
      cfn.func = FUNC_PUSH_CUST_SWITCH;
      cfn.all.param = index;
      cfn.all.val = value;
      cfn.active = 1;
      break;
    }
    case FIELD_CFS_PUSHED:
      g_model.sfPushState = 1 << index;
      g_model.customFn[9].all.val2 = INT32_MAX;
      break;
    case FIELD_CFS_STATE:
      cfs.state = value;
      break;
  }
}

void setTestTrainer(int value)
{
  if (!isFunctionActive(FUNCTION_TRAINER_STICK1)) {
    addFunction(SWSRC_ON, FUNC_TRAINER, 0, 0);  // all sticks
    TrainerMix& mix = g_eeGeneral.trainer.mix[0];
    mix.mode = TRAINER_REPL;
    mix.srcChn = 0;
    mix.studWeight = 50;
  }
  trainerInput[0] = value;
  trainerResetTimer();
}

bool loadTestImage(const char* name)
{
  if (!strcmp(name, "basic"))
    loadBasic(1);
  else if (!strcmp(name, "few-sensors"))
    loadBasic(TEST_SENSOR_STEP);
  else if (!strcmp(name, "checks"))
    loadChecks();
  else if (!strcmp(name, "uncalibrated"))
    loadUncalibrated();
  else
    return false;
  loadCurves();
  return true;
}
