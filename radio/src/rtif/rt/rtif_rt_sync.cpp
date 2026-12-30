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

// Images from the UI. The link task receives them in one buffer, checks them
// and sends the answers. Housekeeping makes them active, as the menus do on an
// unsplit radio.

#include <string.h>

#include "edgetx.h"
#include "hal/switch_driver.h"
#include "hal/usb_driver.h"
#include "mixes.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"
#include "rtif/rtif_owned.h"
#include "switches.h"
#include "tasks/mixer_task.h"
#include "telemetry/crossfire.h"
#include "telemetry/telemetry_sensors.h"
#include "trainer.h"

#if defined(FUNCTION_SWITCHES_RGB_LEDS)
#include "hal/rgbleds.h"
#endif
#if defined(MULTI_PROTOLIST)
#include "io/multi_protolist.h"
#endif

using namespace rtif;

uint32_t rtifActiveModelId;

// ---- Reception, only for the link task

#define SYNC_TIME 1000 /*ms*/

static union {
  RadioCoreData radio;
  ModelCoreData model;
  uint8_t bytes[1];
} staging;

// Written by the link task while state is not SYNC_EXECUTE, else read only
static SyncBegin begin;
static int badOffset;  // -1: the image is valid
static uint8_t commitSession;
static uint8_t commitResult;  // written by housekeeping in SYNC_EXECUTE

// The link task starts a commit, housekeeping ends it, the link task answers
static volatile enum : uint8_t {
  SYNC_IDLE,
  SYNC_EXECUTE,
  SYNC_ANSWER,
} syncState;

static bool receiving;
static uint32_t beginMs;

// What the UI gets first in a session
static enum : uint8_t {
  SESSION_NONE,
  SESSION_START,
  SESSION_PATCHES,
  SESSION_SUMMARY,
  SESSION_RUNS,
} sessionState;

bool RateLimit::exceeded()
{
  const uint32_t now = time_get_ms();
  if (count == max && now - ms[next] < 1000) return true;
  ms[next] = now;
  next = (next + 1) % max;
  if (count < max) count++;
  return false;
}

static void onBegin(const Msg& m)
{
  static RateLimit limit = {5};
  if (limit.exceeded()) return;
  SyncBegin b;
  memcpy(&b, m.p, sizeof(b));
  if (b.len != (b.target == TARGET_MODEL ? sizeof(ModelCoreData)
                                         : sizeof(RadioCoreData))) {
    rtMsgsDropped = rtMsgsDropped + 1;
    return;
  }
  begin = b;
  beginMs = time_get_ms();
  receiving = true;
}

static void onData(const Msg& m)
{
  SyncData d;
  memcpy(&d, m.p, sizeof(d));
  const uint8_t n = m.len - sizeof(d);
  if (!receiving || d.txn != begin.txn) return;
  if (!rangeOk(begin.len, d.offset, n)) {
    rtMsgsDropped = rtMsgsDropped + 1;
    return;
  }
  memcpy(staging.bytes + d.offset, m.p + sizeof(d), n);
}

static uint32_t activeCrc(uint8_t target)
{
  return target == TARGET_MODEL ? rtImageCrc(g_model) : rtImageCrc(g_eeGeneral);
}

static void onCommit(const Msg& m)
{
  SyncCommit c;
  memcpy(&c, m.p, sizeof(c));
  if (!receiving || c.txn != begin.txn) return;
  receiving = false;
  if (time_get_ms() - beginMs >= SYNC_TIME) return;

  commitSession = rtifSession;
  if (~crc32Add(~0u, staging.bytes, begin.len) != begin.crc32) {
    commitResult = SYNC_CRC;
    syncState = SYNC_ANSWER;
    return;
  }
  // An image that is not valid can still end the active model
  badOffset = begin.target == TARGET_MODEL ? rtImageValidate(staging.model)
                                           : rtImageValidate(staging.radio);
  syncState = SYNC_EXECUTE;
}

bool rtifCommitPending() { return syncState != SYNC_IDLE; }

bool rtifSyncMessage(const Link& link, const Msg& m)
{
  switch (m.type) {
    case MSG_SYNC_BEGIN:
      onBegin(m);
      break;
    case MSG_SYNC_DATA:
      onData(m);
      break;
    case MSG_SYNC_COMMIT:
      if (rtifCmdsPending() || !link.replyRoom()) return false;
      onCommit(m);
      break;
  }
  return true;
}

void rtifSyncLink(bool up)
{
  receiving = false;
  sessionState = up ? SESSION_START : SESSION_NONE;
  rtifEndPatches();
}

