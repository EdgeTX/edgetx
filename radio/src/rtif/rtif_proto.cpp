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

#include "rtif/rtif_proto.h"

#include <string.h>

namespace rtif
{

namespace
{

// The structs are packed, so p needs no alignment
template <class T>
T read(const uint8_t* p)
{
  T value;
  memcpy(&value, p, sizeof(T));
  return value;
}

// The checks run after the length limits of the rule. Where the length follows
// from a count, the maximum length therefore also limits the count.
typedef bool (*Check)(Role me, const uint8_t* p, uint8_t len);

bool checkHello(Role me, const uint8_t* p, uint8_t len)
{
  if (read<uint32_t>(p + offsetof(Hello, bootId)) == 0) return false;
  const uint8_t role = p[offsetof(Hello, role)];
  // An own HELLO that comes back as an echo fails here
  if (me != UI) return role == UI && len == HELLO_UI_LEN;
  // The other fields are only information. An older UI must be able to link
  // with a later loader that has a new entry reason, so no value is refused.
  return (role == RT || role == RT_BOOT) && len == sizeof(Hello);
}

bool checkHeartbeat(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(UiHeartbeat, uiState)] <= UI_RUNNING;
}

bool checkConfirmReq(Role, const uint8_t* p, uint8_t)
{
  const uint8_t op = p[offsetof(EvConfirmReq, op)];
  return op >= OP_UPDATE && op <= OP_MODULE_BOOT;
}

bool checkConfirmDone(Role, const uint8_t* p, uint8_t)
{
  const uint8_t op = p[offsetof(EvConfirmDone, op)];
  return op >= OP_UPDATE && op <= OP_MODULE_BOOT &&
         p[offsetof(EvConfirmDone, result)] <= STATUS_UNSUPPORTED;
}

struct CmdRule {
  uint8_t cmdId;
  uint8_t len;
  // Largest values of the first two bytes after the token, if there are any
  uint8_t max0;
  uint8_t max1;
};

// clang-format off
constexpr CmdRule CMD_RULES[] = {
  {CMD_REBOOT, sizeof(CmdReboot), REBOOT_LOADER, 0},
  {CMD_CONFIRM_CANCEL, sizeof(Cmd), 0, 0},
  {CMD_TIMER, sizeof(CmdTimer), TIMER_OP_SET, PROTO_TIMERS - 1},
  {CMD_FLIGHT_RESET, sizeof(CmdOneArg), 1, 0},
  {CMD_RESET_GLOBAL_TIMER, sizeof(CmdOneArg), GLOBAL_TIMER_THROTTLE_PCT, 0},
  {CMD_TELEM, sizeof(CmdTelem), TELEM_OP_CLEAR, PROTO_SENSORS - 1},
  {CMD_DISCOVER_SENSORS, sizeof(CmdOneArg), 1, 0},
  {CMD_TELEM_VALUE, sizeof(CmdTelemValue), PROTO_SENSORS - 1, 0xFF},
  {CMD_STICKY_LS, sizeof(CmdStickyLs), PROTO_LOGICAL_SWITCHES - 1, 1},
  {CMD_STARTUP_ACK, sizeof(CmdOneArg), HOLD_SWITCHES | HOLD_POTS, 0},
  {CMD_SET_MODULE_MODE, sizeof(CmdSetModuleMode),
   PROTO_MODULES - 1, PROTO_LAST_MODULE_MODE},
  {CMD_TRIM_OP, sizeof(CmdTrimOp),
   TRIM_OP_MIN_MAX_TO_OUTPUTS, PROTO_CHANNELS - 1},
  {CMD_PREFLIGHT_CAPTURE, sizeof(Cmd), 0, 0},
  {CMD_FAILSAFE_CAPTURE, sizeof(CmdOneArg), PROTO_MODULES - 1, 0},
  {CMD_RESTART_MODULE, sizeof(CmdOneArg), PROTO_MODULES - 1, 0},
  {CMD_CALIB, sizeof(CmdOneArg), CALIB_STEP_STORE, 0},
  {CMD_BRIDGE, sizeof(CmdOneArg), 1, 0},
  {CMD_MODULE_BOOT, sizeof(CmdOneArg), 1, 0},
  {CMD_SUBSCRIBE, sizeof(CmdOneArg),
   SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER | SUB_TUN_TELEM_RX, 0},
};
// clang-format on

bool checkCmd(Role, const uint8_t* p, uint8_t len)
{
  const uint8_t id = p[offsetof(Cmd, cmdId)];
  for (const CmdRule& r : CMD_RULES) {
    if (r.cmdId != id) continue;
    if (len != r.len) return false;
    if (len > 2 && p[2] > r.max0) return false;
    if (len > 3 && p[3] > r.max1) return false;
    // The throttle hold cannot be released by a command
    return id != CMD_STARTUP_ACK || !(p[2] & HOLD_THROTTLE);
  }
  return false;
}

bool checkCmdResult(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(CmdResult, status)] <= STATUS_UNSUPPORTED;
}

