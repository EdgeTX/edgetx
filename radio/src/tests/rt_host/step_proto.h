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

// Messages between a test and the RT program. The test sends one StepIn for
// each millisecond, the program runs it and answers with one StepOut. Both
// use the socket that the program gets as its standard input.

#include <stdint.h>

constexpr int STEP_ANALOGS = 20;
constexpr int STEP_SWITCHES = 32;
constexpr int STEP_MODULES = 2;
constexpr int STEP_CHANNELS = 32;
constexpr int STEP_TIMERS = 3;
constexpr int STEP_SENSORS = 99;
constexpr int STEP_PATTERNS = 17;  // numbers 1 to 16
constexpr int STEP_RADIO_SIZE = 918;
constexpr int STEP_MODEL_SIZE = 6161;

// Something that the test cannot reach from outside. The program does it
// before it runs the tasks.
struct TestCall {
  enum Type : uint8_t {
    TELEM_VALUE,   // sets sensor index to value
    TELEM_TEXT,    // sets sensor index to text
    TELEM_RSSI,    // telemetry with the RSSI value was received
    POPUP,         // rtifPopup(index)
    AUDIO_EVENT,   // audioEvent(index), value times
    MODULE_TYPE,   // the model uses module index with type value, subtype part
    MODULE_MODE,   // sets the mode of module index, as the RT itself does
    BIND_STATUS,   // of the Multi module index
    SET_TRIM,      // trim index in flight mode 0
    SET_LIMITS,    // of channel index: min value, max -value-1, centre value+2
    SET_FAILSAFE,  // of channel index, internal module
    TRAINER,       // for 1 s, a trainer replaces stick 1 by value
    BEEP_MODE,     // g_eeGeneral.beepMode
    STATE,         // rtState = value
    SET_CHECKSUM,  // of the calibration, to value
    TRAINER_MODE,      // of the model
    BRIDGE_BYTES,      // value more bytes went to the module bridge
    STOP_UART,         // module index gets no more bytes
    MIXER_PERIOD,      // value in ms instead of 4
    RESTART,           // of timers, sensors, logical switches and functions
    START_MIXER,       // the reference: the mixer can run from this step on
    HOLD_MIXER,        // the reference: until START_MIXER
    SELECT_MODEL,      // the reference: file text, as the menu does it
    STOP_PULSES,       // as a model change does
    BLOCK_TASK,        // task index does not run for the next value ms
    SET_FIELD,         // of the images: field part (TestField), index, value
    SET_BYTE,          // of image index at value to part
    READ,              // the answer contains a TestData
    READ_IMAGES,       // the answer contains the active images
    PATCH,             // the RT has changed image index: part bytes at value
    DISCOVER,          // finds value new sensors, but the first index ones
    NO_SENSORS,        // no sensor is in use
    TEST_STATE,        // state of modules, trainer and timers: test_images.h
    FLASH,             // an erase takes index + value ms, a program operation
                       // part ms
    FLASH_FAULT,       // FlashEmuConfig::Fault index, in part more operations
                       // than now, HANG: value ms
    RESET,             // as from a fault handler
    SLEEP,             // the task that is running sleeps for value ms
    NO_MEMORY,         // value 1: the RT cannot allocate a list of protocols
    AT_POINT,          // the next calls of this step wait until the program is
                       // at this point (Point index) for the time value, from 1
  };
  // Of value, for sensors that get more than one
  enum Part : uint8_t { WHOLE, CELL, LATITUDE, LONGITUDE, YEAR };
  enum Task : uint8_t {
    TASK_MIXER,
    TASK_TIMER,
    TASK_HOUSEKEEPING,
    TASK_LINK
  };
  enum Point : uint8_t {
    POINT_STORE,       // the images are copied to the no-init block, no CRC yet
    POINT_FLASH_END,   // the flash task is ready, housekeeping can't know it
    POINT_BEFORE_OP,   // of the flash
  };
  uint8_t type;
  uint8_t index;
  uint8_t part;
  int32_t value;
  char text[16];
};

// Followed by the bytes that the UART of the link and those of the modules have
// received, and the calls
struct StepIn {
  uint16_t rxLen;
  uint16_t moduleRxLen[STEP_MODULES];
  uint16_t callCount;
  uint8_t uartIdle;                 // the last frame is sent completely
  uint16_t analogs[STEP_ANALOGS];   // 0 to 4095, in the order of the ADC inputs
  uint8_t switches[STEP_SWITCHES];  // SwitchHwPos
  uint32_t keys;                    // as readKeys()
  uint32_t trims;                   // as readTrims()
  uint8_t battery;                  // in 100 mV
};

// USB joystick of the board
struct StepJoystick {
  uint8_t setups;   // number of usbJoystickSetup() calls since the start
  uint8_t changes;  // of them, with a new descriptor
  uint32_t polls;
  uint32_t reports;
  uint8_t extMode;  // of the model; all from here on at the last report
  uint8_t descriptorLen;
  uint8_t reportLen;
  uint8_t descriptor[192];
  uint8_t report[80];
};

