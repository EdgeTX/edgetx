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

// The commands of the UI. On an unsplit radio, menus and Lua run in the menus
// task. On the RT that task is housekeeping, so it executes the commands: the
// functions then need no other locks than there.

#include <string.h>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "hal/usb_driver.h"
#include "os/task.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"
#include "switches.h"
#include "tasks/mixer_task.h"
#include "telemetry/telemetry.h"
#include "telemetry/telemetry_sensors.h"

using namespace rtif;

// ---- Queue. The entries from firstCmd on have been executed (executedCmds of
// them), the others wait. cmdCount is as large as the number of requests that
// the UI can have open.

struct CmdEntry {
  uint8_t session;
  uint8_t status;  // result
  uint8_t cmd[sizeof(CmdTelemValue)];
};

static CmdEntry cmds[5];  // written by both tasks, each its own entries
static uint8_t firstCmd;  // written by the link task, read by housekeeping
static volatile uint8_t cmdCount;      // written by the link task
static volatile uint8_t executedCmds;  // written by both

bool rtifQueueCmd(const void* cmd, uint8_t len)
{
  if (cmdCount == DIM(cmds)) return false;
  scheduler_suspend();
  CmdEntry& e = cmds[(firstCmd + cmdCount) % DIM(cmds)];
  e.session = rtifSession;
  memcpy(e.cmd, cmd, len);
  cmdCount = cmdCount + 1;
  scheduler_resume();
  return true;
}

bool rtifCmdsPending() { return executedCmds < cmdCount; }

bool rtifTakeResult(CmdResult& result)
{
  bool valid = false;
  while (executedCmds && !valid) {
    scheduler_suspend();
    const CmdEntry& e = cmds[firstCmd];
    result = {e.cmd[offsetof(Cmd, token)], e.status};
    valid = e.session == rtifSession && e.status != RTIF_RESULT_LATER;
    firstCmd = (firstCmd + 1) % DIM(cmds);
    cmdCount = cmdCount - 1;
    executedCmds = executedCmds - 1;
    scheduler_resume();
  }
  return valid;
}

// ---- States that end with the UI: module mode, calibration

#define RANGE_CHECK_TIME 60000 /*ms*/
#define CALIB_TIME 120000      /*ms*/

static uint32_t rangeCheckMs[NUM_MODULES];  // start of the range check

// With everything that the menus do around it
static void changeModuleMode(uint8_t module, ModuleSettingsMode mode)
{
  mixerTaskLock();
  setModuleMode(module, mode);
#if defined(MULTIMODULE)
  if (isModuleMultimodule(module))
    setMultiBindStatus(module, mode == MODULE_MODE_BIND ? MULTI_BIND_INITIATED
                                                        : MULTI_BIND_NONE);
#endif
#if defined(AFHDS2)
  if (isModuleAFHDS2A(module)) resetPulsesAFHDS2();
#endif
  mixerTaskUnlock();
  rangeCheckMs[module] = time_get_ms();
}

// The RT itself sets some of the other modes. They stay.
static void endModuleMode(uint8_t module)
{
  const ModuleSettingsMode mode = getModuleMode(module);
  if (mode != MODULE_MODE_BIND && mode != MODULE_MODE_RANGECHECK) return;
  changeModuleMode(module, MODULE_MODE_NORMAL);
  if (mode == MODULE_MODE_BIND && isModuleDSMP(module))
    rtRestartPending = rtRestartPending | 1 << module;
}

// potsConfig and chkSum change only when the new calibration is stored
static CalibData previousCalib[DIM(g_eeGeneral.calib)];
static uint32_t calibMs;  // time of the last step

static void abortCalib()
{
  if (!menuCalibrationState) return;
  mixerTaskLock();
  memcpy(g_eeGeneral.calib, previousCalib, sizeof(previousCalib));
  menuCalibrationState = CALIB_STEP_START;
  mixerTaskUnlock();
  rtConfigChanged(RTIF_TARGET_RADIO, CONFIG_OTHER);
}

void rtifMergeCalib(RadioCoreData& to)
{
  if (!menuCalibrationState) return;
  memcpy(previousCalib, to.calib, sizeof(previousCalib));
  memcpy(to.calib, g_eeGeneral.calib, sizeof(to.calib));
}

