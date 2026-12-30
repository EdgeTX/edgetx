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

// Messages of the RT/UI wire protocol. This file is the authoritative table
// of the byte layouts. All payloads are packed and little-endian.
//
// Header: b0 = channel << 6 | ackValid (bits 1-5 are 0), b1 = sequence number
// (channel 2, else 0), b2 = last reliable sequence number received in order, b3
// = type. ackValid is set while the sender is up; b2 counts only with it.
//
// Messages marked "frozen" are the same in every build, so that two different
// builds can still identify and update each other. All others may change.

#include <stddef.h>
#include <stdint.h>

// One id per popup site in core code. Outside of the namespace, because shared
// code uses the names.
enum RtifPopupMsgId {
  RTIF_POPUP_BIND_OK,
  RTIF_POPUP_REGISTER_OK,
  RTIF_POPUP_MODULE_INFO_UPGRADE,
  RTIF_POPUP_MODULE_AUTH_FAILURE,
  RTIF_POPUP_MODULE_AUTH_UPGRADE,
  RTIF_POPUP_ANTENNA,
  RTIF_POPUP_TELEMETRY_FULL,
  RTIF_POPUP_MULTI_NO_FAILSAFE,
  RTIF_POPUP_COUNT
};

namespace rtif
{

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,
              "payloads are read in place");

enum Role : uint8_t { UI = 1, RT = 2, RT_BOOT = 3 };

enum Channel : uint8_t {
  CH_LINK = 0,
  CH_STATE = 1,  // unreliable, the latest message wins
  CH_REL = 2,    // reliable and in order
};

enum MsgType : uint8_t {
  MSG_HELLO = 0x01,
  MSG_ACK = 0x02,
  MSG_PING = 0x03,
  MSG_PONG = 0x04,
  MSG_STATE_MIN = 0x05,
  MSG_STATE_SUMMARY = 0x06,
  MSG_ST_FAST = 0x10,
  MSG_ST_INPUTS = 0x11,
  MSG_ST_TIMERS = 0x12,
  MSG_ST_TELEM = 0x13,
  MSG_ST_SLOW = 0x14,
  MSG_ST_SUB = 0x15,
  MSG_TUN_TELEM_RX = 0x16,
  MSG_LUAMIX_OUT = 0x30,
  MSG_UI_HEARTBEAT = 0x31,
  MSG_UI_ACTIVITY = 0x32,
  MSG_EV_AUDIO = 0x40,
  MSG_EV_PLAY = 0x41,
  MSG_EV_HAPTIC = 0x42,
  MSG_EV_DISPLAY = 0x43,
  MSG_EV_CONFIRM_REQ = 0x44,
  MSG_EV_CONFIRM_DONE = 0x45,
  MSG_EV_POPUP = 0x46,
  MSG_EV_OWNED = 0x47,
  MSG_EV_CONFIG_PATCH = 0x48,
  MSG_EV_SENSOR_CREATED = 0x49,
  MSG_EV_MODULE = 0x4A,
  MSG_EV_MULTI_LIST = 0x4B,
  MSG_CMD = 0x60,
  MSG_CMD_RESULT = 0x61,
  MSG_OWNED_WRITE = 0x62,
  MSG_OWNED_DUMP_REQ = 0x63,
  MSG_OWNED_DUMP = 0x64,
  MSG_SYNC_BEGIN = 0x90,
  MSG_SYNC_DATA = 0x91,
  MSG_SYNC_COMMIT = 0x92,
  MSG_SYNC_ACK = 0x93,
  MSG_TUN_TELEM_TX = 0xB0,
  MSG_PASSTHRU_OPEN = 0xB1,
  MSG_PASSTHRU_DATA = 0xB2,
  MSG_PASSTHRU_CLOSE = 0xB3,
  MSG_FW_BEGIN = 0xC0,
  MSG_FW_DATA = 0xC1,
  MSG_FW_END = 0xC2,
  MSG_FW_STATUS = 0xC3,
};

// ---- Frozen values ----

enum UiState : uint8_t { UI_STARTING = 0, UI_RUNNING = 1 };

