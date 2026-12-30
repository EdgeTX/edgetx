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

#include <stdint.h>

#include "hal/serial_port.h"
#include "rtif/rtif_proto.h"

// Replacements of the RT role for shared code that needs the UI side, and
// the RT state that shared code sets. Some of them are still empty.

enum RtifTarget {
  RTIF_TARGET_RADIO = 0,
  RTIF_TARGET_MODEL = 1,
};

extern volatile uint8_t rtState;  // SUMMARY_NO_RADIO, SUMMARY_NO_MODEL
extern uint8_t menuCalibrationState;
extern volatile bool rtFlightResetPending;
// StartupHold: with pulses off the reasons that keep them off, else a report
extern volatile uint8_t startupHold;
extern volatile bool uiLink;             // the UI is connected
// Play functions and vibration wait: the UI was never connected, or it loads its
// permanent Lua scripts
bool rtifUiStarting();
extern volatile uint32_t lastTelemRxMs;
extern volatile uint32_t rtMixerCount;   // of the periods with pulses
extern volatile uint32_t rtTimerTaskMs;  // last run of the 10 ms timer

// The target provides the serial port of the link and a value that differs
// between radios and, as far as possible, between starts. hal.h has
// RTIF_BOARD_ID and RTIF_LINK_BAUDRATE.
extern const etx_serial_port_t rtifLinkPort;
uint32_t boardLinkSeed();
// The target can have this function, for measurements: a heartbeat has arrived
void boardUiHeartbeat(uint32_t loopCounter);

// The target plays a pattern once and returns at once. hal.h has the keys that
// skip a startup hold (RTIF_SKIP_KEYS) or confirm a request
// (RTIF_CONFIRM_KEYS), each as a mask of readKeys().
enum RtPattern {
  PATTERN_HOLD_THROTTLE = 1,
  PATTERN_HOLD_SWITCHES = 2,
  PATTERN_HOLD_POTS = 3,
  PATTERN_NO_RADIO = 5,
  PATTERN_NO_MODEL = 6,
  PATTERN_NOT_CALIBRATED = 7,
  PATTERN_CONFIRM_UPDATE = 8,
  PATTERN_CONFIRM_REBOOT = 9,
  PATTERN_CONFIRM_PASSTHROUGH = 10,
  PATTERN_CONFIRM_BRIDGE = 11,  // or boot mode
  PATTERN_ALARM = 14,
  PATTERN_MODULE_OPEN = 16,
};
void boardPattern(uint8_t pattern);

// hal.h can also have RTIF_PASSTHRU_BAUDS, a list of the baud rates for the
// passthrough port, and RTIF_MODULE_BRIDGE: the target has a bridge between a
// module and the UI. The first function opens it towards the module, the second
// one counts its bytes in this direction.
void boardModuleBridge(bool on);
uint32_t boardModuleBridgeBytes();

// Starts the link task
void rtifLinkStart();
// Sessions that have ended since the start
uint32_t rtifLinkResets();
// Resets the RT after the messages to the UI and a running write of the flash.
// For housekeeping and the link task. A repeated call changes nothing.
void rtifReboot();
// Only for the housekeeping task, every 10 ms: the UI and its commands
void rtHousekeeping();

// Restores the images and values
void rtStorageLoad();
// After a reset with RF on: the pulses start again at once
bool rtContinues();
// For the board: the states of its RF pins, which survive a reset
void rtSetRfPins(uint32_t pins);
// After a flight reset: reports the startup warnings if the pulses are on
void rtStartupEvaluate();
// The throttle is in the position of its warning, or there is nothing to check
bool rtThrottleOk();
// Only for housekeeping: releases holds; starts the pulses if nothing prevents
// it, or ends the report
void rtStartupAck(uint8_t holds);
void rtEvalStartup();
// Only for housekeeping: the checks begin again, for a new model. If the pulses
// were on before, only a hold can prevent their start.
void rtStartupBegin(bool pulsesWereOn);
// The supply of all modules has been off for the minimum time
bool rtSupplyDischarged();
// Only for housekeeping: the pulses are off while the model changes
extern bool rtModelSwitching;

// Modules that housekeeping will restart, one bit for each. The mixer leaves
// them alone until then.
extern volatile uint8_t rtRestartPending;
// The same for a module whose port or boot mode is open or opening
extern volatile uint8_t rtTakenModules;
extern volatile uint32_t rtSupplyOffMs;  // when that ended

// Resets the watchdog only if the 10 ms timer and housekeeping (perMain())
// both ran recently. Called by the mixer while it runs, else by housekeeping.
void rtWatchdogFeed();
// Only for the housekeeping task: marks it as running
void rtHousekeepingAlive();

// The UI gets the events and can show and play them
bool rtifUiInformed();

// Sends an event to the UI. It is dropped and counted if the link is not up,
// too many events are waiting or len is more than 12. Any task may call this
// and the next two.
void rtifEvent(uint8_t type, const void * payload, uint8_t len);
extern volatile uint32_t rtEventsDropped;
// Messages of the UI with bad contents that the decoder does not check
extern volatile uint32_t rtMsgsDropped;
// Kept until the UI is connected and it is sent. Always true.
bool rtifPopup(RtifPopupMsgId msgId);
// The UI shows the trim values for a moment
void rtifTrimMoved(uint8_t idx);

void rtifPatch(RtifTarget target, const void * ptr, uint16_t size);
// A Crossfire frame of the module, without address and CRC. always: also
// without a subscription, for a packet of a Multi module
void rtifTunnelRx(uint8_t module, const uint8_t * data, int length,
                  bool always = false);
// For the driver of a Multi module: writes the additional bytes of the UI for
// the next frame, at most 8, and returns their number
uint8_t rtifMultiBytes(uint8_t module, uint8_t * to);
// Vibration by a special function: here, or in the UI if it has the vibrator
void rtifHaptic(uint8_t event);

// Outputs of the Lua mixer scripts for the mixer. They have a defined value
// also if the UI does not send them.
int16_t rtifLuaOut(uint8_t script, uint8_t output);
// It has an error or no file: the mixer lines that use it are off
bool rtifLuaScriptNotOk(uint8_t script);

#if defined(SIMU)
[[noreturn]] void NVIC_SystemReset();  // the test program ends its process
#endif

void runFatalErrorScreen(const char * message);