static void sendAnswer(Link& link)
{
  if (commitSession == rtifSession) {
    if (!link.replyRoom()) return;
    const SyncAck ack = {begin.txn, commitResult, activeCrc(begin.target),
                         (uint16_t)(commitResult == SYNC_INVALID ? badOffset
                                                                 : 0)};
    link.reply(MSG_SYNC_ACK, &ack, sizeof(ack));
  }
  syncState = SYNC_IDLE;
}

static bool sendSummary(Link& link)
{
  if (!link.room()) return false;
  const StateSummary s = {rtifActiveModelId,
                          activeCrc(TARGET_MODEL),
                          activeCrc(TARGET_RADIO),
                          rtifPatchSeqSent,
                          startupHold,
                          (uint8_t)(rtState | rtFlashLoaded << 2)};
  static_assert(SUMMARY_FLASH_RADIO == 1 << TARGET_RADIO << 2 &&
                SUMMARY_FLASH_MODEL == 1 << TARGET_MODEL << 2);
  return link.send(MSG_STATE_SUMMARY, &s, sizeof(s));
}

void rtifSyncPoll(Link& link)
{
  if (syncState == SYNC_ANSWER) sendAnswer(link);
  switch (sessionState) {
    case SESSION_NONE:
      break;
    case SESSION_START:
      // The end of the last session can have left a commit
      if (syncState != SYNC_IDLE) break;
      rtifStartPatches(true);
      sessionState = SESSION_PATCHES;
      // fall through
    case SESSION_PATCHES:
      if (!rtifSendPatches(link)) break;
      sessionState = SESSION_SUMMARY;
      // fall through
    case SESSION_SUMMARY:
      if (syncState == SYNC_IDLE && sendSummary(link))
        sessionState = SESSION_RUNS;
      break;
    case SESSION_RUNS:
      rtifStartPatches(false);
      rtifSendPatches(link);
      break;
  }
}

// ---- Merge: what the RT changes itself stays. Runs in the critical section.

static void mergePushTimes(CustomFunctionData* to,
                           const CustomFunctionData* from)
{
  for (int i = 0; i < MAX_SPECIAL_FUNCTIONS; i++) {
    if (to[i].func == FUNC_PUSH_CUST_SWITCH &&
        from[i].func == FUNC_PUSH_CUST_SWITCH &&
        to[i].all.val == from[i].all.val &&
        to[i].all.mode == from[i].all.mode &&
        to[i].all.param == from[i].all.param)
      to[i].all.val2 = from[i].all.val2;
  }
}

#if defined(FUNCTION_SWITCHES)
static customSwitch& functionSwitch(ModelCoreData& model, int sw)
{
  return model.customSwitches[switchGetCustomSwitchIdx(sw)];
}

// 0: none
static uint8_t groupOf(ModelCoreData& model, int sw)
{
  const customSwitch& cfs = functionSwitch(model, sw);
  return cfs.type == SWITCH_GLOBAL ? 0 : cfs.group;
}

// Whether a switch of this group is on that was already in it, or that is
// before sw
static bool isGroupTaken(ModelCoreData& to, uint8_t group, int sw)
{
  for (int i = 0; i < switchGetMaxSwitches(); i++) {
    if (i == sw || !switchIsCustomSwitch(i) || groupOf(to, i) != group ||
        !functionSwitch(to, i).state)
      continue;
    if (i < sw || groupOf(g_model, i) == group) return true;
  }
  return false;
}

static void switchOnFirst(ModelCoreData& to, uint8_t group)
{
  int first = -1;
  for (int i = switchGetMaxSwitches() - 1; i >= 0; i--) {
    if (!switchIsCustomSwitch(i) || groupOf(to, i) != group) continue;
    if (functionSwitch(to, i).state) return;
    first = i;
  }
  if (first >= 0) functionSwitch(to, first).state = 1;
}

// The states follow the changes of type and group, as in the menus of an
// unsplit radio
static void adaptFunctionSwitches(ModelCoreData& to)
{
  uint8_t changedGroups = to.cfsGroupOn & ~g_model.cfsGroupOn;
  for (int i = 0; i < switchGetMaxSwitches(); i++) {
    if (!switchIsCustomSwitch(i)) continue;
    customSwitch& cfs = functionSwitch(to, i);
    if (cfs.type != functionSwitch(g_model, i).type &&
        cfs.type == SWITCH_TOGGLE)
      cfs.state = 0;
  }
  for (int i = 0; i < switchGetMaxSwitches(); i++) {
    if (!switchIsCustomSwitch(i) ||
        functionSwitch(to, i).group == functionSwitch(g_model, i).group)
      continue;
    const uint8_t group = groupOf(to, i);
    if (isGroupTaken(to, group, i)) functionSwitch(to, i).state = 0;
    changedGroups |= 1 << group | 1 << groupOf(g_model, i);
  }
  for (uint8_t group = 1; group <= DATA_FUNCTION_SWITCH_GROUPS; group++)
    if (changedGroups & 1 << group && to.cfsGroupAlwaysOn(group))
      switchOnFirst(to, group);
}