// Why the loader runs. A later loader may send other values; treat them like a
// loader that only the user can leave or update.
enum BootEntry : uint8_t {
  ENTRY_APP = 0,  // role RT, the others are for RT_BOOT
  ENTRY_UPDATE_CMD = 1,
  ENTRY_IMAGE_BAD = 2,
  ENTRY_GUARD = 3,
  ENTRY_COMBO = 4,
};

// Only these two commands are frozen
enum CmdId : uint8_t {
  CMD_REBOOT = 0x01,
  CMD_CONFIRM_CANCEL = 0x02,

  CMD_TIMER = 0x10,
  CMD_FLIGHT_RESET = 0x11,
  CMD_RESET_GLOBAL_TIMER = 0x12,
  CMD_TELEM = 0x13,
  CMD_DISCOVER_SENSORS = 0x14,
  CMD_TELEM_VALUE = 0x15,
  CMD_STICKY_LS = 0x16,
  CMD_STARTUP_ACK = 0x17,
  CMD_SET_MODULE_MODE = 0x18,
  CMD_TRIM_OP = 0x19,
  CMD_PREFLIGHT_CAPTURE = 0x1A,
  CMD_FAILSAFE_CAPTURE = 0x1B,
  CMD_RESTART_MODULE = 0x1C,
  CMD_CALIB = 0x1D,
  CMD_BRIDGE = 0x1E,
  CMD_MODULE_BOOT = 0x1F,
  CMD_SUBSCRIBE = 0x20,
};

enum RebootTarget : uint8_t { REBOOT_NORMAL = 0, REBOOT_LOADER = 1 };

enum ConfirmOp : uint8_t {
  OP_UPDATE = 1,
  OP_REBOOT = 2,
  OP_PASSTHROUGH = 3,
  OP_BRIDGE = 4,
  OP_MODULE_BOOT = 5,
};

// Status of CMD_RESULT and result of EV_CONFIRM_DONE
enum Status : uint8_t {
  STATUS_OK = 0,
  STATUS_EINVAL = 1,
  STATUS_EBUSY = 2,
  STATUS_PRECONDITION = 3,
  STATUS_CANCELLED = 4,
  STATUS_UNSUPPORTED = 5,
};

enum OwnedField : uint8_t {
  OWNED_TRIM = 1,
  OWNED_GVAR = 2,
  OWNED_LS_STATE = 3,
  OWNED_FAILSAFE = 4,
};
// Set in OwnedValue::field of an OWNED_DUMP only
constexpr uint8_t OWNED_RT_NEWER = 0x80;

enum FwCode : uint8_t {
  FW_OK = 0,
  FW_BUSY = 1,
  FW_BOUNDS = 2,
  FW_CRC = 3,
  FW_VERIFY = 4,
  FW_BOARD = 5,
  FW_NEED_PRESS = 6,
  FW_USE_LOADER = 7,
};

// ---- Limits ----

// The largest counts of a split radio
constexpr uint8_t PROTO_MAX_INPUTS = 20;  // stick axes and pots
constexpr uint8_t PROTO_CHANNELS = 32;
constexpr uint8_t PROTO_FLIGHT_MODES = 9;
constexpr uint8_t PROTO_LOGICAL_SWITCHES = 64;
constexpr uint8_t PROTO_SENSORS = 99;
constexpr uint8_t PROTO_TRIMS = 8;
constexpr uint8_t PROTO_GVARS = 15;
constexpr uint8_t PROTO_CELLS = 8;         // of one sensor
constexpr uint8_t PROTO_SENSOR_TEXT = 16;  // characters
constexpr uint8_t PROTO_SCRIPTS = 9;
constexpr uint8_t PROTO_SCRIPT_OUTPUTS = 6;
constexpr uint8_t PROTO_TUNNEL_RX = 128;  // bytes of TUN_TELEM_RX
constexpr uint8_t PROTO_TUNNEL_TX = 64;   // bytes of TUN_TELEM_TX
constexpr uint8_t PROTO_MULTI_TX = 8;     // the same for a Multi module
constexpr uint8_t PROTO_MULTI_LIST = 126;  // bytes of EV_MULTI_LIST
constexpr uint8_t PROTO_MULTI_LIST_END = 0xFF;
constexpr uint8_t PROTO_SYNC_DATA = 224;  // bytes of SYNC_DATA
constexpr uint8_t PROTO_MODULES = 2;
constexpr uint8_t PROTO_TIMERS = 3;
constexpr uint8_t PROTO_MODULE_NAME = 16;   // with the final 0
constexpr uint8_t PROTO_FILE_NAME = 8;      // of a special function
constexpr uint8_t PROTO_AUDIO_EVENTS = 57;  // AU_SPECIAL_SOUND_LAST