bool checkFwStatus(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(FwStatus, code)] <= FW_USE_LOADER;
}

bool checkOwned(const uint8_t* p, uint8_t len, size_t head, uint8_t n,
                uint8_t allowedFlags)
{
  if (len != head + n * sizeof(OwnedValue)) return false;
  for (size_t pos = head; pos < len; pos += sizeof(OwnedValue)) {
    const uint8_t field =
        p[pos + offsetof(OwnedValue, field)] & (uint8_t)~allowedFlags;
    if (field < OWNED_TRIM || field > OWNED_FAILSAFE) return false;
  }
  return true;
}

bool checkOwnedDump(Role, const uint8_t* p, uint8_t len)
{
  return checkOwned(p, len, sizeof(OwnedDump), p[offsetof(OwnedDump, n)],
                    OWNED_RT_NEWER);
}

bool checkOwnedList(Role, const uint8_t* p, uint8_t len)
{
  return checkOwned(p, len, sizeof(OwnedList), p[offsetof(OwnedList, n)], 0);
}

bool checkInputs(Role, const uint8_t* p, uint8_t len)
{
  const size_t tail = 1 + p[0] * sizeof(InputValue);
  if (len != tail + sizeof(StInputsTail)) return false;
  // Both bits of a switch set
  const uint64_t switches = read<StInputsTail>(p + tail).switches;
  return (switches & (switches >> 1) & 0x5555555555555555) == 0;
}

bool checkFast(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(StFast, flightMode)] < PROTO_FLIGHT_MODES;
}

bool checkSlow(Role, const uint8_t* p, uint8_t)
{
  for (uint8_t i = 0; i < PROTO_MODULES; i++) {
    const uint8_t* m = p + offsetof(StSlow, modules) + i * sizeof(ModuleStatus);
    if (m[offsetof(ModuleStatus, protocol)] > PROTO_LAST_CHANNELS_PROTOCOL ||
        m[offsetof(ModuleStatus, mode)] > PROTO_LAST_MODULE_MODE ||
        m[offsetof(ModuleStatus, name) + PROTO_MODULE_NAME - 1] != 0)
      return false;
  }
  return p[offsetof(StSlow, trainerState)] <= PROTO_LAST_TRAINER_STATE;
}

bool checkSub(Role, const uint8_t* p, uint8_t len)
{
  const uint8_t mask = p[offsetof(StSub, mask)];
  if (mask & ~(SUB_ANAS | SUB_EX_CHANS | SUB_TRAINER)) return false;
  uint8_t values = 0;
  if (mask & SUB_ANAS) values += PROTO_SUB_ANAS;
  if (mask & SUB_EX_CHANS) values += PROTO_SUB_EX_CHANS;
  if (mask & SUB_TRAINER) values += PROTO_SUB_TRAINER;
  return len == sizeof(StSub) + values * sizeof(int16_t);
}

bool checkTelem(Role, const uint8_t* p, uint8_t len)
{
  uint32_t pos = 0;
  while (pos < len) {
    if (!rangeOk(len, pos, sizeof(TelemItem))) return false;
    if (p[pos + offsetof(TelemItem, idx)] >= PROTO_SENSORS) return false;
    const uint8_t kind = p[pos + offsetof(TelemItem, kind)];
    pos += sizeof(TelemItem);
    switch (kind) {
      case TELEM_NONE:
        break;
      case TELEM_CELLS:
        if (!rangeOk(len, pos, 1) || p[pos] > PROTO_CELLS) return false;
        pos += 1 + p[pos] * sizeof(uint16_t);
        break;
      case TELEM_GPS:
        pos += TELEM_GPS_SIZE;
        break;
      case TELEM_DATETIME:
        pos += TELEM_DATETIME_SIZE;
        break;
      case TELEM_TEXT:
        if (!rangeOk(len, pos, 1) || p[pos] > PROTO_SENSOR_TEXT) return false;
        pos += 1 + p[pos];
        break;
      default:
        return false;
    }
  }
  return pos == len;
}

