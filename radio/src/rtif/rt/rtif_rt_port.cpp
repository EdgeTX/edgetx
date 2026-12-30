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

// The passthrough port, the boot mode and the bridge of a module. Housekeeping
// opens and ends them. The link task moves the bytes of the port and may only
// go from PORT_OPEN to PORT_CLOSING.

#include <string.h>

#include "edgetx.h"
#include "hal/module_port.h"
#include "os/task.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "tasks/mixer_task.h"
#include "trainer.h"

using namespace rtif;

#define OPENING_TIME 500  /*ms*/
#define IDLE_TIME 60000   /*ms*/
#define STUCK_TIME 300    /*ms*/
#define PATTERN_TIME 2000 /*ms*/

// Written by housekeeping
static uint8_t openOps;    // what is open, 1 << OP_*
static uint8_t openingOp;  // the module is without supply until it opens, or 0
static uint8_t takenModule;
static uint8_t openSession;
static uint32_t openingMs;
static uint32_t patternMs;
static uint32_t baudrate;

volatile uint8_t rtTakenModules;
volatile uint32_t rtSupplyOffMs;

// ---- Data of the port. Used while the scheduler is suspended, except rxData,
// which only the link task uses.

enum PortState : uint8_t { PORT_CLOSED, PORT_OPEN, PORT_CLOSING };

static volatile uint8_t portState;
static etx_module_state_t* port;
static volatile uint32_t activityMs;  // last byte in either direction

static uint8_t txData[2 * MAX_PAYLOAD];  // ring
static uint16_t txFirst;
static uint16_t txCount;
static uint8_t block[64] __DMA __ALIGNED(4);  // the UART sends it
static bool blockStarted;                     // it may be finished
static uint32_t blockMs;

static uint8_t rxData[MAX_PAYLOAD];
static uint8_t rxCount;

static bool isSent()
{
  return modulePortGetSerialDrv(port->tx)->txCompleted(
      modulePortGetCtx(port->tx));
}

bool rtifPortWrite(const void* data, uint8_t len)
{
  bool ok = true;
  scheduler_suspend();
  if (portState == PORT_OPEN) {
    ok = txCount + len <= (int)sizeof(txData);
    for (uint8_t i = 0; ok && i < len; i++)
      txData[(txFirst + txCount++) % sizeof(txData)] =
          ((const uint8_t*)data)[i];
  }
  scheduler_resume();
  return ok;
}

void rtifPortClose()
{
  scheduler_suspend();
  if (portState == PORT_OPEN) portState = PORT_CLOSING;
  scheduler_resume();
}

static void sendBlock(uint32_t now)
{
  if (blockStarted && !isSent()) return;
  blockStarted = txCount > 0;
  if (!blockStarted) return;
  uint8_t len = 0;
  for (; len < sizeof(block) && txCount; len++, txCount--) {
    block[len] = txData[txFirst];
    txFirst = (txFirst + 1) % sizeof(txData);
  }
  modulePortGetSerialDrv(port->tx)->sendBuffer(modulePortGetCtx(port->tx),
                                               block, len);
  blockMs = now;
  activityMs = now;
}

void rtifPortPoll(Link& link, bool fifoEmpty)
{
  scheduler_suspend();
  if (portState == PORT_CLOSED) {
    rxCount = 0;
  } else {
    const uint32_t now = time_get_ms();
    sendBlock(now);
    const int len = modulePortGetSerialDrv(port->rx)->copyRxBuffer(
        modulePortGetCtx(port->rx), rxData + rxCount, sizeof(rxData) - rxCount);
    if (len > 0) {
      rxCount += len;
      activityMs = now;
    }
  }
  scheduler_resume();
  // One message at a time, so that events are not delayed
  if (rxCount && fifoEmpty && link.send(MSG_PASSTHRU_DATA, rxData, rxCount))
    rxCount = 0;
}

static bool openPort()
{
  const etx_serial_init params = {
      .baudrate = baudrate,
      .encoding = ETX_Encoding_8N1,
      .direction = ETX_Dir_TX_RX,
      .polarity = ETX_Pol_Normal,
  };
  port = modulePortInitSerial(
      takenModule,
      takenModule == INTERNAL_MODULE ? ETX_MOD_PORT_UART : ETX_MOD_PORT_SPORT,
      &params, false);
  if (!port) return false;
  txCount = 0;
  blockStarted = false;
  portState = PORT_OPEN;
  return true;
}

static void closePort()
{
  scheduler_suspend();
  if (portState != PORT_CLOSED) modulePortDeInit(port);
  portState = PORT_CLOSED;
  scheduler_resume();
}

// The last byte is still on the line when the UART reports the end
static bool isPortFinished()
{
  static bool wasSent;
  scheduler_suspend();
  const bool sent = portState == PORT_CLOSING && !txCount && isSent();
  const bool stuck = portState != PORT_CLOSED && blockStarted &&
                     time_get_ms() - blockMs >= STUCK_TIME && !isSent();
  scheduler_resume();
  const bool finished = sent && wasSent;
  wasSent = sent;
  return finished || stuck;
}

// ---- Checks