void rtifStoredCalib(RadioCoreData& copy)
{
  if (menuCalibrationState)
    memcpy(copy.calib, previousCalib, sizeof(previousCalib));
}

static void measureCalib()
{
  if (menuCalibrationState == CALIB_STEP_MIDPOINT)
    adcCalibSetMidPoint();
  else if (menuCalibrationState == CALIB_STEP_MOVE_STICKS)
    adcCalibSetMinMax();
}

static void endStates()
{
  const uint32_t now = time_get_ms();
  if (!uiLink || now - calibMs >= CALIB_TIME) abortCalib();
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    if (!uiLink || (getModuleMode(i) == MODULE_MODE_RANGECHECK &&
                    now - rangeCheckMs[i] >= RANGE_CHECK_TIME))
      endModuleMode(i);
  }
}

// ---- Confirmation. The keys of the radio must confirm dangerous commands.
// Only housekeeping changes the request. The messages about it have one place
// each: housekeeping fills it while it is empty, the link task empties it.

#define CONFIRM_TIME_S 10
#define CONFIRM_HOLD_TIME 1000 /*ms*/
#define PATTERN_PERIOD 2000    /*ms*/
#define REBOOT_WAIT_TIME 300   /*ms*/
#define REBOOT_LIMIT 950       /*ms*/

static enum {
  CONFIRM_NONE,
  CONFIRM_WAIT_RELEASE,  // the keys were pressed before the request
  CONFIRM_WAIT_PRESS,
  CONFIRM_PRESSED,  // executed at once, except during a model switch
  CONFIRM_OPENING,  // confirmed, the module is still without supply
} confirmState;
static struct {
  uint8_t op;
  uint8_t token;
  uint8_t session;
  uint32_t startMs;
  uint32_t pressedMs;  // the right keys are pressed since then
  uint32_t patternMs;
  PassthruOpen open;  // only of OP_PASSTHROUGH
} request;

static volatile uint8_t announcedOp;  // of EV_CONFIRM_REQ, 0: empty
static struct {
  uint8_t op;
  uint8_t token;
  uint8_t session;
  uint8_t status;
} done;
static volatile uint8_t doneParts;  // to be sent. 1: event, 2: result

volatile uint32_t rtifMaskedKeys;
volatile bool rtifRebooting;
static volatile uint32_t rebootMs;

void rtifReboot()
{
  if (rtifRebooting) return;
  rebootMs = time_get_ms();
  rtifRebooting = true;
}

bool rtifConfirmPending() { return confirmState != CONFIRM_NONE; }

bool rtifSendConfirm(Link& link)
{
  // Only an old one: housekeeping can store a new request at any time
  if (announcedOp && request.session != rtifSession) announcedOp = 0;
  if (announcedOp) {
    const EvConfirmReq e = {announcedOp, CONFIRM_TIME_S};
    if (!link.send(MSG_EV_CONFIRM_REQ, &e, sizeof(e))) return false;
    announcedOp = 0;
  }
  if (doneParts && done.session != rtifSession) doneParts = 0;
  if (doneParts & 1) {
    const EvConfirmDone e = {done.op, done.status};
    if (link.send(MSG_EV_CONFIRM_DONE, &e, sizeof(e)))
      doneParts = doneParts & ~1;
  }
  if (doneParts & 2) {
    const CmdResult r = {done.token, done.status};
    if (link.reply(MSG_CMD_RESULT, &r, sizeof(r))) doneParts = doneParts & ~2;
  }
  return !doneParts;
}

static void endConfirm(Status status)
{
  confirmState = CONFIRM_NONE;
  done = {request.op, request.token, request.session, status};
  doneParts = 3;
}

static Status cancelConfirm()
{
  if (confirmState == CONFIRM_OPENING) rtifPortEnd();
  if (confirmState) endConfirm(STATUS_CANCELLED);
  return STATUS_OK;
}

// Ends also what is still opening
static void closePort()
{
  if (confirmState == CONFIRM_OPENING)
    cancelConfirm();
  else
    rtifPortEnd();
}

void rtifCloseModule(uint8_t module)
{
  if (rtTakenModules & 1 << module) closePort();
}

static Status switchOff(uint8_t op)
{
  const Status status = rtifPortCheck(op, 0, 0);
  if (!status && rtifPortUses(op)) closePort();
  return status;
}