bool checkLuamix(Role, const uint8_t* p, uint8_t len)
{
  const uint16_t mask = read<LuamixOut>(p).mask;
  if (mask >> PROTO_SCRIPTS) return false;
  uint32_t pos = sizeof(LuamixOut);
  for (uint8_t i = 0; i < PROTO_SCRIPTS; i++) {
    if (!(mask & (1 << i))) continue;
    if (!rangeOk(len, pos, sizeof(LuamixScript))) return false;
    const uint8_t n = p[pos + offsetof(LuamixScript, n)];
    if (n > PROTO_SCRIPT_OUTPUTS) return false;
    pos += sizeof(LuamixScript) + n * sizeof(int16_t);
  }
  return pos == len;
}

bool checkAudio(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(EvAudio, event)] < PROTO_AUDIO_EVENTS;
}

bool checkPlay(Role, const uint8_t* p, uint8_t len)
{
  switch (p[0]) {
    case PLAY_FILE:
      return len > sizeof(EvPlayFile);  // RULES limits the name
    case PLAY_VALUE:
      return len == sizeof(EvPlayValue);
    case PLAY_DURATION:
      return len == sizeof(EvPlayDuration);
    case PLAY_MODEL_EVENT: {
      if (len != sizeof(EvPlayModelEvent)) return false;
      const uint8_t category = p[offsetof(EvPlayModelEvent, category)];
      return category >= PROTO_FIRST_EVENT_CATEGORY &&
             category <= PROTO_LAST_EVENT_CATEGORY;
    }
    case PLAY_TRIM:
      return len == sizeof(EvPlayTrim);
    case PLAY_COUNTDOWN:
      return len == sizeof(EvPlayCountdown) &&
             p[offsetof(EvPlayCountdown, timer)] < PROTO_TIMERS;
    default:
      return false;
  }
}

bool checkPopup(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(EvPopup, msgId)] < RTIF_POPUP_COUNT;
}

bool checkModule(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(EvModule, module)] < PROTO_MODULES;
}

bool checkMultiList(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(EvMultiList, module)] < PROTO_MODULES;
}

bool checkConfigPatch(Role, const uint8_t* p, uint8_t len)
{
  return p[offsetof(EvConfigPatch, target)] <= TARGET_MODEL &&
         len == sizeof(EvConfigPatch) + p[offsetof(EvConfigPatch, len)];
}

bool checkSensorCreated(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(EvSensorCreated, idx)] < PROTO_SENSORS;
}

bool checkSyncBegin(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(SyncBegin, target)] <= TARGET_MODEL;
}

bool checkSyncAck(Role, const uint8_t* p, uint8_t)
{
  return p[offsetof(SyncAck, result)] <= SYNC_INVALID;
}

enum RuleFlag : uint8_t {
  TO_UI = 1 << 0,
  TO_RT = 1 << 1,
  FROZEN = 1 << 2,
  LOADER = 1 << 3,  // the loader accepts it
};

struct Rule {
  uint8_t type;
  uint8_t ch;
  uint8_t flags;
  uint8_t min;
  uint8_t max;
  Check check;
};

