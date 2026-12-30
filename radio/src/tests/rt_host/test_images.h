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

#pragma once

// Radio and model settings that the UI of the tests pushes. The RT program
// builds them with "--build <name>".

#include <stdint.h>

// Fills g_eeGeneral and g_model, false: unknown name
bool loadTestImage(const char* name);

// Fields of the active images that tests change, with their index
enum TestField : uint8_t {
  // Radio
  FIELD_BATTERY_WARNING,   // vBatWarn, in 100 mV
  FIELD_CALIB_MID,         // input; also corrects chkSum
  FIELD_POT_TYPE,          // pot
  FIELD_SERIAL_PORT,       // the complete field
  FIELD_TRAINER_CONTACTS,  // trainerTipOnly
  FIELD_FLEX_INPUT,        // flex switch, the pot
  FIELD_SWITCH_TYPE,       // switch
  FIELD_SWITCH_START,      // switch, its position at the start
  FIELD_BAUDRATE,          // internalModuleBaudrate
  FIELD_POWER_OFF,         // pwrOffIfInactive, in minutes
  FIELD_USB_MODE,          // USBMode
  // Model
  FIELD_MIX_WEIGHT,      // mix
  FIELD_MIX_SWITCH,      // mix: only while this switch is down
  FIELD_MIX_SOURCE,      // mix, for the channel with the same number, 0: none
  FIELD_LUA_FALLBACK,    // Lua output: value, or TEST_LUA_HOLD
  FIELD_LUA_THROTTLE,    // Lua output: a throttle needs it
  FIELD_FAILSAFE_MODE,   // module
  FIELD_CHANNELS_COUNT,  // module, 0 = 8 channels
  FIELD_SUB_TYPE,        // module
  FIELD_MODULE_ID,       // module, header.modelId
  FIELD_PHY_MODE,        // module
  FIELD_MULTI_PROTOCOL,  // module, multi.rfProtocol
  FIELD_CRSF_BAUDRATE,   // module, index in CROSSFIRE_BAUDRATES
  FIELD_SENSOR_ID,       // sensor
  FIELD_SENSOR_LABEL,    // sensor: first character
  FIELD_SENSOR_CONSUMPTION,  // sensor: calculated, with this persistent value
  FIELD_TIMER,       // timer: persistent, only a command resets it, value
  FIELD_STICKY,      // state of TEST_STICKY_SWITCH, which is persistent then
  FIELD_STICKY_OFF,  // source that switches it off, 0 = none
  FIELD_GVAR_LIMIT,  // maximum of the GVar
  FIELD_TRIM_MODE,   // trim in flight mode 0
  FIELD_CURVES,      // sticks 1 to 3 have curves, the first of value points
  FIELD_JOYSTICK_EXT_MODE,
  FIELD_JOYSTICK_IF_MODE,
  FIELD_JOYSTICK_CIRCULAR_CUT,
  FIELD_JOYSTICK_CHANNEL,  // channel: all bits of its two bytes
  // Function switches of the model, the index is that of the function switch
  FIELD_CFS_TYPE,
  FIELD_CFS_GROUP,
  FIELD_CFS_START,
  FIELD_CFS_ALWAYS_ON,  // group
  FIELD_CFS_PUSH,       // special function 10 pushes it for so many 100 ms
  FIELD_CFS_PUSHED,     // as if this function was pushing it for a long time
  FIELD_CFS_STATE,
};
constexpr int TEST_LUA_HOLD = 10000;
void setTestField(TestField field, int index, int value);

void setTestState();

// The trainer controls stick 1 and has just sent value
void setTestTrainer(int value);

// ---- Contents of "basic"

// The sticks control channels 1 to 4. Their calibration and the one of the
// other inputs, except the pot with 6 positions:
struct TestCalib {
  int16_t mid;
  int16_t spanNeg;
  int16_t spanPos;
};
constexpr TestCalib testCalib(int input)
{
  return {(int16_t)(1000 + 10 * input), (int16_t)(800 + 10 * input),
          (int16_t)(850 + 10 * input)};
}

constexpr int TEST_MULTIPOS_INPUT = 5;
constexpr uint8_t TEST_MULTIPOS_STEPS[5] = {10, 30, 55, 80, 110};

