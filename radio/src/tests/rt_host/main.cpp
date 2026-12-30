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

// The RT firmware as a program for tests, see step_proto.h. This file has the
// board functions; the drivers come from the simulator.

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <vector>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "hal/rotary_encoder.h"
#include "hal/switch_driver.h"
#include "hal/usb_driver.h"
#include "hal/watchdog_driver.h"
#include "os/sleep.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_store.h"
#include "targets/simu/simulib.h"
#include "tasks/mixer_task.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rt_host/flash_emu.h"
#include "tests/rt_host/module_emu.h"
#include "tests/rt_host/os_stepped.h"
#include "tests/rt_host/step_io.h"
#include "tests/rt_host/test_images.h"
#include "usb_joystick.h"

extern const etx_hal_adc_driver_t simu_adc_driver;
void per5ms();

static StepIn& in = stepIn;
static std::vector<TestCall>& calls = stepCalls;
static StepOut& out = stepOut;
static TestData data;

// ---- Values from the test

uint32_t readKeys() { return in.keys; }
uint32_t readTrims() { return in.trims; }

// ---- Serial port of the link

static std::vector<uint8_t> rx;
static size_t rxPos;
static std::vector<uint8_t> tx;

static void* linkInit(void*, const etx_serial_init*) { return &rx; }
static bool linkTxCompleted(void*) { return in.uartIdle && tx.empty(); }

static void linkSend(void*, const uint8_t* data, uint32_t size)
{
  if (!linkTxCompleted(nullptr)) steppedFail("sends while the UART is busy");
  tx.assign(data, data + size);
}

static int linkGetByte(void* ctx, uint8_t* byte)
{
  if (rxPos == rx.size()) return 0;
  *byte = rx[rxPos++];
  return 1;
}

static const etx_serial_driver_t linkDriver = {
    .init = linkInit,
    .sendBuffer = linkSend,
    .txCompleted = linkTxCompleted,
    .getByte = linkGetByte,
};
const etx_serial_port_t rtifLinkPort = {"link", &linkDriver, nullptr, nullptr};
uint32_t boardLinkSeed() { return 0x12345678; }
void boardPattern(uint8_t pattern) { out.patterns[pattern]++; }

static uint32_t bridgeBytes;
void boardModuleBridge(bool on) { out.bridge = on; }
uint32_t boardModuleBridgeBytes() { return bridgeBytes; }

// ---- USB joystick

void usbJoystickStart() { usbJoystickSetup(); }
void usbJoystickSetup()
{
  out.joystick.setups++;
  if (setupUSBJoystick()) out.joystick.changes++;
}
void usbJoystickPoll() { out.joystick.polls++; }
void usbJoystickUpdate() { stepJoystickReport(); }

// ---- Watchdog

static bool watchdogRuns;
static uint32_t watchdogMs;  // last feed

void watchdogInit(unsigned int) { watchdogRuns = true; }
void watchdogReset() { watchdogMs = time_get_ms(); }

// ---- Messages of the test

static bool receive()
{
  rx.erase(rx.begin(), rx.begin() + rxPos);
  rxPos = 0;
  return stepReceive(rx);
}

static int16_t numValue(uint16_t raw)
{
  LimitNumVal v;
  v.rawValue = raw;
  return v.value;
}

static void fillData()
{
  static_assert(STEP_CHANNELS == MAX_OUTPUT_CHANNELS);
  for (int i = 0; i < STEP_CHANNELS; i++) {
    const LimitData& limit = g_model.limitData[i];
    data.limitMin[i] = numValue(limit.min);
    data.limitMax[i] = numValue(limit.max);
    data.limitCenter[i] = limit.ppmCenter;
    data.limitOffset[i] = numValue(limit.offset);
    data.failsafe[i] = g_model.failsafeChannels[i];
  }
  for (int i = 0; i < adcGetMaxCalibratedInputs(); i++) {
    const CalibData& calib = g_eeGeneral.calib[i];
    data.calib[i][0] = calib.mid;
    data.calib[i][1] = calib.spanNeg;
    data.calib[i][2] = calib.spanPos;
  }
  data.chkSum = g_eeGeneral.chkSum;
  for (int i = 0; i < STEP_MODULES; i++)
    data.bindStatus[i] = getMultiBindStatus(i);
  data.functionSwitches = 0;
  for (int i = 0; i < DATA_FUNCTION_SWITCHES; i++)
    data.functionSwitches |= g_model.customSwitches[i].state << i;
}