// Asks for the keys if the request is possible
static Status requestConfirm(uint8_t op, const CmdEntry& e)
{
  PassthruOpen open = {};
  if (op == OP_PASSTHROUGH) memcpy(&open, e.cmd + 1, sizeof(open));
  const Status status = rtifPortCheck(op, open.port, open.baud);
  if (status) return status;
  if (!uiLink) return STATUS_PRECONDITION;
  if (confirmState == CONFIRM_OPENING || rtifPortBusy(op, open.port))
    return STATUS_EBUSY;
  if (confirmState || doneParts) {
    cancelConfirm();
    return STATUS_EBUSY;
  }
  const uint32_t now = time_get_ms();
  request = {op, e.cmd[offsetof(Cmd, token)], e.session, now,
             0,  now - PATTERN_PERIOD,        open};
  confirmState = CONFIRM_WAIT_RELEASE;
  rtifMaskedKeys = RTIF_CONFIRM_KEYS;
  announcedOp = op;
  return RTIF_RESULT_LATER;
}

static void executeRequest()
{
  if (request.op >= OP_PASSTHROUGH) {
    if (rtifPortBusy(request.op, request.open.port))
      endConfirm(STATUS_EBUSY);
    else if (rtifPortBegin(request.op, request.open, request.session))
      endConfirm(STATUS_OK);
    else
      confirmState = CONFIRM_OPENING;
    return;
  }
  endConfirm(STATUS_OK);
  rtifReboot();
}

static bool isWaitingForKeys()
{
  return confirmState == CONFIRM_WAIT_RELEASE ||
         confirmState == CONFIRM_WAIT_PRESS;
}

static void evalConfirm()
{
  const uint32_t now = time_get_ms();
  const uint32_t keys = readKeys();
  if (!isWaitingForKeys() && !(keys & RTIF_CONFIRM_KEYS)) rtifMaskedKeys = 0;
  if (!confirmState) return;
  if (request.session != rtifSession) {
    if (confirmState == CONFIRM_OPENING) rtifPortEnd();
    confirmState = CONFIRM_NONE;  // the new session does not know it
    return;
  }
  if (confirmState == CONFIRM_OPENING) {
    const Status status = uiLink ? rtifPortOpen() : STATUS_CANCELLED;
    if (status == STATUS_CANCELLED)
      cancelConfirm();
    else if (status == STATUS_OK)
      endConfirm(STATUS_OK);
    return;
  }
  const bool pressed = confirmState == CONFIRM_PRESSED;
  if (!uiLink ||
      (!pressed && now - request.startMs >= CONFIRM_TIME_S * 1000)) {
    cancelConfirm();
    return;
  }
  if (!pressed && now - request.patternMs >= PATTERN_PERIOD) {
    static const uint8_t patterns[] = {
        0,  // by OP_*
        PATTERN_CONFIRM_UPDATE,
        PATTERN_CONFIRM_REBOOT,
        PATTERN_CONFIRM_PASSTHROUGH,
        PATTERN_CONFIRM_BRIDGE,
        PATTERN_CONFIRM_BRIDGE,
    };
    request.patternMs += PATTERN_PERIOD;
    boardPattern(patterns[request.op]);
  }
  if (!pressed && keys != RTIF_CONFIRM_KEYS) {
    confirmState = CONFIRM_WAIT_PRESS;
    request.pressedMs = now;
  } else if (confirmState == CONFIRM_WAIT_PRESS &&
             now - request.pressedMs >= CONFIRM_HOLD_TIME) {
    confirmState = CONFIRM_PRESSED;
  }
  if (confirmState == CONFIRM_PRESSED && !rtModelSwitching) executeRequest();
}

static void evalReboot()
{
  if (!rtifRebooting) return;
  const uint32_t time = time_get_ms() - rebootMs;
  if (!rtifRebootReady && time < REBOOT_WAIT_TIME) return;
  if (rtStoreBusy() && time < REBOOT_LIMIT) return;
  rtStoreClear();
  NVIC_SystemReset();
}

// ---- Commands. Each returns its result.

