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

// Between the files of the RT that handle the messages of the UI. Other code
// uses rtif_rt.h.

#include "myeeprom.h"
#include "rtif/rtif_link.h"

// Number of link resets, written by the link task
extern volatile uint8_t rtifSession;

// ---- Commands wait for housekeeping, their results for the link task. These
// functions are only for the link task.

// False: no room, the command counts as not received
bool rtifQueueCmd(const void* cmd, uint8_t len);
// One of them waits for housekeeping
bool rtifCmdsPending();
// The next result, false: none. Drops the results of other sessions.
bool rtifTakeResult(rtif::CmdResult& result);
// Sends the messages about a request that needs the keys, as far as there is
// room. True: nothing is left.
bool rtifSendConfirm(rtif::Link& link);
bool rtifConfirmPending();

// ---- Reboot: rtifReboot() sets the first one. The link task then takes no more
// messages and sets the second one when the UI has the result.
extern volatile bool rtifRebooting;
extern volatile bool rtifRebootReady;

// ---- Passthrough port, boot mode and bridge of a module, in rtif_rt_port.cpp.
// One or two of them are open at a time, op is OP_*. For housekeeping:

#define RTIF_RESULT_LATER ((rtif::Status)0xFF)

// Whether the target has it. port and baud only for OP_PASSTHROUGH.
rtif::Status rtifPortCheck(uint8_t op, uint8_t port, uint32_t baud);
// What is open does not allow to open op as well
bool rtifPortBusy(uint8_t op, uint8_t port);
// True: it is open. False: the module is off, call rtifPortOpen() until it does
// not return RTIF_RESULT_LATER, or rtifPortEnd(). If op is not OP_PASSTHROUGH,
// open is all 0.
bool rtifPortBegin(uint8_t op, const rtif::PassthruOpen& open, uint8_t session);
rtif::Status rtifPortOpen();
// Ends all of them, also while they open
void rtifPortEnd();
bool rtifPortUses(uint8_t op);  // open or opening
void rtifPortEval(bool confirming);

// For the link task. False: no room.
bool rtifPortWrite(const void* data, uint8_t len);
void rtifPortClose();
void rtifPortPoll(rtif::Link& link, bool fifoEmpty);

// Only for housekeeping: closes the port if it is on this module
void rtifCloseModule(uint8_t module);

// ---- Images from the UI, in rtif_rt_sync.cpp. For the link task.

// At most max requests in a second, max <= 5
struct RateLimit {
  uint8_t max;
  uint8_t count;
  uint8_t next;
  uint32_t ms[5];  // of the last ones
  bool exceeded();  // counts the request if not
};

// SYNC_*. False: the message counts as not received.
bool rtifSyncMessage(const rtif::Link& link, const rtif::Msg& m);
// An image waits for housekeeping, or its answer for a place in the queue.
// Until then every reliable message counts as not received.
bool rtifCommitPending();
void rtifSyncLink(bool up);
// Sends the answer to a commit, and STATE_SUMMARY at the start of a session
void rtifSyncPoll(rtif::Link& link);

// For housekeeping
void rtifEvalSync();
extern uint32_t rtifActiveModelId;  // changes while the scheduler is suspended
// Called after each change of an image. Any task may do it.
void rtConfigChanged();
// After the load of a model
void rtModelActivate();
void rtRestorePersistentSensors();
// No special function pushes a function switch
void rtClearPushes(CustomFunctionData* functions);

// ---- Changes of the RT in the images, in rtif_rt_patch.cpp

extern volatile uint16_t rtifPatchSeq;  // number of changes
extern uint16_t rtifPatchSeqSent;       // after which the UI has all of them
// The UI has pushed an image of this kind. The scheduler is suspended.
void rtifDeletePatches(uint8_t target);
// For the link task: begins to send the list if it has changed, or again
void rtifStartPatches(bool again);
// Sends the next message. True: nothing is left.
bool rtifSendPatches(rtif::Link& link);
void rtifEndPatches();
// While a calibration runs, a new radio image contains the one to go back to.
// The active one stays. The scheduler is suspended.
void rtifMergeCalib(RadioCoreData& to);
// While a calibration runs, the copy gets the one to go back to
void rtifStoredCalib(RadioCoreData& copy);

// ---- Owned values, in rtif_rt_owned.cpp

// The active model is a new one, or it was restored with these bits for
// rtNewer. Before the link task starts, or with the scheduler suspended.
void rtifOwnedReset(const uint32_t* rtNewer);
// The present values and their bits. The scheduler is suspended.
void rtifOwnedSave(uint16_t* values, uint32_t* rtNewer);
// For the link task:
bool rtifOwnedWrite(const rtif::Msg& m);  // false: counts as not received
void rtifOwnedDump();                     // the UI has asked for all values
void rtifOwnedPoll(rtif::Link& link);
void rtifOwnedLinkDown();
void rtifOwnedSent(const rtif::Msg& m, uint8_t seq);
void rtifOwnedAcked(uint8_t ack);  // after each received frame
void rtifOwnedHeartbeat(uint32_t uiLoopCounter);

// ---- Telemetry tunnel, in rtif_rt_tunnel.cpp. For the link task.

void rtifTunnelTx(const uint8_t* payload, uint8_t len);
// Also while the UI cannot send yet: the last one only waits for a frame of the
// module, and the UI would hold the next one until the following ST_SLOW
bool rtifTunnelCredit();
// For housekeeping, with the mixer locked: drops what waits for a module
void rtifTunnelClear();
void rtifTunnelSubscribe(bool on);
// Builds the next frame of a module and returns its length, 0 = none
size_t rtifTunnelMessage(rtif::Link& link, uint8_t* msg);

// ---- Outputs of the Lua mixer scripts, in rtif_rt_lua.cpp

// For the link task: a new table, the decoder has checked it
void rtifLuaTable(const uint8_t* payload);
// The active model is a new one
void rtifLuaClear();
// The last table. The scheduler is suspended.
void rtifLuaSave(int16_t (&out)[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS],
                 uint8_t (&state)[MAX_SCRIPTS]);
// Before the link task starts. The outputs use their fallback until the next
// table.
void rtifLuaRestore(const int16_t (&out)[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS],
                    const uint8_t (&state)[MAX_SCRIPTS]);
// A table has arrived since the activation of the model, and each script in the
// last one has run or cannot run
bool rtifLuaHasRun();

// ---- Start of the pulses, in rtif_rt.cpp. For housekeeping.

// The command of the UI waits until rtEvalStart() can start the pulses
rtif::Status rtStartRf(const rtif::CmdStartRf& cmd, uint8_t session);
void rtDropStart();
void rtEvalStart();

// Keys that ST_INPUTS reports as released
extern volatile uint32_t rtifMaskedKeys;

// Housekeeping is in restartModule(): the link task takes no reliable message
extern volatile bool rtifRestartingModule;

// Only for housekeeping: evaluates whether the UI is alive, sets uiLink
void rtifEvalUi();

// Only for the link task: builds the state message that has been due for the
// longest time and returns its length, 0 = none
size_t rtifStateMessage(rtif::Link& link, uint8_t subscribed, uint8_t* msg,
                        uint32_t nowMs);