// ---- Memory that survives the end of the program

static const char* noInitPath;
static FlashEmuConfig flashConfig = {nullptr, STEP_FLASH_SIZE,
                                     0, 0, FlashEmuConfig::NONE, 0, 0,
                                     RTIF_STORE_ADDR};

static_assert(offsetof(RtNoInitBoot, ignoreNvm) == NOINIT_IGNORE &&
              offsetof(RtNoInitBoot, resetCause) == NOINIT_CAUSE &&
              offsetof(RtNoInit, magic) == NOINIT_MAGIC &&
              offsetof(RtNoInit, buildId) == NOINIT_BUILD_ID &&
              offsetof(RtNoInit, bootId) == NOINIT_BOOT_ID &&
              offsetof(RtNoInit, hdrCrc) == NOINIT_HDR_CRC &&
              offsetof(RtNoInit, image) == NOINIT_IMAGE &&
              offsetof(RtNoInitImage, model) == NOINIT_MODEL - NOINIT_IMAGE &&
              offsetof(RtNoInitImage, radio) == NOINIT_RADIO - NOINIT_IMAGE);
static_assert(offsetof(RtNoInit, states) == NOINIT_STATE &&
              sizeof(RtNoInitState) == NOINIT_STATE_SIZE &&
              sizeof(RtNoInit) == NOINIT_SIZE &&
              offsetof(RtNoInitState, pulsesOn) == STATE_PULSES_ON &&
              offsetof(RtNoInitState, writePending) == STATE_WRITE_PENDING &&
              offsetof(RtNoInitState, intervalLeftS) == STATE_INTERVAL &&
              offsetof(RtNoInitState, owned) == STATE_OWNED &&
              offsetof(RtNoInitState, timerState) == STATE_TIMER_STATE);
static_assert(offsetof(RtSlotHeader, modelId) == SLOT_MODEL_ID &&
              offsetof(RtSlotHeader, seq) == SLOT_SEQ &&
              offsetof(RtSlotHeader, len) == SLOT_LEN &&
              offsetof(RtSlot, crc) == SLOT_CRC &&
              offsetof(RtSlot, superseded) == SLOT_SUPERSEDED &&
              sizeof(RtSlot) == SLOT_IMAGE &&
              rtSlotSize(RTIMG_MODEL_SIZE) == SLOT_MODEL_SIZE &&
              rtSlotSize(RTIMG_RADIO_SIZE) == SLOT_RADIO_SIZE);

static void saveNoInit()
{
  if (!noInitPath) return;
  const int fd = open(noInitPath, O_WRONLY | O_CREAT, 0600);
  if (write(fd, &rtNoInit, sizeof(rtNoInit)) != sizeof(rtNoInit))
    steppedFail("cannot write the no-init file");
  close(fd);
}

// What the bootloader and the hardware do
static void startMemory(uint32_t cause)
{
  const int fd = open(noInitPath, O_RDONLY);
  if (fd >= 0) {
    if (read(fd, &rtNoInit, sizeof(rtNoInit)) != sizeof(rtNoInit))
      steppedFail("cannot read the no-init file");
    close(fd);
  }
  if (cause & RESET_POWER_ON) {
    rtNoInit.boot = {};
    rtNoInit.magic = 0;
  }
  if (cause) rtNoInit.boot.resetCause.set(cause);
  moduleEmuStart(rtNoInit.boot.rfPins.get());
}

struct Waiting {
  uint8_t point;
  int times;
  std::vector<TestCall> calls;
};
static std::vector<Waiting> waiting;

static void atPoint(uint8_t point);
void rtTestPoint(RtTestPoint point) { atPoint(point); }
static_assert((int)TEST_POINT_STORE == TestCall::POINT_STORE &&
              (int)TEST_POINT_FLASH_END == TestCall::POINT_FLASH_END);

// The block for the protocols of a Multi module, see CMakeLists.txt
static bool noMemory;
extern "C" void* __real_malloc(size_t size);
extern "C" void* __wrap_malloc(size_t size)
{
  return noMemory && size == 4096 ? nullptr : __real_malloc(size);
}

