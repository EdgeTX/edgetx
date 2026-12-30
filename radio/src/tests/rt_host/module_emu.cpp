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

#include "tests/rt_host/module_emu.h"

#include <deque>

#include "board.h"
#include "dataconstants.h"
#include "hal/module_port.h"
#include "pulses/pulses.h"
#include "telemetry/telemetry.h"
#include "tests/rt_host/os_stepped.h"
#if defined(PCBAX12)
#include "targets/ax12/rt_module.h"
#endif

#if defined(RTIF_ROLE_RT)
#include "rtif/rt/rtif_rt.h"
#endif

#define RX_BUFFER_SIZE 512

struct Uart {
  uint32_t baudrate;  // 0: closed
  std::deque<uint8_t> rx;
  std::deque<uint8_t> tx;  // not sent yet
  uint32_t sentBits;       // of the first byte in tx, times 1000
  void (*onIdle)(void*);   // only the AX12 has it, see crossfire_irq.h
  void* idleParam;
};

struct Module {
  Uart uart;
  Uart sport;
  ModuleEmu state;
  bool stopped;
};
static Module modules[NUM_MODULES];

static void* uartInit(void* hw_def, const etx_serial_init* params)
{
#if defined(PCBAX12)
  const Module& bay = modules[EXTERNAL_MODULE];
  const Uart& internal = modules[INTERNAL_MODULE].uart;
  if (!rtModuleMayOpen(hw_def == &internal ? INTERNAL_MODULE : EXTERNAL_MODULE))
    return nullptr;
  // As targets/common/arm/at32: both modules have the same UART. Only a Multi
  // module has another one, to send.
  if ((hw_def != &bay.uart && (internal.baudrate || bay.sport.baudrate)) ||
      (params->encoding != ETX_Encoding_8N1 &&
       params->encoding != ETX_Encoding_8E2))
    return nullptr;
#endif
  Uart& uart = *(Uart*)hw_def;
  if (uart.baudrate) steppedFail("opens a UART that is open");
  uart = {params->baudrate, {}, {}, 0, nullptr, nullptr};
  return &uart;
}

// What is not sent yet is lost
static void uartDeinit(void* ctx) { *(Uart*)ctx = {}; }

// As the DMA: the last byte is still on the line
static bool uartTxCompleted(void* ctx) { return ((Uart*)ctx)->tx.size() <= 1; }

static void uartSendBuffer(void* ctx, const uint8_t* data, uint32_t size)
{
  if (!uartTxCompleted(ctx)) steppedFail("sends while the UART is busy");
#if defined(PCBAX12)
  if (!(ctx == &modules[EXTERNAL_MODULE].uart ? rtMultiPasses(data, size)
                                              : rtModulePasses(data, size)))
    return;
#endif
  Uart& uart = *(Uart*)ctx;
  uart.tx.insert(uart.tx.end(), data, data + size);
  for (Module& m : modules)
    if (&uart == &m.uart || &uart == &m.sport) m.state.frames++;
}

static int uartCopyRxBuffer(void* ctx, uint8_t* buf, uint32_t len)
{
  Uart& uart = *(Uart*)ctx;
  uint32_t n = 0;
  for (; n < len && !uart.rx.empty(); n++) {
    buf[n] = uart.rx.front();
    uart.rx.pop_front();
  }
#if defined(PCBAX12)
  rtModuleReceived(buf, n);
#endif
  return n;
}

static int uartGetByte(void* ctx, uint8_t* byte)
{
  return uartCopyRxBuffer(ctx, byte, 1);
}

static int uartGetBufferedBytes(void* ctx) { return ((Uart*)ctx)->rx.size(); }

static void uartClearRxBuffer(void* ctx) { ((Uart*)ctx)->rx.clear(); }

static void uartSetIdleCb(void* ctx, void (*onIdle)(void*), void* param)
{
  Uart& uart = *(Uart*)ctx;
  uart.onIdle = onIdle;
  uart.idleParam = param;
}

static const etx_serial_driver_t uartDriver = {
    .init = uartInit,
    .deinit = uartDeinit,
    .sendBuffer = uartSendBuffer,
    .txCompleted = uartTxCompleted,
    .getByte = uartGetByte,
    .getBufferedBytes = uartGetBufferedBytes,
    .copyRxBuffer = uartCopyRxBuffer,
    .clearRxBuffer = uartClearRxBuffer,
    .setIdleCb = uartSetIdleCb,
};

static void send(Uart& uart, std::vector<uint8_t>& sent)
{
  uart.sentBits += uart.baudrate;
  for (; uart.sentBits >= 10000 && !uart.tx.empty(); uart.sentBits -= 10000) {
    sent.push_back(uart.tx.front());
    uart.tx.pop_front();
  }
  if (uart.tx.empty()) uart.sentBits = 0;
}

static void receive(Uart& uart, const uint8_t* data, size_t size)
{
  if (!uart.baudrate) return;
  while (size-- && uart.rx.size() < RX_BUFFER_SIZE) uart.rx.push_back(*data++);
}