// A handler reads the payload through its struct without another length check,
// so min must not be less than the size of the struct. Exception: HELLO, which
// is shorter from the UI.
// clang-format off
constexpr Rule RULES[] = {
  {MSG_HELLO, CH_LINK, TO_UI | TO_RT | FROZEN | LOADER,
   HELLO_UI_LEN, sizeof(Hello), checkHello},
  {MSG_ACK, CH_LINK, TO_UI | TO_RT | FROZEN | LOADER, 0, 0, nullptr},
  {MSG_PING, CH_LINK, TO_UI | TO_RT, sizeof(Ping), sizeof(Ping), nullptr},
  {MSG_PONG, CH_LINK, TO_UI | TO_RT, sizeof(Ping), sizeof(Ping), nullptr},
  {MSG_STATE_MIN, CH_LINK, TO_UI | FROZEN,
   sizeof(StateMin), sizeof(StateMin), nullptr},
  {MSG_STATE_SUMMARY, CH_REL, TO_UI,
   sizeof(StateSummary), sizeof(StateSummary), nullptr},
  {MSG_ST_FAST, CH_STATE, TO_UI, sizeof(StFast), sizeof(StFast), checkFast},
  {MSG_ST_INPUTS, CH_STATE, TO_UI,
   1 + sizeof(StInputsTail),
   1 + PROTO_MAX_INPUTS * sizeof(InputValue) + sizeof(StInputsTail),
   checkInputs},
  {MSG_ST_TIMERS, CH_STATE, TO_UI, sizeof(StTimers), sizeof(StTimers), nullptr},
  {MSG_ST_TELEM, CH_STATE, TO_UI, sizeof(TelemItem), 240, checkTelem},
  {MSG_ST_SLOW, CH_STATE, TO_UI, sizeof(StSlow), sizeof(StSlow), checkSlow},
  {MSG_ST_SUB, CH_STATE, TO_UI,
   sizeof(StSub),
   sizeof(StSub) + (PROTO_SUB_ANAS + PROTO_SUB_EX_CHANS + PROTO_SUB_TRAINER) *
                       sizeof(int16_t),
   checkSub},
  {MSG_TUN_TELEM_RX, CH_STATE, TO_UI,
   sizeof(TunTelem) + 1, sizeof(TunTelem) + PROTO_TUNNEL_RX, nullptr},
  {MSG_LUAMIX_OUT, CH_STATE, TO_RT,
   sizeof(LuamixOut),
   sizeof(LuamixOut) +
     PROTO_SCRIPTS *
       (sizeof(LuamixScript) + PROTO_SCRIPT_OUTPUTS * sizeof(int16_t)),
   checkLuamix},
  {MSG_UI_HEARTBEAT, CH_STATE, TO_RT | FROZEN,
   sizeof(UiHeartbeat), sizeof(UiHeartbeat), checkHeartbeat},
  {MSG_UI_ACTIVITY, CH_STATE, TO_RT, 0, 0, nullptr},
  {MSG_EV_AUDIO, CH_REL, TO_UI, sizeof(EvAudio), sizeof(EvAudio), checkAudio},
  {MSG_EV_PLAY, CH_REL, TO_UI,
   sizeof(EvPlayTrim), sizeof(EvPlayFile) + PROTO_FILE_NAME, checkPlay},
  {MSG_EV_HAPTIC, CH_REL, TO_UI, sizeof(EvHaptic), sizeof(EvHaptic), nullptr},
  {MSG_EV_DISPLAY, CH_REL, TO_UI,
   sizeof(EvDisplay), sizeof(EvDisplay), nullptr},
  {MSG_EV_CONFIRM_REQ, CH_REL, TO_UI | FROZEN,
   sizeof(EvConfirmReq), sizeof(EvConfirmReq), checkConfirmReq},
  {MSG_EV_CONFIRM_DONE, CH_REL, TO_UI | FROZEN,
   sizeof(EvConfirmDone), sizeof(EvConfirmDone), checkConfirmDone},
  {MSG_EV_POPUP, CH_REL, TO_UI, sizeof(EvPopup), sizeof(EvPopup), checkPopup},
  {MSG_EV_OWNED, CH_REL, TO_UI,
   sizeof(OwnedList), sizeof(OwnedList) + 39 * sizeof(OwnedValue),
   checkOwnedList},
  {MSG_EV_CONFIG_PATCH, CH_REL, TO_UI,
   sizeof(EvConfigPatch), sizeof(EvConfigPatch) + 192, checkConfigPatch},
  {MSG_EV_SENSOR_CREATED, CH_REL, TO_UI,
   sizeof(EvSensorCreated), sizeof(EvSensorCreated), checkSensorCreated},
  {MSG_EV_MODULE, CH_REL, TO_UI,
   sizeof(EvModule), sizeof(EvModule), checkModule},
  {MSG_EV_MULTI_LIST, CH_REL, TO_UI,
   sizeof(EvMultiList) + 1, sizeof(EvMultiList) + PROTO_MULTI_LIST,
   checkMultiList},
  {MSG_CMD, CH_REL, TO_RT | FROZEN, sizeof(Cmd), sizeof(CmdTelemValue), checkCmd},
  {MSG_CMD_RESULT, CH_REL, TO_UI | FROZEN,
   sizeof(CmdResult), sizeof(CmdResult), checkCmdResult},
  {MSG_OWNED_WRITE, CH_REL, TO_RT,
   sizeof(OwnedList), sizeof(OwnedList) + 16 * sizeof(OwnedValue),
   checkOwnedList},
  {MSG_OWNED_DUMP_REQ, CH_REL, TO_RT | FROZEN, 0, 0, nullptr},
  {MSG_OWNED_DUMP, CH_REL, TO_UI | FROZEN,
   sizeof(OwnedDump), sizeof(OwnedDump) + 38 * sizeof(OwnedValue),
   checkOwnedDump},
  {MSG_SYNC_BEGIN, CH_REL, TO_RT,
   sizeof(SyncBegin), sizeof(SyncBegin), checkSyncBegin},
  {MSG_SYNC_DATA, CH_REL, TO_RT,
   sizeof(SyncData) + 1, sizeof(SyncData) + PROTO_SYNC_DATA, nullptr},
  {MSG_SYNC_COMMIT, CH_REL, TO_RT,
   sizeof(SyncCommit), sizeof(SyncCommit), nullptr},
  {MSG_SYNC_ACK, CH_REL, TO_UI, sizeof(SyncAck), sizeof(SyncAck), checkSyncAck},
  {MSG_TUN_TELEM_TX, CH_REL, TO_RT,
   sizeof(TunTelem) + 1, sizeof(TunTelem) + PROTO_TUNNEL_TX, nullptr},
  {MSG_PASSTHRU_OPEN, CH_REL, TO_RT,
   sizeof(PassthruOpen), sizeof(PassthruOpen), nullptr},
  {MSG_PASSTHRU_DATA, CH_REL, TO_UI | TO_RT, 1, 240, nullptr},
  {MSG_PASSTHRU_CLOSE, CH_REL, TO_RT, 0, 0, nullptr},
  {MSG_FW_BEGIN, CH_REL, TO_RT | FROZEN | LOADER,
   sizeof(FwBegin), sizeof(FwBegin), nullptr},
  {MSG_FW_DATA, CH_REL, TO_RT | FROZEN | LOADER,
   sizeof(FwData) + 1, sizeof(FwData) + 224, nullptr},
  {MSG_FW_END, CH_REL, TO_RT | FROZEN | LOADER, 0, 0, nullptr},
  {MSG_FW_STATUS, CH_REL, TO_UI | FROZEN,
   sizeof(FwStatus), sizeof(FwStatus), checkFwStatus},
};
// clang-format on

}  // namespace

