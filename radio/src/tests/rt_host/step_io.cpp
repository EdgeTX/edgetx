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

#include "tests/rt_host/step_io.h"

#include <sys/socket.h>
#include <unistd.h>

#include "edgetx.h"
#include "hal/switch_driver.h"
#include "mixer_scheduler.h"
#include "os/sleep.h"
#include "os/time.h"
#include "rtif/rtif_proto.h"
#include "targets/simu/simulib.h"
#include "tasks/mixer_task.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rt_host/module_emu.h"
#include "tests/rt_host/os_stepped.h"
#include "usb_joystick.h"

StepIn stepIn;
std::vector<TestCall> stepCalls;
StepOut stepOut;

// ---- Inputs

uint16_t simuGetAnalog(uint8_t idx)
{
  return idx < STEP_ANALOGS ? stepIn.analogs[idx] : 0;
}

void stepApplyInputs()
{
  for (int i = 0; i < STEP_SWITCHES && i < switchGetMaxAllSwitches(); i++)
    simuSetSwitch(i, stepIn.switches[i] - 1);
  simuSetTxVoltage(stepIn.battery);
}

// ---- Clock

uint32_t timersGetMsTick() { return time_get_ms(); }
uint32_t timersGetUsTick() { return time_get_ms() * 1000; }
tmr10ms_t timersGet10msTick() { return g_tmr10ms; }

uint32_t mixerStartMs;
uint32_t mixerPeriodMs = MIXER_SCHEDULER_DEFAULT_PERIOD_US / 1000;

// The timer triggers the mixer at each multiple of its period
bool mixerSchedulerWaitForTrigger(uint8_t)
{
  do sleep_ms(mixerPeriodMs - time_get_ms() % mixerPeriodMs);
  while (time_get_ms() < mixerStartMs);
  return false;
}

// ---- Messages of the test

static bool receive(void* data, size_t len)
{
  return !len || recv(STDIN_FILENO, data, len, MSG_WAITALL) == (ssize_t)len;
}

bool stepReceive(std::vector<uint8_t>& rx)
{
  static std::vector<uint8_t> moduleRx[STEP_MODULES];
  if (!receive(&stepIn, sizeof(stepIn))) return false;
  rx.resize(rx.size() + stepIn.rxLen);
  stepCalls.resize(stepIn.callCount);
  if (!receive(rx.data() + rx.size() - stepIn.rxLen, stepIn.rxLen))
    return false;
  for (int i = 0; i < STEP_MODULES; i++) {
    moduleRx[i].resize(stepIn.moduleRxLen[i]);
    if (!receive(moduleRx[i].data(), moduleRx[i].size())) return false;
    moduleEmuReceive(i, moduleRx[i].data(), moduleRx[i].size());
  }
  return receive(stepCalls.data(), stepCalls.size() * sizeof(TestCall));
}

bool stepExecute(const TestCall& call)
{
  static const uint8_t units[] = {UNIT_RAW, UNIT_CELLS, UNIT_GPS_LATITUDE,
                                  UNIT_GPS_LONGITUDE, UNIT_DATETIME_YEAR};
  switch (call.type) {
    case TestCall::TELEM_VALUE:
      telemetryItems[call.index].setValue(g_model.telemetrySensors[call.index],
                                          call.value, units[call.part]);
      return true;
    case TestCall::TELEM_TEXT:
      telemetryItems[call.index].setValue(g_model.telemetrySensors[call.index],
                                          call.text);
      return true;
    case TestCall::TELEM_RSSI:
      RTIF_SET_TELEM_STREAMING(TELEMETRY_TIMEOUT10ms);
      telemetryData.rssi.set(call.value);
      return true;
    case TestCall::MIXER_PERIOD:
      mixerPeriodMs = call.value;
      return true;
    case TestCall::SET_BYTE:
      ((uint8_t*)(call.index == rtif::TARGET_MODEL
                      ? (void*)&g_model
                      : &g_eeGeneral))[call.value] = call.part;
      return true;
    case TestCall::RESTART:
      flightReset(false);
      for (int i = 0; i < TIMERS; i++) timerReset(i);
      customFunctionsReset();
      telemetryStart();  // its timer
      return true;
  }
  return false;
}

void stepTransmit(const void* data, size_t len)
{
  if (len) send(STDIN_FILENO, data, len, MSG_NOSIGNAL);
}

void stepJoystickReport()
{
  StepJoystick& out = stepOut.joystick;
  const usbReport_t desc = usbReportDesc();
  const usbReport_t report = usbReport();
  if (desc.size > sizeof(out.descriptor) || report.size > sizeof(out.report))
    steppedFail("the joystick needs more space");
  out.extMode = usbJoystickExtMode();
  memset(out.descriptor, 0, sizeof(out.descriptor));
  memset(out.report, 0, sizeof(out.report));
  out.descriptorLen = desc.size;
  memcpy(out.descriptor, desc.ptr, desc.size);
  out.reportLen = report.size;
  memcpy(out.report, report.ptr, report.size);
  out.reports++;
}

static void hash(uint32_t& h, int32_t value) { h = (h ^ value) * 16777619; }

static uint32_t sensorHash(TelemetryItem& item)
{
  uint32_t h = 2166136261;
  for (int32_t value : {item.value, item.valueMin, item.valueMax})
    hash(h, value);
  hash(h, item.isAvailable() + 2 * item.isOld());
  return h;
}

void stepAnswer(const std::vector<uint8_t>& tx)
{
  StepOut& out = stepOut;
  out.trace = steppedTrace();
  out.pulses = mixerTaskRunning();
  out.vbat = g_vbat100mV;
  out.trim = getTrimValue(0, 0);
  out.input = calibratedAnalogs[0];
  static_assert(STEP_TIMERS == TIMERS && STEP_CHANNELS == MAX_OUTPUT_CHANNELS &&
                STEP_SENSORS == MAX_TELEMETRY_SENSORS);
  for (int i = 0; i < STEP_TIMERS; i++) out.timers[i] = timersStates[i].val;
  for (int i = 0; i < STEP_CHANNELS; i++) out.channels[i] = channelOutputs[i];
  out.logicalSwitches = 0;
  for (int i = 0; i < MAX_LOGICAL_SWITCHES; i++)
    out.logicalSwitches |= (uint64_t)getSwitch(SWSRC_FIRST_LOGICAL_SWITCH + i)
                           << i;
  for (int i = 0; i < STEP_SENSORS; i++)
    out.sensors[i] = sensorHash(telemetryItems[i]);
  out.inactivity = inactivity.counter;
  out.txLen = tx.size();
  out.auxBaudrate = moduleEmuAuxBaudrate();
  ModuleEmu modules[STEP_MODULES];
  for (int i = 0; i < STEP_MODULES; i++) {
    modules[i] = moduleEmuAnswer(i);
    out.modules[i] = {(uint16_t)modules[i].sent.size(),
                      modules[i].baudrate,
                      modules[i].uarts,
                      modules[i].supply,
                      modules[i].bootStrap,
                      getModuleMode(i),
                      modules[i].frames};
  }
  stepTransmit(&out, sizeof(out));
  stepTransmit(tx.data(), tx.size());
  for (const ModuleEmu& module : modules)
    stepTransmit(module.sent.data(), module.sent.size());
}