static void adaptFunctionSwitches(const RadioCoreData& to)
{
  for (int i = 0; i < switchGetMaxSwitches(); i++)
    if (switchIsCustomSwitch(i) &&
        to.switchConfig[i].type != g_eeGeneral.switchConfig[i].type &&
        to.switchConfig[i].type == SWITCH_TOGGLE)
      functionSwitch(g_model, i).state = 0;
}
#endif

static void merge(ModelCoreData& to)
{
  for (int i = 0; i < OWNED_COUNT; i++)
    writeOwned(to, i, readOwned(g_model, i));
  to.sfPushState = g_model.sfPushState;
  mergePushTimes(to.customFn, g_model.customFn);
  // At the first push for a model from the flash, the start positions follow,
  // and the UI knows the previous states
  if (rtModelSwitching) return;
  for (int i = 0; i < DATA_FUNCTION_SWITCHES; i++)
    to.customSwitches[i].state = g_model.customSwitches[i].state;
#if defined(FUNCTION_SWITCHES)
  adaptFunctionSwitches(to);
#endif
}

static void merge(RadioCoreData& to)
{
  mergePushTimes(to.customFn, g_eeGeneral.customFn);
  rtifMergeCalib(to);
#if defined(FUNCTION_SWITCHES)
  if (!(rtState & SUMMARY_NO_RADIO) && !rtModelSwitching)
    adaptFunctionSwitches(to);
#endif
}

// ---- Swap, only for housekeeping

// What the RT has to do because of a new image
struct Changes {
  uint8_t ports;     // to be closed before, one bit for each module
  uint8_t failsafe;  // the same for the modules
  uint8_t modelIds;
  uint8_t subTypes;
  uint8_t types;
  bool multiProtocols;
  bool serialPorts;
  bool trainerContacts;
  bool joystick;
  uint32_t sensors[(MAX_TELEMETRY_SENSORS + 31) / 32];
};

static bool isTrainerInModuleBay(const ModelCoreData& model)
{
  return model.trainerData.mode == TRAINER_MODE_MASTER_CPPM_EXTERNAL_MODULE ||
         model.trainerData.mode == TRAINER_MODE_MASTER_SBUS_EXTERNAL_MODULE;
}

static bool isSameJoystick(const ModelCoreData& a, const ModelCoreData& b)
{
  return a.usbJoystickExtMode == b.usbJoystickExtMode &&
         a.usbJoystickIfMode == b.usbJoystickIfMode &&
         a.usbJoystickCircularCut == b.usbJoystickCircularCut &&
         !memcmp(a.usbJoystickCh, b.usbJoystickCh, sizeof(a.usbJoystickCh));
}

static void compare(const ModelCoreData& to, Changes& c)
{
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    const ModuleData& a = g_model.moduleData[i];
    const ModuleData& b = to.moduleData[i];
    const uint8_t bit = 1 << i;
    // The type of the external module can block the internal one
    if (a.type != b.type) {
      c.ports |= bit | 1 << INTERNAL_MODULE;
      c.types |= bit;
    } else if (a.type == MODULE_TYPE_MULTIMODULE &&
               a.multi.rfProtocol != b.multi.rfProtocol) {
      c.multiProtocols = true;
    }
    if (a.failsafeMode != b.failsafeMode) c.failsafe |= bit;
    if (a.subType != b.subType) c.subTypes |= bit;
    if (g_model.header.modelId[i] != to.header.modelId[i]) c.modelIds |= bit;
  }
  if (isTrainerInModuleBay(to)) c.ports |= 1 << EXTERNAL_MODULE;
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++)
    if (!isSameSensor(g_model.telemetrySensors[i], to.telemetrySensors[i]))
      c.sensors[i / 32] |= 1u << i % 32;
  c.joystick = !isSameJoystick(g_model, to);
}

