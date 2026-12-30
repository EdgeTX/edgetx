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

// Images and values of the RT that survive a reset (no-init block) or the loss
// of the supply (flash slots), and the start from them.
//
// Housekeeping is the only writer of the block. The flash task makes every
// access that changes the flash. While it has an order, the images in the block
// stay as they are, so that a slot always gets one consistent state.

#include "rtif/rt/rtif_rt_store.h"

#include <string.h>

#include "edgetx.h"
#include "hal/flash_driver.h"
#include "hal/module_port.h"
#include "mixes.h"
#include "os/sleep.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif_build_id.h"
#include "switches.h"
#include "tasks/mixer_task.h"
#include "telemetry/telemetry_sensors.h"

using namespace rtif;

#define STATE_PERIOD 100     /*ms*/
#define WRITE_DELAY 2000     /*ms*/
// Limits for the flash. A write of both slots has four erases, and a data sheet
// allows for example 500 ms for each. For the marks the pulses have to wait.
#define WRITE_TIME 3000      /*ms*/
#define MARK_TIME 1000       /*ms*/
#define SAFE_RUN_TIME 5000   /*ms*/
#define FLASH_POLL_PERIOD 5  /*ms*/
#define FLASH_TASK_PRIO 0
#define FLASH_STACK_SIZE 256
#define ALL_IMAGES (1 << TARGET_RADIO | 1 << TARGET_MODEL)
#define NOT_PROGRAMMED 0xFFFFFFFF

#if defined(SIMU)
RtNoInit rtNoInit;
#else
__attribute__((section(".rtif_noinit"))) RtNoInit rtNoInit;
#endif

volatile uint8_t rtFlashLoaded;
volatile bool rtFlashErr;
volatile uint32_t rtStartCounter;

static bool isNewer(uint32_t a, uint32_t b) { return (int32_t)(a - b) > 0; }

static uint16_t imageSize(uint8_t target)
{
  return target == TARGET_MODEL ? sizeof(ModelCoreData) : sizeof(RadioCoreData);
}

static bool isValid(uint8_t target, const void* image)
{
  return (target == TARGET_MODEL
              ? rtif::rtImageValidate(*(const ModelCoreData*)image)
              : rtif::rtImageValidate(*(const RadioCoreData*)image)) < 0;
}

// ---- Flash task. Housekeeping gives an order, the task ends it, together with
// the result. Before each operation the task checks that it still has the
// order.

enum FlashJob : uint8_t { JOB_IDLE, JOB_WRITE, JOB_MARK };
static volatile uint8_t flashJob;  // written with the scheduler suspended
static uint8_t writeTargets;       // of JOB_WRITE
// Of the last order: the images that are written, or RESULT_ERROR
#define RESULT_ERROR 0x80
static volatile uint8_t flashResult;
static bool flashDead;  // no orders until the next reset
static const etx_flash_driver_t* flash;

static task_handle_t flashTaskId;
TASK_DEFINE_STACK(flashStack, FLASH_STACK_SIZE);

#define FLASH_BLOCK 64
static_assert(FLASH_BLOCK % RTIF_STORE_PROG_UNIT == 0, "program unit");

// False: an error, or the task has lost its order
static bool program(uint8_t job, uint32_t address, const void* data,
                    uint32_t len)
{
  alignas(4) uint8_t block[FLASH_BLOCK];
  alignas(4) uint8_t check[FLASH_BLOCK];
  const uint32_t size =
      (len + RTIF_STORE_PROG_UNIT - 1) / RTIF_STORE_PROG_UNIT *
      RTIF_STORE_PROG_UNIT;
  memset(block, 0xFF, sizeof(block));
  memcpy(block, data, len);
  return flashJob == job && flash->program(address, block, size) == 0 &&
         flash->read(address, check, size) == 0 &&
         memcmp(block, check, size) == 0;
}

