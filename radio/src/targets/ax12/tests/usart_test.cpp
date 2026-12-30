/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

// Host test of the AT32 UART driver with registers in RAM: the values
// that a full duplex port writes, and that a half duplex port turns the line
// only when the last byte is out.
// Built by run.sh together with at32_usart_driver.cpp.

#include <stdint.h>
#include <stdio.h>

#include <string>

#include "at32_usart_driver.h"

usart_type usartStub[4];
dma_channel_type dmaStub[2][7];
crm_type crmStub;

static constexpr gpio_t PB10 = 0x10;  // data line, TX of the full duplex port
static constexpr gpio_t PB11 = 0x11;  // direction, RX of the full duplex port

static usart_type& U = *USART3;
static dma_channel_type& txDma = dmaStub[0][1];
static dma_channel_type& rxDma = dmaStub[0][2];

static int failures;
static std::string calls;  // of the pins and the NVIC since the last look
static bool irqOn;

// Each call of a pin is noted with CTRL1 and "s" if the TX DMA runs already
static void note(const char* name, gpio_t pin)
{
  char text[64];
  snprintf(text, sizeof(text), "%s PB%u %x%s; ", name, (unsigned)pin - 6,
           (unsigned)U.ctrl1, (txDma.ctrl & 1) ? " s" : "");
  calls += text;
}

void gpio_init(gpio_t pin, gpio_mode_t mode, gpio_speed_t)
{
  note(mode == GPIO_IN ? "in" : mode == GPIO_IN_PU ? "pullup"
       : mode == GPIO_OUT ? "out" : "?", pin);
}
void gpio_init_af(gpio_t pin, gpio_af_t, gpio_speed_t speed)
{
  note(speed == GPIO_PIN_SPEED_HIGH ? "uart fast" : "uart", pin);
}
void gpio_set(gpio_t pin) { note("high", pin); }
void gpio_clear(gpio_t pin) { note("low", pin); }

void NVIC_SetPriority(IRQn_Type irq, uint32_t priority)
{
  calls += "prio " + std::to_string(irq) + "=" + std::to_string(priority) + "; ";
}
void NVIC_EnableIRQ(IRQn_Type)
{
  irqOn = true;
  calls += "irq on; ";
}
void NVIC_DisableIRQ(IRQn_Type)
{
  irqOn = false;
  calls += "irq off; ";
}
void NVIC_ClearPendingIRQ(IRQn_Type) { calls += "irq clear; "; }
uint32_t NVIC_GetEnableIRQ(IRQn_Type) { return irqOn; }

static void check(const char* name, uint32_t value, uint32_t expected)
{
  if (value == expected) return;
  printf("FAIL %s: 0x%x, expected 0x%x\n", name, (unsigned)value,
         (unsigned)expected);
  failures++;
}

static void checkCalls(const char* name, const char* expected)
{
  if (calls != expected) {
    printf("FAIL %s:\n  %s\nexpected\n  %s\n", name, calls.c_str(), expected);
    failures++;
  }
  calls.clear();
}

static void reset()
{
  for (auto& u : usartStub) u = {};
  for (auto& d : dmaStub)
    for (auto& ch : d) ch = {};
  crmStub = {};
  calls.clear();
  irqOn = false;
  U.sts.value = USART_TDBE_FLAG | USART_TDC_FLAG;  // after a reset
}

static uint8_t rxBuffer[64];
static const uint8_t frame[] = {0xC8, 4, 0x28, 0, 0xEA, 0x54};

static at32_usart_t port()
{
  at32_usart_t p = {};
  p.USARTx = USART3;
  p.txGPIO = PB10;
  p.rxGPIO = PB11;
  p.IRQn = USART3_IRQn;
  p.IRQ_Prio = 5;
  p.txDMA = &txDma;
  p.rxDMA = &rxDma;
  return p;
}

static constexpr etx_serial_init params = {
    400000, ETX_Encoding_8N1, ETX_Dir_TX_RX, ETX_Pol_Normal};

static int idles;
static at32_usart_errors errors;

static void isr(const at32_usart_t& p)
{
  etx_serial_callbacks_t cb = {};
  cb.on_idle = [](void*) { idles++; };
  at32_usart_isr(&p, &cb, &errors);
}