static void compare(const RadioCoreData& to, Changes& c)
{
  if (g_eeGeneral.internalModule != to.internalModule) {
    c.ports |= 1 << INTERNAL_MODULE;
    c.types |= 1 << INTERNAL_MODULE;
  }
  c.serialPorts = g_eeGeneral.serialPort != to.serialPort;
  if (c.serialPorts) c.ports = ~0;
  c.trainerContacts = g_eeGeneral.trainerTipOnly != to.trainerTipOnly;
}

static void apply(const Changes& c)
{
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++)
    if (c.sensors[i / 32] & 1u << i % 32) telemetryItems[i].clear();
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    const uint8_t bit = 1 << i;
    if (c.failsafe & bit) SEND_FAILSAFE_NOW(i);
#if defined(CROSSFIRE)
    if (c.modelIds & bit && isModuleCrossfire(i))
      moduleState[i].counter = CRSF_FRAME_MODELID;
#endif
    if (c.subTypes & bit) pulsesModuleSettingsUpdate(i);
  }
  if (c.serialPorts) initSerialPorts();
  if (c.trainerContacts) stopTrainer();
}

#if defined(FUNCTION_SWITCHES_RGB_LEDS)
// Function switches with a type, one bit for each
static uint32_t usedFunctionSwitches()
{
  uint32_t used = 0;
  for (int i = 0; i < switchGetMaxSwitches(); i++)
    if (switchIsCustomSwitch(i) && g_model.getSwitchType(i) != SWITCH_NONE)
      used |= 1u << i;
  return used;
}
#endif

static void swapRadio()
{
  merge(staging.radio);
  memcpy(&g_eeGeneral, &staging.radio, sizeof(g_eeGeneral));
  rtifDeletePatches(TARGET_RADIO);
#if defined(FUNCTION_SWITCHES)
  if (rtState & SUMMARY_NO_RADIO || rtModelSwitching) setFSStartupPosition();
#endif
  rtState = rtState & ~SUMMARY_NO_RADIO;
  rtFlashLoaded = rtFlashLoaded & ~(1 << TARGET_RADIO);
}

static void copyModel()
{
  memcpy(&g_model, &staging.model, sizeof(g_model));
  rtifDeletePatches(TARGET_MODEL);
  rtFlashLoaded = rtFlashLoaded & ~(1 << TARGET_MODEL);
  loadCurves();
  updateMixCount();
}

static void swapModel()
{
  merge(staging.model);
  copyModel();
}

static SyncResult swap()
{
  // The UI does not have all changes of the RT yet
  if (begin.patchSeqSeen != rtifPatchSeq) return SYNC_STALE;
  const bool isModel = begin.target == TARGET_MODEL;
  const RtConfigReason reason =
      !isModel && rtState & SUMMARY_NO_RADIO ? CONFIG_FIRST_IMAGE
                                             : CONFIG_OTHER;
  Changes changes = {};
  if (isModel)
    compare(staging.model, changes);
  else
    compare(staging.radio, changes);
  for (uint8_t i = 0; i < NUM_MODULES; i++)
    if (changes.ports & 1 << i) rtifCloseModule(i);
#if defined(FUNCTION_SWITCHES_RGB_LEDS)
  const uint32_t used = usedFunctionSwitches();
#endif

  mixerTaskLock();
  scheduler_suspend();
  const bool stale = begin.patchSeqSeen != rtifPatchSeq;
  if (!stale) isModel ? swapModel() : swapRadio();
  scheduler_resume();
  // The bytes are for the module or protocol before
  if (!stale && (changes.types || changes.multiProtocols)) rtifTunnelClear();
#if defined(MULTI_PROTOLIST)
  // The mode of a scan is not for the driver of the new type
  for (uint8_t i = 0; !stale && i < NUM_MODULES; i++)
    if (changes.types & 1 << i) MultiRfProtocols::endScan(i);
#endif
#if defined(RT_USB_JOYSTICK)
  // Before the next report. It can allocate memory.
  if (!stale && changes.joystick) usbJoystickSetup();
#endif
  mixerTaskUnlock();
  if (stale) return SYNC_STALE;

  rtConfigChanged(begin.target, reason);
  apply(changes);
#if defined(FUNCTION_SWITCHES_RGB_LEDS)
  const uint32_t unused = used & ~usedFunctionSwitches();
  for (int i = 0; i < switchGetMaxSwitches(); i++)
    if (unused & 1u << i) fsLedRGB(switchGetCustomSwitchIdx(i), 0);
#endif
  return SYNC_OK;
}

// ---- Model switch, only for housekeeping. It takes several of its periods.
// The first push for an image from the flash takes the same way.

static bool pulsesWereOn;