// Owned values. A GVar above 1024 refers to the value of another flight mode.
constexpr int16_t PROTO_GVAR_MIN = -1024;
constexpr int16_t PROTO_GVAR_MAX = 1024 + PROTO_FLIGHT_MODES - 1;
constexpr uint8_t PROTO_LAST_TRIM_MODE = 18;  // TRIM_MODE_3POS
constexpr uint8_t PROTO_TRIM_MODE_NONE = 31;

// Categories of playModelEvent() for flight modes, switches and logical
// switches
constexpr uint8_t PROTO_FIRST_EVENT_CATEGORY = 2;
constexpr uint8_t PROTO_LAST_EVENT_CATEGORY = 4;

// Last values of the enums ChannelsProtocols and ModuleSettingsMode. A new
// value at the end of one of them must also change the constant.
constexpr uint8_t PROTO_LAST_CHANNELS_PROTOCOL = 12;
constexpr uint8_t PROTO_LAST_MODULE_MODE = 10;

// Values of trainerStatus: not connected, connected, disconnected, connected
// again. The enum is local to trainer.cpp and has no name: change both.
constexpr uint8_t PROTO_LAST_TRAINER_STATE = 3;

// Values of ST_SUB
constexpr uint8_t PROTO_SUB_ANAS = 32;
constexpr uint8_t PROTO_SUB_EX_CHANS = 32;
constexpr uint8_t PROTO_SUB_TRAINER = 16;

// ---- Other values ----

enum ImageTarget : uint8_t { TARGET_RADIO = 0, TARGET_MODEL = 1 };

enum SyncResult : uint8_t {
  SYNC_OK = 0,
  SYNC_STALE = 1,
  SYNC_CRC = 2,
  SYNC_INVALID = 3,
};

// Selects the tail of a TelemItem
enum TelemKind : uint8_t {
  TELEM_NONE = 0,
  TELEM_CELLS = 1,  // n u8 (<= 8), n * u16 (bits 0-14 value, bit 15 received)
  TELEM_GPS = 2,    // latitude i32, longitude i32
  TELEM_DATETIME = 3,  // year u16, month, day, hour, min, sec u8
  TELEM_TEXT = 4,      // len u8 (<= 16), len characters
};
constexpr uint8_t TELEM_GPS_SIZE = 8;
constexpr uint8_t TELEM_DATETIME_SIZE = 7;

enum FastFlag : uint8_t {
  FAST_PULSES = 1 << 0,
  FAST_TELEM_STREAMING = 1 << 1,
  FAST_NO_MODEL = 1 << 2,
  FAST_CONFIRM_PENDING = 1 << 3,
};

enum StartupHold : uint8_t {
  HOLD_THROTTLE = 1 << 0,
  HOLD_SWITCHES = 1 << 1,
  HOLD_POTS = 1 << 2,
  HOLD_LUA = 1 << 3,  // a script that controls the throttle does not run
};

enum Subscription : uint8_t {
  SUB_ANAS = 1 << 0,
  SUB_EX_CHANS = 1 << 1,
  SUB_TRAINER = 1 << 2,
  SUB_TUN_TELEM_RX = 1 << 3,  // only in CMD_SUBSCRIBE
};

// Selects the body of EV_PLAY
enum PlayKind : uint8_t {
  PLAY_FILE = 0,
  PLAY_VALUE = 1,
  PLAY_DURATION = 2,
  PLAY_MODEL_EVENT = 3,
  PLAY_TRIM = 4,
  PLAY_COUNTDOWN = 5,
};

enum TimerOp : uint8_t { TIMER_OP_RESET = 0, TIMER_OP_SET = 1 };