struct SlotInfo {
  RtSlotHeader header;
  uint32_t superseded;
  bool same;  // as the image in the block
};

static bool readSlot(uint8_t target, uint8_t slot, SlotInfo& info)
{
  const uint32_t address = rtSlotAddress(target, slot);
  RtSlotHeader& h = info.header;
  uint32_t crc;
  if (flash->read(address, &h, sizeof(h)) || h.magic != RT_SLOT_MAGIC ||
      memcmp(h.buildId, RTIF_BUILD_ID, sizeof(h.buildId)) ||
      h.len != imageSize(target) ||
      flash->read(address + offsetof(RtSlot, crc), &crc, sizeof(crc)) ||
      flash->read(address + offsetof(RtSlot, superseded), &info.superseded,
                  sizeof(info.superseded)))
    return false;
  const uint8_t* image =
      target == TARGET_MODEL ? rtNoInit.image.model : rtNoInit.image.radio;
  info.same = target != TARGET_MODEL || h.modelId == rtNoInit.image.modelId;
  uint32_t sum = crc32Add(~0u, &h, sizeof(h));
  uint8_t block[FLASH_BLOCK];
  for (uint32_t pos = 0; pos < h.len; pos += sizeof(block)) {
    const uint32_t n = min<uint32_t>(sizeof(block), h.len - pos);
    if (flash->read(address + sizeof(RtSlot) + pos, block, n)) return false;
    sum = crc32Add(sum, block, n);
    if (memcmp(block, image + pos, n)) info.same = false;
  }
  return ~sum == crc;
}

// The newest valid slot that is not rejected, -1: none
static int newestSlot(uint8_t target, SlotInfo& newest,
                      const bool rejected[2])
{
  int found = -1;
  for (int i = 0; i < 2; i++) {
    SlotInfo info;
    if (rejected[i] || !readSlot(target, i, info) ||
        (found >= 0 && !isNewer(info.header.seq, newest.header.seq)))
      continue;
    newest = info;
    found = i;
  }
  return found;
}

// An erase begins directly after the mixer has sent the channels
static bool waitForMixer()
{
  const uint32_t count = rtMixerCount;
  while (mixerTaskRunning() && rtMixerCount == count) {
    if (flashJob != JOB_WRITE) return false;
    sleep_ms(1);
  }
  return flashJob == JOB_WRITE;
}

static bool writeSlot(uint8_t target)
{
  static const bool none[2] = {};
  SlotInfo newest = {};
  int slot = newestSlot(target, newest, none);
  if (slot >= 0 && newest.same && newest.superseded == NOT_PROGRAMMED)
    return true;
  slot = slot == 0;

  const uint16_t len = imageSize(target);
  const uint32_t address = rtSlotAddress(target, slot);
  for (uint32_t pos = 0; pos < rtSlotSize(len); pos += RTIF_STORE_ERASE_UNIT)
    if (!waitForMixer() || flash->erase_sector(address + pos)) return false;

  RtSlotHeader h;
  h.magic = RT_SLOT_MAGIC;
  memcpy(h.buildId, RTIF_BUILD_ID, sizeof(h.buildId));
  h.modelId = target == TARGET_MODEL ? rtNoInit.image.modelId : 0;
  h.seq = newest.header.seq + 1;
  h.len = len;
  const uint8_t* image =
      target == TARGET_MODEL ? rtNoInit.image.model : rtNoInit.image.radio;
  uint32_t crc = crc32Add(~0u, &h, sizeof(h));
  crc = ~crc32Add(crc, image, len);
  for (uint32_t pos = 0; pos < len; pos += FLASH_BLOCK)
    if (!program(JOB_WRITE, address + sizeof(RtSlot) + pos, image + pos,
                 min<uint32_t>(FLASH_BLOCK, len - pos)))
      return false;
  return program(JOB_WRITE, address, &h, sizeof(h)) &&
         program(JOB_WRITE, address + offsetof(RtSlot, crc), &crc, sizeof(crc));
}