static Status setMode(const CmdSetModuleMode& c)
{
  const ModuleData& data = g_model.moduleData[c.module];
  switch (c.mode) {
    case MODULE_MODE_NORMAL:
      break;
    case MODULE_MODE_BIND:
      // Only as in Pxx2Pulses::setupBindFrame(), the others need the UI
      if (isModulePXX2(c.module) && data.type != MODULE_TYPE_XJT_LITE_PXX2 &&
          (data.type != MODULE_TYPE_ISRM_PXX2 ||
           data.subType == MODULE_SUBTYPE_ISRM_PXX2_ACCESS))
        return STATUS_UNSUPPORTED;
      // fall through
    case MODULE_MODE_RANGECHECK:
      if (!uiLink) return STATUS_PRECONDITION;
      break;
    default:
      return STATUS_UNSUPPORTED;
  }
#if defined(MULTIMODULE)
  // The end of the scan sets the mode NORMAL
  if (isModuleMultimodule(c.module) && isMultiModeScanning(c.module))
    return c.mode == MODULE_MODE_NORMAL ? STATUS_OK : STATUS_EBUSY;
#endif
  rtifCloseModule(c.module);
  changeModuleMode(c.module, (ModuleSettingsMode)c.mode);
  return STATUS_OK;
}

static Status calibrate(uint8_t step)
{
  if (step == CALIB_STEP_START) {
    abortCalib();
    return STATUS_OK;
  }
  if (step != menuCalibrationState + 1) return STATUS_PRECONDITION;
  if (step == CALIB_STEP_MIDPOINT) {
    if (!uiLink) return STATUS_PRECONDITION;
    memcpy(previousCalib, g_eeGeneral.calib, sizeof(previousCalib));
  }
  calibMs = time_get_ms();
  if (step == CALIB_STEP_STORE) {
    adcCalibStore();
    menuCalibrationState = CALIB_STEP_START;
  } else {
    menuCalibrationState = step;
    measureCalib();
  }
  return STATUS_OK;
}

static Status restartLater(uint8_t module)
{
  if (!mixerTaskRunning()) return STATUS_PRECONDITION;
  rtifCloseModule(module);
  rtRestartPending = rtRestartPending | 1 << module;
  return STATUS_OK;
}

static Status resetGlobalTimer(uint8_t type)
{
  // The UI resets globalTimer
  if (type <= GLOBAL_TIMER_SESSION) sessionTimer = 0;
  if (type == GLOBAL_TIMER_ALL || type == GLOBAL_TIMER_THROTTLE)
    s_timeCumThr = 0;
  if (type == GLOBAL_TIMER_ALL || type == GLOBAL_TIMER_THROTTLE_PCT)
    s_timeCum16ThrP = 0;
  return STATUS_OK;
}

static Status setTelemValue(const CmdTelemValue& c)
{
  TelemetrySensor& sensor = g_model.telemetrySensors[c.idx];
  if (!sensor.isAvailable() || sensor.type != TELEM_TYPE_CUSTOM ||
      sensor.id != c.id || sensor.subId != c.subId ||
      !(sensor.isSameInstance(PROTOCOL_TELEMETRY_LUA, c.instance) ||
        g_model.ignoreSensorIds))
    return STATUS_PRECONDITION;
  telemetryItems[c.idx].setValue(sensor, c.value, c.unit, c.prec);
  return STATUS_OK;
}

static Status setStickySwitch(const CmdStickyLs& c)
{
  // As in luaSetStickySwitch()
  const bool full = luaSetStickySwitchBuffer.write(c.on << 7 | 1 << 6 | c.idx);
  return full ? STATUS_EBUSY : STATUS_OK;
}

static Status trimOp(uint8_t op, uint8_t ch)
{
  if (!mixerTaskRunning()) return STATUS_PRECONDITION;  // it would start it
  switch (op) {
    case TRIM_OP_TRIMS_TO_OFFSET:
      copyTrimsToOffset(ch);
      break;
    case TRIM_OP_MOVE_TRIMS:
      moveTrimsToOffsets();
      break;
    case TRIM_OP_STICKS_TO_OFFSET:
      copySticksToOffset(ch);
      break;
    case TRIM_OP_MIN_MAX_TO_OUTPUTS:
      copyMinMaxToOutputs(ch);
      break;
  }
  return STATUS_OK;
}

static Status captureFailsafe(uint8_t module)
{
  // Without pulses the channels are not calculated
  if (!mixerTaskRunning()) return STATUS_PRECONDITION;
  setCustomFailsafe(module);
  SEND_FAILSAFE_NOW(module);
  return STATUS_OK;
}