// In EdgeTX these exist only as strings in luaResetGlobalTimer()
enum GlobalTimerType : uint8_t {
  GLOBAL_TIMER_TOTAL = 0,
  GLOBAL_TIMER_ALL = 1,
  GLOBAL_TIMER_SESSION = 2,
  GLOBAL_TIMER_THROTTLE = 3,
  GLOBAL_TIMER_THROTTLE_PCT = 4,
};

enum TelemOp : uint8_t { TELEM_OP_RESET_ALL = 0, TELEM_OP_CLEAR = 1 };

enum TrimOp : uint8_t {
  TRIM_OP_TRIMS_TO_OFFSET = 0,
  TRIM_OP_MOVE_TRIMS = 1,
  TRIM_OP_STICKS_TO_OFFSET = 2,
  TRIM_OP_MIN_MAX_TO_OUTPUTS = 3,
};

enum CalibStep : uint8_t {
  CALIB_STEP_START = 0,
  CALIB_STEP_MIDPOINT = 1,
  CALIB_STEP_MOVE_STICKS = 2,
  CALIB_STEP_STORE = 3,
};

enum SummaryFlag : uint8_t {
  SUMMARY_NO_RADIO = 1 << 0,
  SUMMARY_NO_MODEL = 1 << 1,
  SUMMARY_FLASH_RADIO = 1 << 2,
  SUMMARY_FLASH_MODEL = 1 << 3,
};

// ---- Payloads. Messages without a struct have no payload. ----

#pragma pack(push, 1)

// Frozen

// The UI sends only the first HELLO_UI_LEN bytes
struct Hello {
  uint8_t role;
  uint8_t buildId[8];
  uint8_t debugBuild;
  uint32_t bootId;      // never 0. The low byte counts sessions
  uint32_t peerBootId;  // last one seen, 0: none
  uint16_t boardId;
  uint8_t resetCause;
  uint8_t imageValid;
  uint8_t entry;  // BootEntry
};
static_assert(sizeof(Hello) == 23, "Hello");
constexpr uint8_t HELLO_UI_LEN = offsetof(Hello, boardId);
static_assert(HELLO_UI_LEN == 18, "HELLO of the UI");

struct StateMin {
  uint8_t rfActive;
  uint8_t telemQuiet;
  uint8_t throttleOk;
  uint8_t vbatOk;
  uint8_t usbPower;
};
static_assert(sizeof(StateMin) == 5, "StateMin");
// No other check would find a change of the order
static_assert(offsetof(StateMin, telemQuiet) == 1, "StateMin");
static_assert(offsetof(StateMin, throttleOk) == 2, "StateMin");
static_assert(offsetof(StateMin, vbatOk) == 3, "StateMin");
static_assert(offsetof(StateMin, usbPower) == 4, "StateMin");

struct UiHeartbeat {
  uint8_t uiState;
  uint8_t luaState;  // bit 0 running, bit 1 reloading
  uint32_t uiLoopCounter;
};
static_assert(sizeof(UiHeartbeat) == 6, "UiHeartbeat");

struct EvConfirmReq {
  uint8_t op;
  uint8_t timeoutS;
};
static_assert(sizeof(EvConfirmReq) == 2, "EvConfirmReq");

struct EvConfirmDone {
  uint8_t op;
  uint8_t result;
};
static_assert(sizeof(EvConfirmDone) == 2, "EvConfirmDone");

// Followed by the arguments
struct Cmd {
  uint8_t cmdId;
  uint8_t token;
};
static_assert(sizeof(Cmd) == 2, "Cmd");

struct CmdReboot {
  uint8_t cmdId;
  uint8_t token;
  uint8_t target;
};
static_assert(sizeof(CmdReboot) == 3, "CmdReboot");

struct CmdResult {
  uint8_t token;
  uint8_t status;
};
static_assert(sizeof(CmdResult) == 2, "CmdResult");

struct OwnedValue {
  uint8_t field;
  uint8_t idx;
  int32_t value;
};
static_assert(sizeof(OwnedValue) == 6, "OwnedValue");

// Followed by n (<= 38) * OwnedValue
struct OwnedDump {
  uint32_t modelId;
  uint8_t part;
  uint8_t last;
  uint8_t n;
};
static_assert(sizeof(OwnedDump) == 7, "OwnedDump");

struct FwBegin {
  uint32_t size;
  uint32_t crc32;
};
static_assert(sizeof(FwBegin) == 8, "FwBegin");