static uint8_t writeSlots()
{
  uint8_t done = 0;
  for (uint8_t target : {TARGET_MODEL, TARGET_RADIO}) {
    if (!(writeTargets & 1 << target)) continue;
    if (!writeSlot(target)) return done | RESULT_ERROR;
    done |= 1 << target;
  }
  return done;
}

// Both slots of the model, also of another build: a radio that returns to this
// build must not find the old model
static uint8_t markSlots()
{
  uint8_t result = 0;
  for (uint8_t slot = 0; slot < 2; slot++) {
    const uint32_t address =
        rtSlotAddress(TARGET_MODEL, slot) + offsetof(RtSlot, superseded);
    uint32_t word;
    if (flash->read(address, &word, sizeof(word))) result = RESULT_ERROR;
    else if (word != NOT_PROGRAMMED) continue;
    word = 0;
    if (!program(JOB_MARK, address, &word, sizeof(word))) result = RESULT_ERROR;
  }
  return result;
}

static void flashTask()
{
  while (task_running()) {
    const uint8_t job = flashJob;
    if (job == JOB_IDLE) {
      sleep_ms(FLASH_POLL_PERIOD);
      continue;
    }
    const uint8_t result = job == JOB_MARK ? markSlots() : writeSlots();
    rtTestPoint(TEST_POINT_FLASH_END);
    scheduler_suspend();
    if (flashJob == job) {
      flashResult = result;
      flashJob = JOB_IDLE;
    }
    scheduler_resume();
  }
}

// ---- Writes of the flash

static volatile bool storePending;  // an image has changed
static uint8_t writePending;
static uint32_t pendingMs;  // last commit that has set it
// A write that a model switch has ended is repeated once, without the interval
static bool repeatWrite;
static bool isRepeat;  // the present write
static uint32_t intervalMs;    // start and length of the interval
static uint32_t intervalTime;  // 0: it has ended
static uint32_t orderMs;
static bool markDue;

static uint32_t intervalLeft()
{
  const uint32_t time = time_get_ms() - intervalMs;
  if (time >= intervalTime) intervalTime = 0;
  return intervalTime ? intervalTime - time : 0;
}

void rtConfigChanged(uint8_t target, RtConfigReason reason)
{
  storePending = true;
  if (reason == CONFIG_OTHER) return;
  // Only housekeeping comes here
  writePending |= reason == CONFIG_MODEL_SWITCH ? ALL_IMAGES : 1 << target;
  pendingMs = time_get_ms();
}

static void order(FlashJob job)
{
  scheduler_suspend();
  // One that has not begun yet stays
  if (job == JOB_MARK && flashJob == JOB_WRITE) repeatWrite = !isRepeat;
  if (flashJob != job) orderMs = time_get_ms();
  flashResult = 0;
  flashJob = job;
  scheduler_resume();
}

static void evalFlash()
{
  if (flashJob != JOB_IDLE) {
    const uint32_t limit = flashJob == JOB_WRITE ? WRITE_TIME : MARK_TIME;
    if (time_get_ms() - orderMs < limit) return;
    // The driver hangs. The task does nothing more when it returns.
    scheduler_suspend();
    if (flashJob != JOB_IDLE) {
      flashJob = JOB_IDLE;
      flashResult = RESULT_ERROR;
      flashDead = true;
    }
    scheduler_resume();
  }
  if (flashResult & RESULT_ERROR) {
    rtFlashErr = true;
    repeatWrite = false;
  }
  writePending &= ~flashResult;
  flashResult = 0;
}

static bool isWriteDue()
{
  return writePending && !flashDead && !rtModelSwitching && !rtifRebooting &&
         time_get_ms() - pendingMs >= WRITE_DELAY &&
         (repeatWrite || !intervalLeft());
}