// Logical switches 1 to 12 are on while stick 1 is right of the center
constexpr int TEST_LOGICAL_SWITCHES = 12;
// Only a command switches this sticky one
constexpr int TEST_STICKY_SWITCH = 20;

// Flight mode 1 is active while this switch (TEST_SW_TIMERS) is in the middle
constexpr int TEST_FLIGHT_MODE_SWITCH = 7;

// Timer 1 always runs. Timer 2 counts down with beeps and vibration, timer 3
// announces the minutes; both run while TEST_SW_TIMERS is down.
constexpr int TEST_COUNTDOWN_START = 12;
constexpr int TEST_MINUTES_START = 62;

// Special functions of the model, each active while its switch is down
enum TestSwitch {
  TEST_SW_SOUND,   // sound 1 once; sound 2 once, but not at the start
  TEST_SW_TRACK,   // file TEST_TRACK, every second
  TEST_SW_VALUE,   // value of stick 1 once
  TEST_SW_MUSIC,   // background music, file TEST_MUSIC
  TEST_SW_HAPTIC,  // vibration once
  TEST_SW_TRIM,    // instant trim
  TEST_SW_RESET,   // reset flight
  TEST_SW_TIMERS,
};
// Sound 3 is played when the logical switches go on.
#define TEST_TRACK "track"
#define TEST_MUSIC "longname"  // without a terminating 0

// Numbers in the messages; test_images.cpp compares them with the firmware
constexpr int TEST_SOUND_1 = 41;  // AU_SPECIAL_SOUND_FIRST
constexpr int TEST_ALARMS[] = {5, 7, 8, 11, 38, 39, 40};
constexpr int TEST_VIBRATION = 57;    // AU_SPECIAL_SOUND_LAST
constexpr int TEST_LUA_1 = 33;        // MIXSRC_FIRST_LUA
constexpr int TEST_STICK_1 = 87;      // MIXSRC_FIRST_STICK
constexpr int TEST_MUSIC_ACTIVE = 7;  // FUNCTION_BACKGND_MUSIC
constexpr int TEST_CROSSFIRE = 5;     // MODULE_TYPE_CROSSFIRE
constexpr int TEST_MUSIC_INDEX = 4;   // number of the special function

// The flex switch and the pot that can move it
constexpr int TEST_FLEX_SWITCH = 0;
constexpr int TEST_POT_1 = 4;  // its input

// All 99 sensors are in use, most of them without a unit. "few-sensors" is the
// same, but only every TEST_SENSOR_STEP-th sensor is in use.
constexpr int TEST_CELLS_SENSOR = 10;
constexpr int TEST_GPS_SENSOR = 20;
constexpr int TEST_DATETIME_SENSOR = 30;
constexpr int TEST_TEXT_SENSOR = 40;
constexpr int TEST_SENSOR_STEP = 5;

// Masks as in readKeys()
constexpr uint32_t TEST_SKIP_KEYS = 0x2800;   // RTIF_SKIP_KEYS
constexpr uint32_t TEST_CONFIRM_KEYS = 0x18;  // RTIF_CONFIRM_KEYS

// ---- Contents of "checks"

// As "basic", but the model warns if the throttle is not down or this pot is
// not in the centre. The instant trim does not work at the start.
constexpr int TEST_THROTTLE_INPUT = 2;
constexpr int TEST_CHECKED_POT = 4;

// ---- Contents of "uncalibrated"

// As "basic", but the calibration is not valid and pulses stay off. Then the
// state that setTestState() sets stays as it is:
struct TestModule {
  uint8_t protocol;
  uint8_t mode;
  uint8_t isELRS;
  uint8_t major;
  uint8_t minor;
  uint8_t revision;
  char name[16];
};
constexpr TestModule TEST_MODULES[2] = {{3, 1, 0, 10, 11, 12, "internal"},
                                        {5, 2, 1, 20, 21, 22, "external"}};
constexpr int TEST_TRAINER_STATE = 2;
constexpr int TEST_SESSION_TIME = 200;
constexpr int TEST_THROTTLE_TIME = 300;
constexpr int TEST_THROTTLE_PERCENT_TIME = 400;