// Followed by 1 to 224 bytes
struct FwData {
  uint32_t offset;
};
static_assert(sizeof(FwData) == 4, "FwData");

struct FwStatus {
  uint8_t code;
};
static_assert(sizeof(FwStatus) == 1, "FwStatus");

// Not frozen

// The commands with one argument: FLIGHT_RESET (check), RESET_GLOBAL_TIMER
// (GlobalTimerType), DISCOVER_SENSORS (on), STARTUP_ACK (HOLD_SWITCHES,
// HOLD_POTS), FAILSAFE_CAPTURE (module), RESTART_MODULE (module), CALIB
// (CalibStep), BRIDGE (on), MODULE_BOOT (on), SUBSCRIBE (Subscription).
// PREFLIGHT_CAPTURE has none. The others have a struct each. A field that an
// operation does not use must be valid too; the sender sets it to 0.
struct CmdOneArg {
  uint8_t cmdId;
  uint8_t token;
  uint8_t arg;
};
static_assert(sizeof(CmdOneArg) == 3, "CmdOneArg");

struct CmdTimer {
  uint8_t cmdId;
  uint8_t token;
  uint8_t op;  // TimerOp
  uint8_t idx;
  int32_t value;
};
static_assert(sizeof(CmdTimer) == 8, "CmdTimer");

struct CmdTelem {
  uint8_t cmdId;
  uint8_t token;
  uint8_t op;  // TelemOp
  uint8_t idx;
};
static_assert(sizeof(CmdTelem) == 4, "CmdTelem");

struct CmdTelemValue {
  uint8_t cmdId;
  uint8_t token;
  uint8_t idx;
  uint16_t id;
  uint8_t subId;
  uint8_t instance;
  int32_t value;
  uint8_t unit;
  uint8_t prec;
};
static_assert(sizeof(CmdTelemValue) == 13, "CmdTelemValue");

struct CmdStickyLs {
  uint8_t cmdId;
  uint8_t token;
  uint8_t idx;
  uint8_t on;
};
static_assert(sizeof(CmdStickyLs) == 4, "CmdStickyLs");

struct CmdSetModuleMode {
  uint8_t cmdId;
  uint8_t token;
  uint8_t module;
  uint8_t mode;  // ModuleSettingsMode
};
static_assert(sizeof(CmdSetModuleMode) == 4, "CmdSetModuleMode");

struct CmdTrimOp {
  uint8_t cmdId;
  uint8_t token;
  uint8_t op;  // TrimOp
  uint8_t ch;
};
static_assert(sizeof(CmdTrimOp) == 4, "CmdTrimOp");

struct Ping {  // also PONG, which returns t
  uint32_t t;
};
static_assert(sizeof(Ping) == 4, "Ping");

struct StateSummary {
  uint32_t modelId;
  uint32_t imageCrc;
  uint32_t radioCrc;
  uint16_t patchSeq;
  uint8_t startupHold;  // StartupHold
  uint8_t flags;        // SummaryFlag
};
static_assert(sizeof(StateSummary) == 16, "StateSummary");

struct StFast {
  uint8_t flags;        // FastFlag
  uint8_t startupHold;  // StartupHold
  uint8_t flightMode;
  uint8_t rssi;
  uint8_t cfsState;              // 1 bit per function switch
  uint64_t lsStates;             // 1 bit per logical switch
  uint32_t functions[2];         // activeFunctions: model, global
  uint64_t functionSwitches[2];  // activeSwitches: model, global
  int16_t channels[PROTO_CHANNELS];
};
static_assert(sizeof(StFast) == 101, "StFast");

// ST_INPUTS: n u8 (<= PROTO_MAX_INPUTS), n * InputValue in the order of the ADC
// inputs, StInputsTail
struct InputValue {
  uint16_t raw;        // 0 to 4095, before calibration and inversion
  int16_t calibrated;  // -1024 to 1024, a trainer can exceed it
};
static_assert(sizeof(InputValue) == 4, "InputValue");

struct StInputsTail {
  uint64_t switches;  // 2 bits per switch: 0 up, 1 mid, 2 down
  uint32_t keys;      // bits of readKeys()
  uint32_t trims;     // bits of readTrims()
};
static_assert(sizeof(StInputsTail) == 16, "StInputsTail");