static void resetFlight(uint8_t check)
{
  mixerTaskLock();
  flightReset(check);
  mixerTaskUnlock();
}

static Status execute(const CmdEntry& e)
{
  const uint8_t* cmd = e.cmd;
  const uint8_t arg = cmd[offsetof(CmdOneArg, arg)];
  switch (cmd[offsetof(Cmd, cmdId)]) {
    case CMD_REBOOT:
      // No target has a loader
      return arg == REBOOT_LOADER ? STATUS_UNSUPPORTED
                                  : requestConfirm(OP_REBOOT, e);
    case CMD_CONFIRM_CANCEL:
      return cancelConfirm();
    case MSG_PASSTHRU_OPEN:
      return requestConfirm(OP_PASSTHROUGH, e);
    case CMD_BRIDGE:
      return arg ? requestConfirm(OP_BRIDGE, e) : switchOff(OP_BRIDGE);
    case CMD_MODULE_BOOT:
      return arg ? requestConfirm(OP_MODULE_BOOT, e)
                 : switchOff(OP_MODULE_BOOT);
    case CMD_TIMER: {
      CmdTimer c;
      memcpy(&c, cmd, sizeof(c));
      if (c.op == TIMER_OP_RESET)
        timerReset(c.idx);
      else
        timerSet(c.idx, c.value);
      return STATUS_OK;
    }
    case CMD_FLIGHT_RESET:
      resetFlight(arg);
      return STATUS_OK;
    case CMD_RESET_GLOBAL_TIMER:
      return resetGlobalTimer(arg);
    case CMD_TELEM:
      if (arg == TELEM_OP_RESET_ALL)
        telemetryReset();
      else
        telemetryItems[cmd[offsetof(CmdTelem, idx)]].clear();
      return STATUS_OK;
    case CMD_DISCOVER_SENSORS:
      allowNewSensors = arg;
      return STATUS_OK;
    case CMD_TELEM_VALUE: {
      CmdTelemValue c;
      memcpy(&c, cmd, sizeof(c));
      return setTelemValue(c);
    }
    case CMD_STICKY_LS: {
      CmdStickyLs c;
      memcpy(&c, cmd, sizeof(c));
      return setStickySwitch(c);
    }
    case CMD_STARTUP_ACK:
      rtStartupAck(arg);
      return STATUS_OK;
    case CMD_SET_MODULE_MODE: {
      CmdSetModuleMode c;
      memcpy(&c, cmd, sizeof(c));
      return setMode(c);
    }
    case CMD_TRIM_OP:
      return trimOp(arg, cmd[offsetof(CmdTrimOp, ch)]);
    case CMD_FAILSAFE_CAPTURE:
      return captureFailsafe(arg);
    case CMD_RESTART_MODULE:
      return restartLater(arg);
    case CMD_CALIB:
      return calibrate(arg);
    default:
      return STATUS_UNSUPPORTED;
  }
}

// ---- Housekeeping

volatile bool rtifRestartingModule;

// One in each period, because it takes 200 ms
static void restartOneModule()
{
  if (!mixerTaskRunning()) return;
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    if (!(rtRestartPending & 1 << i)) continue;
    rtifRestartingModule = true;
    mixerTaskStop();
    rtStoreState();
    rtRestartPending = rtRestartPending & ~(1 << i);
    restartModule(i);
    rtifRestartingModule = false;
    return;
  }
}

static void executeCmds()
{
  while (executedCmds < cmdCount) {
    scheduler_suspend();
    CmdEntry& e = cmds[(firstCmd + executedCmds) % DIM(cmds)];
    scheduler_resume();
    e.status = execute(e);
    scheduler_suspend();
    executedCmds = executedCmds + 1;
    scheduler_resume();
  }
}

void rtHousekeeping()
{
  rtifEvalUi();
  endStates();
  if (!rtModelSwitching) {
    executeCmds();
    if (rtFlightResetPending) {
      rtFlightResetPending = false;
      resetFlight(1);
    }
  }
  measureCalib();
  evalConfirm();
  rtifPortEval(isWaitingForKeys());
  evalReboot();
  if (!rtModelSwitching) {
    restartOneModule();
    rtEvalStartup();
  }
  rtifEvalSync();
#if defined(RT_USB_JOYSTICK)
  usbJoystickPoll();
#endif
  rtStoreEval();
}