void moduleEmuReceive(int module, const uint8_t* data, size_t size)
{
  Module& m = modules[module];
  if (!m.stopped) {
    send(m.uart, m.state.sent);
    send(m.sport, m.state.sent);
  }
  if (!size) return;
  receive(m.uart, data, size);
  receive(m.sport, data, size);
  // The interrupt at the end of a frame
  for (const Uart* uart : {&m.uart, &m.sport})
    if (uart->onIdle) return uart->onIdle(uart->idleParam);
  // Without a callback
  const etx_proto_driver_t* drv = pulsesGetModuleDriver(module)->drv;
  if (drv && drv->processFrame) telemetryFrameTrigger_ISR(module, drv);
}

ModuleEmu moduleEmuAnswer(int module)
{
  Module& m = modules[module];
  m.state.baudrate = m.uart.baudrate ? m.uart.baudrate : m.sport.baudrate;
  m.state.uarts = !!m.uart.baudrate + !!m.sport.baudrate;
  ModuleEmu answer = m.state;
  m.state.sent.clear();
  return answer;
}

void moduleEmuStart(uint32_t pins)
{
  for (int i = 0; i < NUM_MODULES; i++) modules[i].state.supply = pins >> i & 1;
}

void moduleEmuStop(int module) { modules[module].stopped = true; }

// ---- Ports of the board

static const etx_module_port_t internalPorts[] = {{
    .port = ETX_MOD_PORT_UART,
    .type = ETX_MOD_TYPE_SERIAL,
    .dir_flags = ETX_MOD_DIR_TX_RX | ETX_MOD_FULL_DUPLEX,
    .drv = {.serial = &uartDriver},
    .hw_def = &modules[INTERNAL_MODULE].uart,
    .set_inverted = nullptr,
}};

#if defined(RTIF_ROLE_RT)
// The first serial port of the radio settings
static Uart auxUart;
static const etx_serial_port_t auxPort = {"AUX1", &uartDriver, &auxUart,
                                          nullptr};
const etx_serial_port_t* auxSerialGetPort(int port)
{
#if defined(PCBAX12)
  return nullptr;
#else
  return port == SP_AUX1 ? &auxPort : nullptr;
#endif
}
uint32_t moduleEmuAuxBaudrate() { return auxUart.baudrate; }
#else
uint32_t moduleEmuAuxBaudrate() { return 0; }  // the simulator has the port
static void rtSetRfPins(uint32_t) {}
#endif

static void setInverted(uint8_t) {}

static const etx_module_port_t externalPorts[] = {
    {
        .port = ETX_MOD_PORT_UART,
        .type = ETX_MOD_TYPE_SERIAL,
#if defined(PCBAX12)
        .dir_flags = ETX_MOD_DIR_TX,
#else
        .dir_flags = ETX_MOD_DIR_TX_RX | ETX_MOD_FULL_DUPLEX,
#endif
        .drv = {.serial = &uartDriver},
        .hw_def = &modules[EXTERNAL_MODULE].uart,
        .set_inverted = setInverted,
    },
    {
        .port = ETX_MOD_PORT_SPORT,
        .type = ETX_MOD_TYPE_SERIAL,
        .dir_flags = ETX_MOD_DIR_TX_RX,
        .drv = {.serial = &uartDriver},
        .hw_def = &modules[EXTERNAL_MODULE].sport,
        .set_inverted = nullptr,
    },
};

template <int module>
static void setPower(uint8_t on)
{
#if defined(PCBAX12)
  rtModuleSupply(on);
#endif
  modules[module].state.supply = on;
#if defined(PCBAX12)
  // They drive the same line
  if (modules[INTERNAL_MODULE].state.supply &&
      modules[EXTERNAL_MODULE].state.supply)
    steppedFail("both modules have supply");
#endif
  uint32_t pins = 0;
  for (int i = 0; i < NUM_MODULES; i++) pins |= modules[i].state.supply << i;
  rtSetRfPins(pins);
}

static void setBootStrap(uint8_t on)
{
  modules[INTERNAL_MODULE].state.bootStrap = on;
}

static const etx_module_t internalModule = {
    .ports = internalPorts,
    .set_pwr = setPower<INTERNAL_MODULE>,
    .set_bootcmd = setBootStrap,
    .n_ports = DIM(internalPorts),
};

static const etx_module_t externalModule = {
    .ports = externalPorts,
    .set_pwr = setPower<EXTERNAL_MODULE>,
    .set_bootcmd = nullptr,
    .n_ports = DIM(externalPorts),
};

BEGIN_MODULES()
  &internalModule,
  &externalModule,
END_MODULES()

// ---- Trainer connections and the heartbeat of the module bay: none

bool trainer_dsc_available() { return false; }
void trainer_init_dsc_out() {}
void trainer_init_dsc_in() {}
void trainer_stop_dsc() {}
bool is_trainer_dsc_connected() { return false; }
void trainer_init_module_cppm() {}
void trainer_stop_module_cppm() {}