struct TimerState {
  int32_t value;
  uint8_t state;
};
static_assert(sizeof(TimerState) == 5, "TimerState");

struct StTimers {
  TimerState timers[3];
  uint32_t sessionTimer;
  uint32_t timeCumThr;
  uint32_t timeCum16ThrP;
  uint8_t flashLoaded;
};
static_assert(sizeof(StTimers) == 28, "StTimers");

struct ModuleStatus {
  uint8_t protocol;  // ChannelsProtocols
  uint8_t mode;      // ModuleSettingsMode
  uint8_t isELRS;
  uint8_t major;
  uint8_t minor;
  uint8_t revision;
  char name[PROTO_MODULE_NAME];  // the last byte is 0
};
static_assert(sizeof(ModuleStatus) == 22, "ModuleStatus");

struct StSlow {
  uint8_t vbat;  // in 100 mV
  ModuleStatus modules[PROTO_MODULES];
  uint8_t allowNewSensors;
  uint8_t trainerState;
  uint8_t telemCredit;
  uint8_t flashErr;
};
static_assert(sizeof(StSlow) == 49, "StSlow");

// Followed, for each bit set in mask, by the i16 values of that group
struct StSub {
  uint8_t mask;  // SUB_ANAS, SUB_EX_CHANS, SUB_TRAINER
};
static_assert(sizeof(StSub) == 1, "StSub");

// ST_TELEM is one or more items, each followed by a tail that kind selects
struct TelemItem {
  uint8_t idx;  // 0 to 98
  uint8_t kind;
  int8_t timeout;
  int32_t value;
  int32_t min;
  int32_t max;
};
static_assert(sizeof(TelemItem) == 15, "TelemItem");

// Followed by 1 to PROTO_TUNNEL_RX or 1 to PROTO_TUNNEL_TX bytes
struct TunTelem {
  uint8_t module;
};
static_assert(sizeof(TunTelem) == 1, "TunTelem");

// Followed, for each bit set in mask, by a LuamixScript
struct LuamixOut {
  uint16_t mask;  // bits 0 to 8
};
static_assert(sizeof(LuamixOut) == 2, "LuamixOut");

// State of a script. Every other value: it has no file or an error.
constexpr uint8_t LUAMIX_OK = 0;
constexpr uint8_t LUAMIX_NOT_RUN = 255;  // the script has not run yet

// Followed by n (<= 6) * i16
struct LuamixScript {
  uint8_t state;
  uint8_t n;
};
static_assert(sizeof(LuamixScript) == 2, "LuamixScript");

struct EvAudio {
  uint8_t event;  // AUDIO_SOUNDS
};
static_assert(sizeof(EvAudio) == 1, "EvAudio");

// EV_PLAY is one of the next six structs; kind selects it

struct EvPlayFile {  // followed by 1 to 8 characters, the name of the file
  uint8_t kind;
  uint8_t playId;
  uint8_t background;
};
static_assert(sizeof(EvPlayFile) == 3, "EvPlayFile");

struct EvPlayValue {
  uint8_t kind;
  uint8_t playId;
  int16_t source;  // MIXSRC_*
  int32_t value;
};
static_assert(sizeof(EvPlayValue) == 8, "EvPlayValue");

struct EvPlayDuration {
  uint8_t kind;
  int32_t seconds;
};
static_assert(sizeof(EvPlayDuration) == 5, "EvPlayDuration");

struct EvPlayModelEvent {
  uint8_t kind;
  uint8_t category;
  uint8_t index;
  uint8_t on;
};
static_assert(sizeof(EvPlayModelEvent) == 4, "EvPlayModelEvent");

struct EvPlayTrim {
  uint8_t kind;
  int16_t value;
};
static_assert(sizeof(EvPlayTrim) == 3, "EvPlayTrim");

struct EvPlayCountdown {
  uint8_t kind;
  uint8_t timer;
  int32_t value;
};
static_assert(sizeof(EvPlayCountdown) == 6, "EvPlayCountdown");

struct EvHaptic {
  uint8_t event;  // argument of hapticQueue::event()
};
static_assert(sizeof(EvHaptic) == 1, "EvHaptic");