// The values in this function were taken from the driver without half duplex
static void fullDuplex()
{
  reset();
  const at32_usart_t p = port();

  check("full: init", at32_usart_init(&p, &params), 1);
  checkCalls("full: pins of init", "pullup PB11 0; uart fast PB10 0; ");
  check("full: APB1EN", crmStub.apb1en, 1u << 18);
  check("full: APB1RST", crmStub.apb1rst, 0);
  check("full: DMA1 clock", crmStub.ahben_bit.dma1en, 1);
  check("full: BAUDR", U.baudr, 300);
  check("full: CTRL1", U.ctrl1, 0x200C);
  check("full: CTRL2", U.ctrl2, 0);
  check("full: CTRL3", U.ctrl3, 0x80);

  at32_usart_init_rx_dma(&p, rxBuffer, sizeof(rxBuffer));
  at32_usart_set_idle_irq(&p, 1);
  checkCalls("full: interrupts", "prio 39=5; irq on; prio 39=5; irq on; ");
  check("full: RX DMA", rxDma.ctrl, 0xA1);
  check("full: RX DMA count", rxDma.dtcnt, sizeof(rxBuffer));
  check("full: RX DMA from", rxDma.paddr, (uint32_t)(uintptr_t)&U.dt);
  check("full: RX DMA to", rxDma.maddr, (uint32_t)(uintptr_t)rxBuffer);
  check("full: CTRL1 idle", U.ctrl1, 0x201C);
  check("full: CTRL3 receive", U.ctrl3, 0xC1);

  check("full: free", at32_usart_tx_completed(&p), 1);
  at32_usart_send_buffer(&p, frame, sizeof(frame));
  checkCalls("full: pins of send", "");
  check("full: TX DMA", txDma.ctrl, 0x3091);
  check("full: TX DMA count", txDma.dtcnt, sizeof(frame));
  check("full: TX DMA to", txDma.paddr, (uint32_t)(uintptr_t)&U.dt);
  check("full: TX DMA from", txDma.maddr, (uint32_t)(uintptr_t)frame);
  check("full: CTRL1 sending", U.ctrl1, 0x201C);
  check("full: CTRL3 sending", U.ctrl3, 0xC1);
  check("full: busy", at32_usart_tx_completed(&p), 0);

  // completed as soon as the DMA is done, TDC does not matter
  txDma.dtcnt = 0;
  U.sts.value = USART_TDBE_FLAG;
  check("full: completed", at32_usart_tx_completed(&p), 1);

  idles = 0;
  errors = {};
  U.sts.value = USART_TDBE_FLAG | USART_TDC_FLAG | USART_IDLEF_FLAG |
                USART_ROERR_FLAG;
  isr(p);
  checkCalls("full: pins of the interrupt", "");
  check("full: idle callback", idles, 1);
  check("full: overrun", errors.ore, 1);
  check("full: CTRL1 after the interrupt", U.ctrl1, 0x201C);
  check("full: CTRL3 after the interrupt", U.ctrl3, 0xC1);
  check("full: STS written", U.sts.writes, 0);

  at32_usart_deinit(&p);
  checkCalls("full: deinit", "irq off; irq clear; in PB11 201c; in PB10 201c; ");
  check("full: TX DMA off", txDma.ctrl, 0);
  check("full: RX DMA off", rxDma.ctrl, 0);
  check("full: clock off", crmStub.apb1en, 0);
}

static void open(const at32_usart_t& p)
{
  reset();
  check("half: init", at32_usart_init(&p, &params), 1);
  at32_usart_init_rx_dma(&p, rxBuffer, sizeof(rxBuffer));
  at32_usart_set_idle_irq(&p, 1);
}