static void execute(const TestCall& call)
{
  static const char* const tasks[] = {"mixer", "timer", "menus", "link"};
  if (stepExecute(call)) return;
  switch (call.type) {
    case TestCall::POPUP:
      rtifPopup((RtifPopupMsgId)call.index);
      break;
    case TestCall::AUDIO_EVENT:
      for (int i = 0; i < call.value; i++) audioEvent(call.index);
      break;
    case TestCall::MODULE_TYPE:
      if (call.index == INTERNAL_MODULE)
        g_eeGeneral.internalModule = call.value;
      g_model.moduleData[call.index].type = call.value;
      g_model.moduleData[call.index].subType = call.part;
      break;
    case TestCall::MODULE_MODE:
      setModuleMode(call.index, (ModuleSettingsMode)call.value);
      break;
    case TestCall::BIND_STATUS:
      setMultiBindStatus(call.index, call.value);
      break;
    case TestCall::SET_TRIM:
      setTrimValue(0, call.index, call.value);
      break;
    case TestCall::SET_LIMITS: {
      LimitData& limit = g_model.limitData[call.index];
      limit.min = call.value;
      limit.max = -call.value - 1;
      limit.ppmCenter = call.value + 2;
      break;
    }
    case TestCall::SET_FAILSAFE:
      g_model.failsafeChannels[call.index] = call.value;
      break;
    case TestCall::TRAINER:
      setTestTrainer(call.value);
      break;
    case TestCall::BEEP_MODE:
      g_eeGeneral.beepMode = call.value;
      break;
    case TestCall::STATE:
      rtState = call.value;
      break;
    case TestCall::SET_CHECKSUM:
      g_eeGeneral.chkSum = call.value;
      break;
    case TestCall::TRAINER_MODE:
      g_model.trainerData.mode = call.value;
      break;
    case TestCall::BRIDGE_BYTES:
      bridgeBytes += call.value;
      break;
    case TestCall::STOP_UART:
      moduleEmuStop(call.index);
      break;
    case TestCall::STOP_PULSES:
      pulsesStop();
      rtSupplyOffMs = time_get_ms();
      break;
    case TestCall::BLOCK_TASK:
      steppedBlock(tasks[call.index], call.value);
      break;
    case TestCall::SET_FIELD:
      setTestField((TestField)call.part, call.index, call.value);
      break;
    case TestCall::PATCH:
      if (call.index == RTIF_TARGET_MODEL)
        rtifPatch(RTIF_TARGET_MODEL, (uint8_t*)&g_model + call.value,
                  call.part);
      else
        rtifPatch(RTIF_TARGET_RADIO, (uint8_t*)&g_eeGeneral + call.value,
                  call.part);
      break;
    case TestCall::DISCOVER:
      allowNewSensors = true;
      for (int i = call.index; i < call.index + call.value; i++)
        setTelemetryValue(PROTOCOL_TELEMETRY_FRSKY_SPORT, 0x5100 + i, 1, 2, i,
                          0, 0);
      break;
    case TestCall::NO_SENSORS:
      for (TelemetrySensor& sensor : g_model.telemetrySensors)
        memclear(sensor.label, sizeof(sensor.label));
      break;
    case TestCall::TEST_STATE:
      setTestState();
      break;
    case TestCall::FLASH:
      flashConfig.eraseMs = call.index + call.value;
      flashConfig.programMs = call.part;
      flashEmuConfigure(flashConfig);
      break;
    case TestCall::FLASH_FAULT:
      flashConfig.fault = (FlashEmuConfig::Fault)call.index;
      flashConfig.faultAt = call.part;
      flashConfig.hangMs = call.value;
      flashEmuConfigure(flashConfig);
      break;
    case TestCall::RESET:
      NVIC_SystemReset();
    case TestCall::NO_MEMORY:
      noMemory = call.value;
      break;
    case TestCall::SLEEP:
      sleep_ms(call.value);
      break;
    case TestCall::AT_POINT:
      break;  // see executeCalls()
    case TestCall::READ_IMAGES:
      out.hasImages = true;
      break;
    case TestCall::READ:
      out.hasData = true;
      break;
  }
}

static void executeCalls(const std::vector<TestCall>& calls)
{
  for (size_t i = 0; i < calls.size(); i++) {
    if (calls[i].type == TestCall::AT_POINT) {
      waiting.push_back({calls[i].index, calls[i].value,
                         {calls.begin() + i + 1, calls.end()}});
      return;
    }
    execute(calls[i]);
  }
}

static void atPoint(uint8_t point)
{
  for (size_t i = 0; i < waiting.size(); i++) {
    if (waiting[i].point != point || --waiting[i].times) continue;
    out.pointsReached++;
    const std::vector<TestCall> calls = waiting[i].calls;
    executeCalls(calls);
  }
}

