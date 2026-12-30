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

#include "rtif/rtif_proto.h"

// The UI role: the link to the RT and what the main loop does with it

// Starts the thread of the link. Before the first dialog, because the keys come
// from the RT.
void rtifUiStart();

// Ends the thread and waits for its end
void rtifUiStop();

// Applies all that the RT has sent. Each iteration of each loop that runs the
// GUI has to call it: without it for 5 s, the RT takes the UI for lost.
void rtifUiPoll();

// Around the load of a model. In between, the UI takes over nothing but keys
// and trims, and until the RT has this model, nothing that belongs to a model.
void rtifUiModelUnload();
void rtifUiModelLoaded();

// The positions of the pots have arrived since the load of the model
bool rtifUiKnowsPots();

// Sounds, vibration and popups that the RT has asked for, in the main loop.
// Does nothing for the types that have no meaning here.
void rtifUiEvent(uint8_t type, const uint8_t* payload, uint8_t len);

// Shows a notice at the top of the screen that blocks nothing, nullptr: none.
// The text has to exist as long as the program.
void rtifUiShowBanner(const char* text);

// ---- Requests to the RT, for the functions whose work the RT does. None of
// them waits. The user sees a notice if one fails; it does nothing then. The
// result false says that already the UI could not send it.

// A command with one argument
bool rtifUiRequest(uint8_t cmdId, uint8_t arg);
bool rtifUiFlightReset();
bool rtifUiTimer(uint8_t op, uint8_t idx, int32_t value);
bool rtifUiTelem(uint8_t op, uint8_t idx);
bool rtifUiStickySwitch(uint8_t idx, bool on);
void rtifUiTelemValue(const rtif::CmdTelemValue& cmd);
void rtifUiResetGlobalTimer(uint8_t type);  // GlobalTimerType
// At the end of the program: the RT gives its session time away. Returns this
// time in s, or 0 if it still has it or the answer is missing. Polls the link
// for 200 ms to 2.2 s.
uint16_t rtifUiTakeSession();
void rtifUiSetModuleMode(uint8_t module, uint8_t mode);
void rtifUiDiscoverSensors(bool on);
// Can be called again and again during a step. CalibStep
void rtifUiCalibrate(uint8_t step);

// A Lua function asks this before the calls above, so that a script leaves
// places for the menus. False: do not call them. If the user has to know it, a
// notice is due already.
bool rtifUiLuaMayRequest(uint8_t cmdId);

// True during a load, when the UI resets only its own data
bool rtifUiIsLoading();

// ---- Outputs of the Lua mixer scripts

// The interpreter has removed all scripts
void rtifUiLuaCleared();
// A mixer script has set its outputs
void rtifUiLuaHasRun(uint8_t script);
// Hands the outputs over to the link
void rtifUiLuaOutputs();
// The file of the script has changed: its outputs have another meaning
void rtifUiLuaReplaced(uint8_t script);

// ---- State of the link and of RF, as of the last poll

// The inputs are old. Ends the dialogs of the checks.
bool rtifUiLinkLost();
// False: there are no inputs of the RT, and the user sees a notice
bool rtifUiCheckInputs();
bool rtifUiRfIsOn();

// ---- Telemetry tunnel, activity

// A CRSF frame for the module. False: the buffer of the RT is not free.
bool rtifUiTunnelReady();
bool rtifUiSendTunnel(uint8_t module, const uint8_t* frame, uint8_t len);

// The user has used the touch screen, a key or the rotary encoder. Any thread.
void rtifUiReportActivity();

// Asks the RT for the telemetry frames that a Lua script reads
void rtifUiSubscribeTunnel();

// SwitchHwPos of a switch or flex switch on the RT
uint8_t rtifUiSwitchPosition(uint8_t idx);