static void halfDuplex()
{
  at32_usart_t p = port();
  p.half_duplex = true;

  open(p);
  checkCalls("half: init",
             "low PB11 0; out PB11 0; pullup PB10 0; "
             "prio 39=5; irq on; prio 39=5; irq on; ");
  check("half: CTRL1 receiving", U.ctrl1, 0x2014);
  check("half: CTRL3", U.ctrl3, 0xC9);
  check("half: free", at32_usart_tx_completed(&p), 1);

  // the line is turned before the DMA starts, with the receiver off
  at32_usart_send_buffer(&p, frame, sizeof(frame));
  const char* const TURN = "high PB11 2018; uart fast PB10 2018; ";
  checkCalls("half: send", TURN);
  check("half: CTRL1 sending", U.ctrl1, 0x2058);
  check("half: CTRL3 sending", U.ctrl3, 0xC9);
  check("half: old TDC cleared", U.sts, USART_TDBE_FLAG);
  check("half: TX DMA", txDma.ctrl, 0x3091);
  check("half: TX DMA count", txDma.dtcnt, sizeof(frame));
  check("half: busy", at32_usart_tx_completed(&p), 0);

  // a late DMA: the line is empty, but there are bytes left
  txDma.dtcnt = 2;
  U.sts.value = USART_TDBE_FLAG | USART_TDC_FLAG;
  isr(p);
  checkCalls("half: bytes left", "");
  check("half: CTRL1 with bytes left", U.ctrl1, 0x2058);
  check("half: TDC cleared", U.sts, USART_TDBE_FLAG);
  check("half: busy with bytes left", at32_usart_tx_completed(&p), 0);

  // the last byte is still on the line: another interrupt changes nothing, no
  // new frame starts
  txDma.dtcnt = 0;
  isr(p);
  check("half: busy with the last byte", at32_usart_tx_completed(&p), 0);
  at32_usart_send_buffer(&p, frame, sizeof(frame));
  checkCalls("half: last byte", "");
  check("half: no new frame", txDma.dtcnt, 0);
  check("half: CTRL1 with the last byte", U.ctrl1, 0x2058);

  U.sts.value = USART_TDBE_FLAG | USART_TDC_FLAG;
  isr(p);
  checkCalls("half: all sent", "pullup PB10 2010 s; low PB11 2010 s; ");
  check("half: CTRL1 receiving again", U.ctrl1, 0x2014);
  check("half: completed", at32_usart_tx_completed(&p), 1);

  // the next frame
  at32_usart_send_buffer(&p, frame, sizeof(frame));
  checkCalls("half: next frame", TURN);
  check("half: next frame, CTRL1", U.ctrl1, 0x2058);

  // closed in the middle of it
  at32_usart_deinit(&p);
  checkCalls("half: deinit", "irq off; irq clear; in PB11 2058; in PB10 2058; ");
  check("half: TX DMA off", txDma.ctrl, 0);
  check("half: RX DMA off", rxDma.ctrl, 0);
  check("half: clock off", crmStub.apb1en, 0);

  // cannot only send, and needs the DMA
  etx_serial_init one = params;
  one.direction = ETX_Dir_TX;
  check("half: only TX", at32_usart_init(&p, &one), 0);
  p.txDMA = nullptr;
  check("half: no TX DMA", at32_usart_init(&p, &params), 0);
}

// With a parity bit the UART has 9 data bits: DBN 0x1000 and PEN 0x400
static void parity()
{
  constexpr uint32_t TWO_STOP_BITS = 2 << 12;
  etx_serial_init p8E2 = {100000, ETX_Encoding_8E2, ETX_Dir_TX, ETX_Pol_Normal};

  // only the output, the other pin stays as it is
  reset();
  at32_usart_t p = port();
  p.rxGPIO = GPIO_UNDEF;
  p.rxDMA = nullptr;
  check("8E2: init", at32_usart_init(&p, &p8E2), 1);
  checkCalls("8E2: pins of init", "uart PB10 0; ");
  check("8E2: BAUDR", U.baudr, 1200);
  check("8E2: CTRL1", U.ctrl1, 0x3408);
  check("8E2: CTRL2", U.ctrl2, TWO_STOP_BITS);
  check("8E2: CTRL3", U.ctrl3, 0x80);
  at32_usart_send_buffer(&p, frame, sizeof(frame));
  check("8E2: TX DMA", txDma.ctrl, 0x3091);
  check("8E2: CTRL1 sending", U.ctrl1, 0x3408);
  at32_usart_deinit(&p);
  checkCalls("8E2: deinit", "irq off; irq clear; in PB10 3408; ");

  // half duplex that only receives: the direction pin stays low
  reset();
  p = port();
  p.half_duplex = true;
  p8E2.direction = ETX_Dir_RX;
  check("8E2 receiving: init", at32_usart_init(&p, &p8E2), 1);
  at32_usart_init_rx_dma(&p, rxBuffer, sizeof(rxBuffer));
  checkCalls("8E2 receiving: pins",
             "low PB11 0; out PB11 0; pullup PB10 0; prio 39=5; irq on; ");
  check("8E2 receiving: CTRL1", U.ctrl1, 0x3404);
  check("8E2 receiving: CTRL2", U.ctrl2, TWO_STOP_BITS);
  check("8E2 receiving: CTRL3", U.ctrl3, 0x49);
  check("8E2 receiving: RX DMA", rxDma.ctrl, 0xA1);

  p8E2.encoding = ETX_Encoding_PXX1_PWM;
  check("other encoding", at32_usart_init(&p, &p8E2), 0);
}

int main()
{
  fullDuplex();
  halfDuplex();
  parity();

  if (failures) return 1;
  printf("usart_test: OK\n");
  return 0;
}