static void answer()
{
  out.startupHold = startupHold;
  out.uiLink = uiLink;
#if defined(HAPTIC)
  out.vibrator = haptic.busy();
#endif
  out.timerTaskMs = rtTimerTaskMs;
  out.eventsDropped = rtEventsDropped;
  out.messagesDropped = rtMsgsDropped;
  out.flashOps = flashEmuOperations();
  stepAnswer(tx);
  if (out.hasData) {
    fillData();
    stepTransmit(&data, sizeof(data));
  }
  if (out.hasImages) {
    static_assert(sizeof(g_eeGeneral) == STEP_RADIO_SIZE &&
                  sizeof(g_model) == STEP_MODEL_SIZE);
    stepTransmit(&g_eeGeneral, sizeof(g_eeGeneral));
    stepTransmit(&g_model, sizeof(g_model));
    const uint32_t crcs[] = {rtif::rtImageCrc(g_eeGeneral),
                             rtif::rtImageCrc(g_model)};
    stepTransmit(crcs, sizeof(crcs));
  }
  out.hasData = false;
  out.hasImages = false;
  tx.clear();
}

[[noreturn]] void NVIC_SystemReset()
{
  out.resetRequested = true;
  saveNoInit();
  answer();
  _exit(0);
}

// ---- Board functions without an effect

static const uint32_t uid[3] = {1, 2, 3};
const uint32_t* const cpu_uid = uid;
bool simuInitDone;

void boardInit() { switchInit(); }
void boardOff() {}
uint32_t pwrCheck() { return e_power_on; }
bool pwrPressed() { return false; }
bool pwrOffPressed() { return false; }
void pwrInit() {}
void pwrOn() {}
void pwrOff() {}
void hapticOn(uint32_t) {}
void hapticOff() {}
void pollKeys() {}
rotenc_t rotaryEncoderGetValue() { return 0; }
int usbPlugged() { return 0; }
void delay_ms(uint32_t) {}
void delay_us(uint16_t) {}
void watchdogSuspend(unsigned int) {}

bool simuLocalTime(time_t t, struct tm* tm) { return gmtime_r(&t, tm); }
time_t simuLocalTimeToEpoch(struct tm* tm) { return timegm(tm); }
void rtcInit() {}
void rtcGetTime(struct gtm*) {}
uint16_t rtcGetTimeMs(struct gtm*) { return 0; }
void rtcDriverSetTime(const struct gtm*) {}
int32_t rtcGetCalibration() { return 0; }
void rtcSetCalibration(int32_t) {}
gtime_t rtcGetCalibrationRef() { return 0; }
void rtcSetCalibrationRef(gtime_t) {}
void rtcClearCalibrationRef() {}

// Usage: rt-host [--build <name> | <no-init file> <flash file> <cause>]
// The files keep their content for the next start. Flash file "-": the board
// has no flash driver. Cause: RtResetCause, 0: the block does not contain it.
// With --build no task runs. The calls only change the test image and read it.
int main(int argc, char** argv)
{
  adcInit(&simu_adc_driver);
  if (argc == 3 && !strcmp(argv[1], "--build")) {
    if (!loadTestImage(argv[2])) steppedFail("unknown image");
    while (receive()) {
      for (const TestCall& call : calls) execute(call);
      answer();
    }
    return 0;
  }
  if (argc == 4) {
    noInitPath = argv[1];
    flashConfig.path = argv[2];
    startMemory(atoi(argv[3]));
  }
  if (!flashConfig.path || strcmp(flashConfig.path, "-")) {
    flashEmuOpen(flashConfig);
    flashEmuHook = [] { atPoint(TestCall::POINT_BEFORE_OP); };
    flashRegisterDriver(RTIF_STORE_ADDR, STEP_FLASH_SIZE, &flashEmu);
  }
  g_tmr10ms = 1;  // special functions take 0 as "never"
  simuMain();
  while (receive()) {
    stepApplyInputs();
    executeCalls(calls);
    if (time_get_ms() % 5 == 0) per5ms();
    steppedRun();
    out.watchdogReset =
        watchdogRuns && time_get_ms() - watchdogMs >= WDG_DURATION;
    if (out.watchdogReset) saveNoInit();
    answer();
    if (out.watchdogReset) return 0;
  }
  saveNoInit();
  return 0;
}