void rtStoreModelSwitch()
{
  evalFlash();  // a result that is there belongs to the old model
  markDue = !flashDead;
}
bool rtStoreMarksSlots() { return markDue || flashJob == JOB_MARK; }
bool rtStoreBusy() { return flashJob != JOB_IDLE; }

// ---- No-init block

static void savePersistentValues()
{
  saveTimers();
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    TelemetrySensor& sensor = g_model.telemetrySensors[i];
    if (sensor.type == TELEM_TYPE_CALCULATED && sensor.persistent)
      sensor.persistentValue = telemetryItems[i].value;
  }
}

static uint32_t headerCrc()
{
  return ~crc32Add(~0u, &rtNoInit.magic,
                   offsetof(RtNoInit, hdrCrc) - offsetof(RtNoInit, magic));
}

static uint32_t imageCrc()
{
  const RtNoInitImage& i = rtNoInit.image;
  return ~crc32Add(~0u, &i.modelId,
                   sizeof(i) - offsetof(RtNoInitImage, modelId));
}

static uint32_t stateCrc(const RtNoInitState& s)
{
  const uint32_t crc = crc32Add(~0u, &s, offsetof(RtNoInitState, crc));
  return ~crc32Add(crc, &s.pulsesOn,
                   sizeof(s) - offsetof(RtNoInitState, pulsesOn));
}

static void storeStartCounter()
{
  rtNoInit.bootId = rtStartCounter;
  rtNoInit.hdrCrc = headerCrc();
}

// A reset at any time in here leaves no state that belongs to the images
static void storeImages()
{
  RtNoInitImage& i = rtNoInit.image;
  scheduler_suspend();
  storePending = false;
  savePersistentValues();
  i.seq++;
  i.modelId = rtifActiveModelId;
  memcpy(i.model, &g_model, sizeof(i.model));
  memcpy(i.radio, &g_eeGeneral, sizeof(i.radio));
  rtifStoredCalib(*(RadioCoreData*)i.radio);
  scheduler_resume();
  rtTestPoint(TEST_POINT_STORE);
  i.crc = imageCrc();
  rtNoInit.magic = RT_NOINIT_MAGIC;
  memcpy(rtNoInit.buildId, RTIF_BUILD_ID, sizeof(rtNoInit.buildId));
  storeStartCounter();
}

static uint32_t stateSeq;
static uint32_t stateMs;
static bool storedPulsesOn;

static bool arePulsesOn() { return mixerTaskRunning() && !rtTakenModules; }

void rtStoreState()
{
  RtNoInitState& s = rtNoInit.states[++stateSeq & 1];
  storedPulsesOn = arePulsesOn();
  stateMs = time_get_ms();
  s.seq = stateSeq;
  s.imageSeq = rtNoInit.image.seq;
  s.pulsesOn = storedPulsesOn;
  s.writePending = writePending;
  s.intervalLeftS = (intervalLeft() + 999) / 1000;
  scheduler_suspend();
  s.flashLoaded = rtFlashLoaded;
  rtifOwnedSave(s.owned, s.rtNewer);
  for (int i = 0; i < MAX_TIMERS; i++) {
    s.timerVal[i] = timersStates[i].val;
    s.timerState[i] = timersStates[i].state;
  }
  s.functionSwitches = 0;
  for (int i = 0; i < DATA_FUNCTION_SWITCHES; i++)
    s.functionSwitches |= g_model.customSwitches[i].state << i;
  s.sessionTimer = sessionTimer;
  s.timeCumThr = s_timeCumThr;
  s.timeCum16ThrP = s_timeCum16ThrP;
  rtifLuaSave(s.luaOut, s.luaState);
  scheduler_resume();
  s.crc = stateCrc(s);
}

void rtStoreClear()
{
  rtNoInit.magic = 0;
  rtNoInit.boot.rfPins.set(0);
}

void rtSetRfPins(uint32_t pins) { rtNoInit.boot.rfPins.set(pins); }