bool checkMsg(Role me, bool frozenOnly, uint8_t ch, const Msg& m)
{
  uint8_t need = me == UI ? TO_UI : TO_RT;
  if (me == RT_BOOT) need |= LOADER;
  if (frozenOnly) need |= FROZEN;

  for (const Rule& r : RULES) {
    if (r.type != m.type) continue;
    if (r.ch != ch || (r.flags & need) != need || m.len < r.min ||
        m.len > r.max || (r.check && !r.check(me, m.p, m.len)))
      return false;
    // The message CMD is frozen, but only two of its commands are
    return !frozenOnly || m.type != MSG_CMD || m.p[0] <= CMD_CONFIRM_CANCEL;
  }
  return false;
}

bool ownedValueOk(uint8_t field, uint8_t idx, int32_t value)
{
  const uint8_t flightMode = idx >> 4;
  switch (field) {
    case OWNED_TRIM: {
      const uint32_t mode = (uint32_t)value >> 11;
      return flightMode < PROTO_FLIGHT_MODES && (idx & 15) < PROTO_TRIMS &&
             (mode <= PROTO_LAST_TRIM_MODE || mode == PROTO_TRIM_MODE_NONE);
    }
    case OWNED_GVAR:
      return flightMode < PROTO_FLIGHT_MODES && (idx & 15) < PROTO_GVARS &&
             value >= PROTO_GVAR_MIN && value <= PROTO_GVAR_MAX;
    case OWNED_LS_STATE:
      return idx < PROTO_LOGICAL_SWITCHES && (value == 0 || value == 1);
    case OWNED_FAILSAFE:
      return idx < PROTO_CHANNELS && value >= INT16_MIN && value <= INT16_MAX;
    default:
      return false;
  }
}

size_t writeTelemItem(uint8_t* p, size_t room, const TelemItem& item,
                      const void* tail, uint8_t n)
{
  size_t head = sizeof(TelemItem);
  size_t size = 0;
  switch (item.kind) {
    case TELEM_NONE:
      break;
    case TELEM_CELLS:
      if (n > PROTO_CELLS) n = PROTO_CELLS;
      head++;
      size = n * sizeof(uint16_t);
      break;
    case TELEM_GPS:
      size = TELEM_GPS_SIZE;
      break;
    case TELEM_DATETIME:
      size = TELEM_DATETIME_SIZE;
      break;
    case TELEM_TEXT:
      if (n > PROTO_SENSOR_TEXT) n = PROTO_SENSOR_TEXT;
      head++;
      size = n;
      break;
    default:
      return 0;
  }
  if (head + size > room) return 0;
  memcpy(p, &item, sizeof(item));
  if (head > sizeof(item)) p[sizeof(item)] = n;
  if (size) memcpy(p + head, tail, size);
  return head + size;
}

}  // namespace rtif