struct StepModule {
  uint16_t txLen;
  uint32_t baudrate;  // 0: no UART is open
  uint8_t uarts;      // number of open ones
  uint8_t supply;
  uint8_t bootStrap;
  uint8_t mode;  // of the module
  uint32_t frames;  // for it since the start
};

// Settings that no message carries
struct TestData {
  int16_t limitMin[STEP_CHANNELS];
  int16_t limitMax[STEP_CHANNELS];
  int16_t limitCenter[STEP_CHANNELS];
  int16_t limitOffset[STEP_CHANNELS];
  int16_t failsafe[STEP_CHANNELS];
  int16_t calib[STEP_ANALOGS][3];  // mid, spanNeg, spanPos
  uint16_t chkSum;
  uint8_t bindStatus[STEP_MODULES];  // of a Multi module
  uint8_t functionSwitches;          // state, one bit for each
};

// Followed by the bytes for the UARTs of the link and of the modules, and the
// data that calls have asked for: TestData; the radio image, the model image,
// the rtImageCrc() of both. At the end the sounds.
struct StepOut {
  uint32_t trace;  // steppedTrace()
  uint16_t txLen;
  uint8_t uiLink;
  uint8_t pulses;
  uint8_t startupHold;
  uint8_t vbat;                     // g_vbat100mV
  uint8_t vibrator;                 // it is busy
  uint8_t bridge;                   // open towards the module
  int16_t trim;                     // of stick 1
  int16_t input;                    // calibrated value of stick 1
  int32_t timers[STEP_TIMERS];
  int16_t channels[STEP_CHANNELS];
  uint64_t logicalSwitches;         // one bit for each
  uint32_t sensors[STEP_SENSORS];   // changes with the values of the sensor
  uint16_t soundsLen;               // only the reference has sounds
  uint32_t timerTaskMs;             // last run of the 10 ms timer
  uint8_t inactivity;               // seconds without activity of the user
  uint32_t eventsDropped;           // rtEventsDropped
  uint32_t messagesDropped;         // rtMsgsDropped
  uint8_t patterns[STEP_PATTERNS];  // how often each was played
  StepModule modules[STEP_MODULES];
  uint32_t auxBaudrate;  // of the first serial port, 0: closed
  uint32_t flashOps;     // number of operations since the start or FLASH_FAULT
  StepJoystick joystick;
  uint32_t pointsReached;  // number of AT_POINT calls that were executed
  uint8_t hasData;
  uint8_t hasImages;
  uint8_t resetRequested;  // the program ends after this answer
  uint8_t watchdogReset;   // the same
};

// ---- The memory that survives the end of the program, in two files

// Cause of the start (RtResetCause)
constexpr int STEP_POWER_ON = 1;
constexpr int STEP_WATCHDOG = 2;
constexpr int STEP_SOFTWARE = 4;
constexpr int STEP_PIN = 8;

// Offsets in the no-init block (rtif_rt_store.h)
constexpr int NOINIT_IGNORE = 16;
constexpr int NOINIT_CAUSE = 24;
constexpr int NOINIT_MAGIC = 32;
constexpr int NOINIT_BUILD_ID = 36;
constexpr int NOINIT_BOOT_ID = 44;
constexpr int NOINIT_HDR_CRC = 48;
constexpr int NOINIT_IMAGE = 52;        // seq, crc, modelId, both images
constexpr int NOINIT_MODEL = 64;
constexpr int NOINIT_RADIO = NOINIT_MODEL + STEP_MODEL_SIZE;
constexpr int NOINIT_STATE = (NOINIT_RADIO + STEP_RADIO_SIZE + 3) / 4 * 4;
constexpr int NOINIT_STATE_SIZE = 812;
constexpr int NOINIT_SIZE = NOINIT_STATE + 2 * NOINIT_STATE_SIZE;
// In a state: seq, imageSeq, crc
constexpr int STATE_PULSES_ON = 12;
constexpr int STATE_WRITE_PENDING = 14;
constexpr int STATE_INTERVAL = 16;
constexpr int STATE_OWNED = 18;
constexpr int STATE_TIMER_STATE = 676;

// Slots in the flash: magic, build ID, model ID, seq, len, then:
constexpr int SLOT_BUILD_ID = 4;
constexpr int SLOT_MODEL_ID = 12;
constexpr int SLOT_SEQ = 16;
constexpr int SLOT_LEN = 20;
constexpr int SLOT_CRC = 24;
constexpr int SLOT_SUPERSEDED = 28;
constexpr int SLOT_IMAGE = 32;
constexpr int SLOT_MODEL_SIZE = 6144;
constexpr int SLOT_RADIO_SIZE = 2048;
constexpr int STEP_FLASH_SIZE = 2 * (SLOT_MODEL_SIZE + SLOT_RADIO_SIZE);
constexpr int STEP_INTERVAL_S = 20;  // between two writes