void rtStoreEval()
{
  static bool safe;
  if (!safe && time_get_ms() >= SAFE_RUN_TIME) {
    safe = true;
    rtNoInit.boot.ignoreNvm.set(0);
    rtNoInit.boot.bootAttempts.set(0);
  }
  if (rtNoInit.bootId != rtStartCounter) storeStartCounter();
  evalFlash();

  const bool pulsesOn = arePulsesOn();
  if (storedPulsesOn && !pulsesOn) rtStoreState();
  if (markDue) {
    markDue = false;
    order(JOB_MARK);
  }

  const bool writeDue = isWriteDue();
  if ((storePending || writeDue) && !rtState && !rtStoreBusy()) {
    storeImages();
    rtStoreState();
    if (writeDue) {
      isRepeat = repeatWrite;
      repeatWrite = false;
      intervalMs = time_get_ms();
      intervalTime = RTIF_STORE_INTERVAL_S * 1000;
      writeTargets = writePending;
      order(JOB_WRITE);
    }
  } else if (!storePending && (pulsesOn != storedPulsesOn ||
                               time_get_ms() - stateMs >= STATE_PERIOD)) {
    rtStoreState();
  }
}

// ---- Start

// A board without a bootloader that sets it has a function of its own
__attribute__((weak)) uint8_t rtResetCause()
{
  const RtNoInitValue& cause = rtNoInit.boot.resetCause;
  return cause.valid() ? cause.value : RESET_POWER_ON;
}

static bool isBlockValid()
{
  return rtNoInit.magic == RT_NOINIT_MAGIC &&
         !memcmp(rtNoInit.buildId, RTIF_BUILD_ID, sizeof(rtNoInit.buildId)) &&
         rtNoInit.hdrCrc == headerCrc() && rtNoInit.image.crc == imageCrc();
}

// The newest valid one. Null: none
static const RtNoInitState* newestState(bool ofImages)
{
  const RtNoInitState* newest = nullptr;
  for (const RtNoInitState& s : rtNoInit.states)
    if (s.crc == stateCrc(s) &&
        (!ofImages || s.imageSeq == rtNoInit.image.seq) &&
        (!newest || isNewer(s.seq, newest->seq)))
      newest = &s;
  return newest;
}

static bool isStateOk(const RtNoInitState& s)
{
  for (int i = 0; i < OWNED_COUNT; i++) {
    const OwnedValue v = toOwnedValue(i, s.owned[i]);
    if (!ownedValueOk(v.field, v.idx, v.value)) return false;
  }
  for (uint8_t state : s.timerState)
    if (state > TMR_STOPPED) return false;
  return s.flashLoaded <= ALL_IMAGES;
}

// With RF on, without any check of the inputs
static bool continueRun()
{
  const RtNoInitState* s = newestState(true);
  const RtNoInitImage& image = rtNoInit.image;
  if (!s || !s->pulsesOn || !isStateOk(*s) ||
      !isValid(TARGET_MODEL, image.model) ||
      !isValid(TARGET_RADIO, image.radio))
    return false;
  memcpy(&g_model, image.model, sizeof(g_model));
  memcpy(&g_eeGeneral, image.radio, sizeof(g_eeGeneral));
  rtifActiveModelId = image.modelId;
  rtState = 0;
  rtFlashLoaded = s->flashLoaded;
  for (int i = 0; i < OWNED_COUNT; i++) writeOwned(g_model, i, s->owned[i]);
  rtifOwnedReset(s->rtNewer);
  for (int i = 0; i < MAX_TIMERS; i++) {
    timersStates[i].val = s->timerVal[i];
    timersStates[i].state = s->timerState[i];
  }
  for (int i = 0; i < DATA_FUNCTION_SWITCHES; i++)
    g_model.customSwitches[i].state = s->functionSwitches >> i & 1;
#if defined(FUNCTION_SWITCHES)
  // A switch that is on counts as pressed: a momentary one that was released
  // meanwhile goes off, and one that is still pressed does not change
  for (uint8_t i = 0; i < switchGetMaxSwitches(); i++)
    if (switchIsCustomSwitch(i) && g_model.cfsState(i))
      fsPreviousState |= 1u << i;
#endif
  g_model.sfPushState = 0;
  sessionTimer = s->sessionTimer;
  s_timeCumThr = s->timeCumThr;
  s_timeCum16ThrP = s->timeCum16ThrP;
  rtifLuaRestore(s->luaOut, s->luaState);
  stateSeq = s->seq;
  storedPulsesOn = true;
  logicalSwitchesInit(true);
  rtRestorePersistentSensors();
  return true;
}