static void stopForSwitch()
{
  pulsesWereOn = mixerTaskRunning();
  if (pulsesWereOn) {
    pulsesStop();
    rtSupplyOffMs = time_get_ms();
  }
  for (uint8_t i = 0; i < NUM_MODULES; i++) rtifCloseModule(i);
  stopTrainer();
  rtModelSwitching = true;
}

void rtClearPushes(CustomFunctionData* functions)
{
  for (int i = 0; i < MAX_SPECIAL_FUNCTIONS; i++)
    if (functions[i].func == FUNC_PUSH_CUST_SWITCH)
      functions[i].all.val2 = 0;
}

void rtRestorePersistentSensors()
{
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    const TelemetrySensor& sensor = g_model.telemetrySensors[i];
    if (sensor.type != TELEM_TYPE_CALCULATED || !sensor.persistent) continue;
    telemetryItems[i].value = sensor.persistentValue;
    telemetryItems[i].timeout = 0;
  }
}

// As after the load of a model on an unsplit radio
void rtModelActivate()
{
  rtifLuaClear();
  // The file of the model does not contain these
  g_model.sfPushState = 0;
  rtClearPushes(g_model.customFn);
#if defined(FUNCTION_SWITCHES_RGB_LEDS)
  turnOffRGBLeds();
#endif
#if defined(FUNCTION_SWITCHES)
  setFSStartupPosition();
#endif
  flightReset(false);
  rtFlightResetPending = false;  // of the old model
  customFunctionsReset();
  logicalSwitchesInit(false);
  restoreTimers();
  rtRestorePersistentSensors();
  SEND_FAILSAFE_1S();
#if defined(MULTI_PROTOLIST)
  MultiRfProtocols::forgetScan(EXTERNAL_MODULE);
#endif
  maxMixerDuration = 0;
}

static void endModelSwitch()
{
  const bool valid = badOffset < 0;
  if (!valid) memset(&staging.model, 0, sizeof(staging.model));

  mixerTaskLock();
  scheduler_suspend();
  copyModel();
  rtifOwnedReset(nullptr);
  rtifActiveModelId = valid ? begin.modelId : 0;
  rtState = valid ? rtState & ~SUMMARY_NO_MODEL : rtState | SUMMARY_NO_MODEL;
  scheduler_resume();
  rtifTunnelClear();
#if defined(RT_USB_JOYSTICK)
  usbJoystickSetup();
#endif
  mixerTaskUnlock();

  rtConfigChanged(TARGET_MODEL, valid ? CONFIG_MODEL_SWITCH : CONFIG_OTHER);
  rtModelActivate();
  rtStartupBegin(valid && pulsesWereOn);
  rtModelSwitching = false;
}

// The image from the flash gives way to a different one of the UI
static SyncResult endFirstPush()
{
  const SyncResult result = swap();
  if (result == SYNC_OK && begin.target == TARGET_MODEL) rtModelActivate();
  rtStartupBegin(pulsesWereOn);
  rtModelSwitching = false;
  return result;
}

static bool isModelSwitch()
{
  return begin.target == TARGET_MODEL &&
         (begin.modelId != rtifActiveModelId || rtState & SUMMARY_NO_MODEL);
}

static bool isFirstPush()
{
  if (badOffset >= 0 || begin.patchSeqSeen != rtifPatchSeq ||
      !(rtFlashLoaded & 1 << begin.target))
    return false;
  return begin.target == TARGET_MODEL
             ? memcmp(&staging.model, &g_model, sizeof(g_model))
             : memcmp(&staging.radio, &g_eeGeneral, sizeof(g_eeGeneral));
}

void rtifEvalSync()
{
  static enum { SWAP, MODEL_SWITCH, FIRST_PUSH } kind;
  // The pulses can start in the period between a switch and its answer
  static bool switched;
  static SyncResult result;
  if (syncState != SYNC_EXECUTE) return;
  if (!switched) {
    if (!rtModelSwitching) {
      kind = isModelSwitch() ? MODEL_SWITCH : isFirstPush() ? FIRST_PUSH : SWAP;
      if (kind != SWAP) stopForSwitch();
      if (kind == MODEL_SWITCH) rtStoreModelSwitch();
    }
    if (kind != SWAP) {
      if (!rtSupplyDischarged()) return;
      result = SYNC_OK;
      if (kind == MODEL_SWITCH)
        endModelSwitch();
      else
        result = endFirstPush();
      switched = true;
      return;
    }
  }
  commitResult = badOffset >= 0 ? SYNC_INVALID : switched ? result : swap();
  switched = false;
  syncState = SYNC_ANSWER;
}