static bool isTrainerInModuleBay()
{
  return currentTrainerMode == TRAINER_MODE_MASTER_CPPM_EXTERNAL_MODULE ||
         currentTrainerMode == TRAINER_MODE_MASTER_SBUS_EXTERNAL_MODULE;
}

static Status checkPort(uint8_t module, uint32_t baud)
{
#if defined(RTIF_PASSTHRU_BAUDS)
  static constexpr uint32_t BAUDS[] = {RTIF_PASSTHRU_BAUDS};
  static_assert(
      [] {
        for (uint32_t b : BAUDS)
          if (b < MAX_PAYLOAD * 10 * 1000 / 300) return false;
        return true;
      }(),
      "a full message takes more than 300 ms");
  if (module >= NUM_MODULES) return STATUS_EINVAL;
  for (uint32_t b : BAUDS)
    if (b == baud) return STATUS_OK;
  return STATUS_EINVAL;
#else
  return STATUS_UNSUPPORTED;
#endif
}

static void setBootStrap(bool on)
{
  const etx_module_t* module = modulePortGetModuleDescription(INTERNAL_MODULE);
  if (module && module->set_bootcmd) module->set_bootcmd(on);
}

Status rtifPortCheck(uint8_t op, uint8_t module, uint32_t baud)
{
  if (op == OP_PASSTHROUGH) return checkPort(module, baud);
  if (op == OP_BRIDGE) {
#if !defined(RTIF_MODULE_BRIDGE)
    return STATUS_UNSUPPORTED;
#endif
  }
  if (op == OP_MODULE_BOOT) {
    const etx_module_t* m = modulePortGetModuleDescription(INTERNAL_MODULE);
    if (!m || !m->set_bootcmd) return STATUS_UNSUPPORTED;
  }
  return STATUS_OK;
}

bool rtifPortBusy(uint8_t op, uint8_t module)
{
  if (op < OP_PASSTHROUGH) return false;  // a reboot ends everything
  uint8_t ops = openOps;
  if (portState == PORT_CLOSING) ops &= ~(1 << OP_PASSTHROUGH);
  // Only these two together with the boot mode, which has to be first
  if (op == OP_BRIDGE || (op == OP_PASSTHROUGH && module == INTERNAL_MODULE))
    ops &= ~(1 << OP_MODULE_BOOT);
  return ops || (op == OP_PASSTHROUGH && module == EXTERNAL_MODULE &&
                 isTrainerInModuleBay());
}

// ---- Open and end

static void setOpen(uint8_t op)
{
  openOps |= 1 << op;
  activityMs = time_get_ms();
  patternMs = activityMs - PATTERN_TIME;
}

static void setBridge(bool on)
{
#if defined(RTIF_MODULE_BRIDGE)
  boardModuleBridge(on);
#endif
}

bool rtifPortBegin(uint8_t op, const PassthruOpen& open, uint8_t session)
{
  openSession = session;
  if (op == OP_BRIDGE) {
    setBridge(true);
    setOpen(op);
    return true;
  }
  const uint8_t module = open.port;  // else 0, the internal module
  takenModule = module;
  baudrate = open.baud;
  rtTakenModules = 1 << module;
  rtRestartPending = rtRestartPending & ~(1 << module);
  // The mixer may still be sending to this module
  mixerTaskLock();
  mixerTaskUnlock();
  pulsesStopModule(module);
  modulePortSetPower(module, false);
  openingOp = op;
  openingMs = activityMs = time_get_ms();
  return false;
}

Status rtifPortOpen()
{
  if (time_get_ms() - openingMs < OPENING_TIME) return RTIF_RESULT_LATER;
  if (openingOp == OP_PASSTHROUGH) {
    if (!openPort()) return STATUS_CANCELLED;
  } else {
    setBootStrap(true);
  }
  modulePortSetPower(takenModule, true);
  setOpen(openingOp);
  openingOp = 0;
  return STATUS_OK;
}

void rtifPortEnd()
{
  closePort();
  if (openOps & 1 << OP_BRIDGE) setBridge(false);
  if (rtTakenModules) {
    modulePortSetPower(takenModule, false);
    rtSupplyOffMs = time_get_ms();
    if (takenModule == INTERNAL_MODULE) setBootStrap(false);
    // First the restart: the mixer must not see the module free
    rtRestartPending = rtRestartPending | rtTakenModules;
    rtTakenModules = 0;
  }
  openOps = 0;
  openingOp = 0;
}

bool rtifPortUses(uint8_t op) { return openingOp == op || openOps & 1 << op; }

void rtifPortEval(bool confirming)
{
  if (!openOps) return;
  const uint32_t now = time_get_ms();
#if defined(RTIF_MODULE_BRIDGE)
  static uint32_t bridgeBytes;
  if (bridgeBytes != boardModuleBridgeBytes()) {
    bridgeBytes = boardModuleBridgeBytes();
    activityMs = now;
  }
#endif
  if (!uiLink || openSession != rtifSession || isPortFinished() ||
      now - activityMs >= IDLE_TIME) {
    rtifPortEnd();
    return;
  }
  if (!confirming && now - patternMs >= PATTERN_TIME) {
    patternMs = now;
    boardPattern(PATTERN_MODULE_OPEN);
  }
}