static bool continues;
bool rtContinues() { return continues; }

static bool loadSlot(uint8_t target, void* image)
{
  bool rejected[2] = {};
  SlotInfo info;
  for (int i = newestSlot(target, info, rejected); i >= 0;
       i = newestSlot(target, info, rejected)) {
    if (target == TARGET_MODEL && info.superseded != NOT_PROGRAMMED) break;
    const uint32_t address = rtSlotAddress(target, i) + sizeof(RtSlot);
    if (flash->read(address, image, imageSize(target)) == 0 &&
        isValid(target, image)) {
      if (target == TARGET_MODEL) rtifActiveModelId = info.header.modelId;
      return true;
    }
    rejected[i] = true;
  }
  memset(image, 0, imageSize(target));
  return false;
}

static void loadSlots()
{
  if (!flash) return;
  uint8_t loaded = 0;
  if (loadSlot(TARGET_RADIO, &g_eeGeneral)) loaded |= 1 << TARGET_RADIO;
  if (loadSlot(TARGET_MODEL, &g_model)) loaded |= 1 << TARGET_MODEL;
  rtFlashLoaded = loaded;
  if (loaded & 1 << TARGET_RADIO) rtState = rtState & ~SUMMARY_NO_RADIO;
  if (loaded & 1 << TARGET_MODEL) rtState = rtState & ~SUMMARY_NO_MODEL;
  storePending = loaded == ALL_IMAGES;
}

static void startCold(bool useFlash)
{
  for (uint8_t i = 0; i < NUM_MODULES; i++) modulePortSetPower(i, false);
  rtSupplyOffMs = time_get_ms();
  // The start counter stays
  rtStoreClear();
  memset(&rtNoInit.image, 0, sizeof(rtNoInit) - offsetof(RtNoInit, image));
  if (useFlash) loadSlots();
  rtModelActivate();
  rtifOwnedReset(nullptr);
}

void rtStorageLoad()
{
  const bool powerOn = rtResetCause() & RESET_POWER_ON;
  flash = flashFindDriver(RTIF_STORE_ADDR);
  rtFlashErr = flashDead = !flash;
  const bool ignoreNvm = rtNoInit.boot.ignoreNvm.get();
  const bool blockValid = !powerOn && !ignoreNvm && isBlockValid();
  if (!powerOn) {
    rtStartCounter = rtNoInit.bootId + 1;
    storeStartCounter();
  }
  if (blockValid) {
    const RtNoInitState* s = newestState(false);
    if (s && s->writePending <= ALL_IMAGES &&
        s->intervalLeftS <= RTIF_STORE_INTERVAL_S) {
      writePending = s->writePending;
      intervalTime = s->intervalLeftS * 1000;
      intervalMs = pendingMs = time_get_ms();
    }
  }
  continues = blockValid && continueRun();
  if (!continues) startCold(!ignoreNvm);
  rtClearPushes(g_model.customFn);
  rtClearPushes(g_eeGeneral.customFn);
  loadCurves();
  updateMixCount();
  if (flash)
    task_create(&flashTaskId, flashTask, "flash", flashStack, FLASH_STACK_SIZE,
                FLASH_TASK_PRIO);
}