struct EvDisplay {
  uint8_t trims;  // 1 bit for each trim that has moved
};
static_assert(sizeof(EvDisplay) == 1, "EvDisplay");

struct EvPopup {
  uint8_t msgId;  // RtifPopupMsgId
};
static_assert(sizeof(EvPopup) == 1, "EvPopup");

struct EvModule {
  uint8_t module;
};
static_assert(sizeof(EvModule) == 1, "EvModule");

// Followed by 1 to PROTO_MULTI_LIST bytes. A list begins with one byte, the
// number of protocols, and ends with the byte PROTO_MULTI_LIST_END. Without a
// protocol in between: the RT has no list.
struct EvMultiList {
  uint8_t module;
};
static_assert(sizeof(EvMultiList) == 1, "EvMultiList");

// EV_OWNED (n <= 39) and OWNED_WRITE (n <= 16), followed by n * OwnedValue
struct OwnedList {
  uint32_t modelId;
  uint8_t n;
};
static_assert(sizeof(OwnedList) == 5, "OwnedList");

// Followed by len (<= 192) bytes
struct EvConfigPatch {
  uint8_t target;
  uint32_t modelId;
  uint16_t patchSeq;
  uint16_t offset;
  uint8_t len;
};
static_assert(sizeof(EvConfigPatch) == 10, "EvConfigPatch");

struct EvSensorCreated {
  uint32_t modelId;
  uint8_t idx;
  uint8_t protocol;
  uint16_t id;
  uint8_t subId;
  uint8_t instance;
  uint8_t unit;
  uint8_t prec;
};
static_assert(sizeof(EvSensorCreated) == 12, "EvSensorCreated");

struct SyncBegin {
  uint16_t txn;
  uint8_t target;
  uint32_t modelId;
  uint16_t patchSeqSeen;
  uint16_t len;
  uint32_t crc32;
};
static_assert(sizeof(SyncBegin) == 15, "SyncBegin");

// Followed by 1 to PROTO_SYNC_DATA bytes
struct SyncData {
  uint16_t txn;
  uint16_t offset;
};
static_assert(sizeof(SyncData) == 4, "SyncData");

struct SyncCommit {
  uint16_t txn;
};
static_assert(sizeof(SyncCommit) == 2, "SyncCommit");

struct SyncAck {
  uint16_t txn;
  uint8_t result;
  uint32_t crc;
  uint16_t badOffset;
};
static_assert(sizeof(SyncAck) == 9, "SyncAck");

struct PassthruOpen {
  uint8_t token;
  uint8_t port;
  uint32_t baud;
};
static_assert(sizeof(PassthruOpen) == 6, "PassthruOpen");

#pragma pack(pop)

// ---- Checks ----

struct Msg {
  uint8_t type;
  const uint8_t* p;
  uint8_t len;
};

// True if role "me" may receive the message on this channel, and its length,
// counts, indices and enums are valid. Flags and free values are not checked.
// The handler must check these indices itself: the module of TUN_TELEM_RX and
// TUN_TELEM_TX, the port of PASSTHRU_OPEN, the index of an owned value
// (ownedValueOk()) and of a model event in EV_PLAY.
// frozenOnly: accept only frozen messages.
bool checkMsg(Role me, bool frozenOnly, uint8_t ch, const Msg& m);

// True if field and idx exist and the value is within the bounds of its
// storage. For handlers of EV_OWNED, OWNED_WRITE and OWNED_DUMP: checkMsg()
// checks only the field. Clear OWNED_RT_NEWER in field before.
bool ownedValueOk(uint8_t field, uint8_t idx, int32_t value);

// Writes one item of ST_TELEM with its tail to p, which has room bytes. Returns
// the length, 0 if it does not fit or item.kind is unknown. tail points to the
// data of the tail in the layout of TelemKind, without the count. n is the
// number of cells or characters; more than the limit are left out.
size_t writeTelemItem(uint8_t* p, size_t room, const TelemItem& item,
                      const void* tail, uint8_t n);

// True if n bytes at offset off lie within len bytes. Cannot overflow. Compute
// an address only after this check.
inline bool rangeOk(uint32_t len, uint32_t off, uint32_t n)
{
  return off <= len && n <= len - off;
}

}  // namespace rtif
