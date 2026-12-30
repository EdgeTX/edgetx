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

#include "targets/simu/rt_host_port.h"

#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>

#include "hal/adc_driver.h"
#include "hal/key_driver.h"
#include "hal/switch_driver.h"
#include "myeeprom.h"
#include "os/time.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_port.h"
#include "targets/simu/simulib.h"

// The RT must not run faster than this to make up for lost time
constexpr uint32_t MAX_STEPS_BEHIND = 50;
constexpr uint32_t RESTART_MS = 1000;

extern int8_t switchesStates[];
extern bool keysStates[];
extern bool trimsStates[];
uint16_t evalChkSum();

RtHostStep rtHostStep = rtHostProcessStep;
std::vector<TestCall> rtHostCalls;
StepOut rtHostOut;
std::vector<uint8_t> rtHostModuleRx[STEP_MODULES];
std::vector<uint8_t> rtHostModuleTx[STEP_MODULES];
RtHostImages rtHostImages;
unsigned rtHostStarts;
std::string rtHostMemory;

static pid_t pid = -1;
static int fd = -1;
static uint32_t startMs;
static uint32_t nextMs;            // of the next step
static std::vector<uint8_t> toRt;  // for the next step
static std::vector<uint8_t> toUi;
static size_t toUiPos;

// ---- The program

void rtHostKill()
{
  if (pid <= 0) return;  // kill(-1) would go to all processes of the user
  // First, because the program saves its memory when the socket is closed
  kill(pid, SIGKILL);
  waitpid(pid, nullptr, 0);
  close(fd);
  fd = -1;
  pid = -1;
}

static void startProgram()
{
  rtHostKill();
  startMs = time_get_ms();
  const char* path = getenv("RT_HOST");
  const std::string noInit = rtHostMemory + "/noinit";
  const std::string cause =
      std::to_string(rtHostOut.resetRequested  ? STEP_SOFTWARE
                     : rtHostOut.watchdogReset ? STEP_WATCHDOG
                                               : STEP_POWER_ON);
  rtHostOut = {};
  int fds[2];
  if (!path || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds)) return;
  rtHostStarts++;
  pid = fork();
  if (pid == 0) {
    dup2(fds[1], STDIN_FILENO);
    dup2(open("/dev/null", O_WRONLY), STDOUT_FILENO);  // debug output
    if (rtHostMemory.empty())
      execl(path, path, nullptr);
    else
      execl(path, path, noInit.c_str(), cause.c_str(), nullptr);
    _exit(127);
  }
  if (pid < 0) {
    close(fds[0]);
    close(fds[1]);
    return;
  }
  close(fds[1]);
  fd = fds[0];
}

static bool receive(void* data, size_t len)
{
  return !len || recv(fd, data, len, MSG_WAITALL) == (ssize_t)len;
}

static StepIn inputs()
{
  StepIn in = {};
  in.uartIdle = true;
  in.battery = 80;
  for (int i = 0; i < std::min<int>(adcGetMaxCalibratedInputs(), STEP_ANALOGS);
       i++)
    in.analogs[i] = std::min<uint16_t>(simuGetAnalog(i), 4095);
  for (int i = 0; i < std::min<int>(switchGetMaxSwitches(), STEP_SWITCHES); i++)
    in.switches[i] = switchesStates[i] + 1;
  for (int i = 0; i < MAX_KEYS; i++) in.keys |= (uint32_t)keysStates[i] << i;
  for (int i = 0; i < keysGetMaxTrims() * 2; i++)
    in.trims |= (uint32_t)trimsStates[i] << i;
  return in;
}

void rtHostProcessStep(const std::vector<uint8_t>& rx, std::vector<uint8_t>& tx)
{
  if (fd < 0) {
    if (time_get_ms() - startMs < RESTART_MS) return;
    startProgram();
    if (fd < 0) return;
  }
  StepIn in = inputs();
  in.rxLen = rx.size();
  in.callCount = rtHostCalls.size();
  for (int i = 0; i < STEP_MODULES; i++)
    in.moduleRxLen[i] = rtHostModuleRx[i].size();
  send(fd, &in, sizeof(in), MSG_NOSIGNAL);
  if (!rx.empty()) send(fd, rx.data(), rx.size(), MSG_NOSIGNAL);
  for (std::vector<uint8_t>& bytes : rtHostModuleRx) {
    if (!bytes.empty()) send(fd, bytes.data(), bytes.size(), MSG_NOSIGNAL);
    bytes.clear();
  }
  if (!rtHostCalls.empty())
    send(fd, rtHostCalls.data(), rtHostCalls.size() * sizeof(TestCall),
         MSG_NOSIGNAL);
  rtHostCalls.clear();
  if (receive(&rtHostOut, sizeof(rtHostOut))) {
    tx.resize(rtHostOut.txLen);
    bool ok = receive(tx.data(), tx.size());
    for (int i = 0; i < STEP_MODULES && ok; i++) {
      rtHostModuleTx[i].resize(rtHostOut.modules[i].txLen);
      ok = receive(rtHostModuleTx[i].data(), rtHostModuleTx[i].size());
    }
    if (ok) {
      if (!rtHostOut.hasImages) return;
      static_assert(sizeof(rtHostImages) ==
                    STEP_RADIO_SIZE + STEP_MODEL_SIZE + 2 * sizeof(uint32_t));
      if (receive(&rtHostImages, sizeof(rtHostImages))) return;
    }
  }
  tx.clear();
  rtHostKill();  // it has ended, the next step starts it again
}

void rtHostDemoStep(const std::vector<uint8_t>& rx, std::vector<uint8_t>& tx)
{
  static uint32_t ms;
  if (++ms % 500 == 0) {
    const int n = ms / 500;
    TestCall rssi = {};
    rssi.type = TestCall::TELEM_RSSI;
    rssi.value = 70 + n % 20;
    TestCall sensor = {};
    sensor.type = TestCall::TELEM_VALUE;
    sensor.value = n % 200;
    rtHostCalls = {rssi, sensor};
    sensor.index = 1;
    sensor.value = 50 - n % 100;
    rtHostCalls.push_back(sensor);
  }
  rtHostProcessStep(rx, tx);
}

std::string rtHostStatus()
{
  using rtif::uiLink;
  using rtif::UiLink;
  if (uiLink.peer() == UiLink::PEER_OTHER_BUILD) return "different firmware";
  if (uiLink.peer() != UiLink::PEER_UP || uiLink.lost()) return "no connection";
  return g_eeGeneral.chkSum == evalChkSum() ? "connected" : "not calibrated";
}

// ---- rtif_ui_port.h

void rtPortOpen()
{
  toRt.clear();
  toUi.clear();
  toUiPos = 0;
  nextMs = time_get_ms();
  startProgram();
}

void rtPortClose() { rtHostKill(); }

size_t rtPortRead(uint8_t* data, size_t size)
{
  const uint32_t nowMs = time_get_ms();
  if (nowMs - nextMs > MAX_STEPS_BEHIND) nextMs = nowMs;
  while (toUiPos == toUi.size()) {
    if (nextMs == nowMs) return 0;
    nextMs++;
    toUi.clear();
    toUiPos = 0;
    const std::vector<uint8_t> rx = std::move(toRt);
    toRt.clear();
    rtHostStep(rx, toUi);
  }
  const size_t len = std::min(size, toUi.size() - toUiPos);
  std::copy_n(toUi.begin() + toUiPos, len, data);
  toUiPos += len;
  return len;
}

void rtPortWrite(const uint8_t* data, size_t len)
{
  toRt.assign(data, data + len);
}

bool rtPortTxIdle() { return toRt.empty(); }
