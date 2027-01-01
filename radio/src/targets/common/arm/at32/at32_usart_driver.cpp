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

#include "at32_usart_driver.h"
#include "at32_dma.h"
#include "hal.h"

#define USART_RX_ERRORS (USART_ROERR_FLAG | USART_FERR_FLAG | USART_NERR_FLAG)

struct _usart_bus {
  bool apb2;
  uint8_t bit;  // same bit in APBxEN and APBxRST
};

static bool _get_bus(usart_type* USARTx, _usart_bus* bus)
{
  if (USARTx == USART1) { *bus = {true, 14}; return true; }
  if (USARTx == USART2) { *bus = {false, 17}; return true; }
  if (USARTx == USART3) { *bus = {false, 18}; return true; }
  if (USARTx == UART4) { *bus = {false, 19}; return true; }
  return false;
}

static uint32_t _get_periph_clock(usart_type* USARTx)
{
  return (USARTx == USART1) ? PERI2_FREQUENCY : PERI1_FREQUENCY;
}

static void _enable_dma_clock(dma_channel_type* ch)
{
  if ((uintptr_t)ch >= DMA2_BASE) {
    CRM->ahben_bit.dma2en = TRUE;
  } else {
    CRM->ahben_bit.dma1en = TRUE;
  }
}

static void _disable_dma_channel(dma_channel_type* ch)
{
  if (ch) ch->ctrl = 0;
}

static gpio_speed_t _get_pin_speed(uint32_t baudrate)
{
  return (baudrate >= 400000) ? GPIO_PIN_SPEED_HIGH : GPIO_PIN_SPEED_LOW;
}

static void _enable_usart_irq(const at32_usart_t* usart)
{
  NVIC_SetPriority(usart->IRQn, usart->IRQ_Prio);
  NVIC_EnableIRQ(usart->IRQn);
}

static void _set_div(usart_type* USARTx, uint32_t baudrate)
{
  // 16x oversampling: DIV = PCLK / baudrate, rounded
  if (!baudrate) return;
  uint32_t pclk = _get_periph_clock(USARTx);
  USARTx->baudr = (pclk + baudrate / 2) / baudrate;
}

static void _half_duplex_output(const at32_usart_t* usart)
{
  auto USARTx = usart->USARTx;
  USARTx->ctrl1_bit.ren = FALSE;
  USARTx->ctrl1_bit.ten = TRUE;
  gpio_set(usart->rxGPIO);
  gpio_init_af(usart->txGPIO, 0,
               _get_pin_speed(at32_usart_get_baudrate(usart)));
}

static void _half_duplex_input(const at32_usart_t* usart)
{
  auto USARTx = usart->USARTx;
  USARTx->ctrl1_bit.ten = FALSE;
  gpio_init(usart->txGPIO, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
  gpio_clear(usart->rxGPIO);
  USARTx->ctrl1_bit.ren = TRUE;
}

bool at32_usart_init(const at32_usart_t* usart, const etx_serial_init* params)
{
  const bool is8E2 = params->encoding == ETX_Encoding_8E2;
  if (!is8E2 && params->encoding != ETX_Encoding_8N1) return false;
  if ((params->direction & ETX_Dir_RX) && !usart->rxDMA) return false;
  if (usart->half_duplex &&
      (!(params->direction & ETX_Dir_RX) || !usart->txDMA)) {
    return false;
  }

  _usart_bus bus;
  if (!_get_bus(usart->USARTx, &bus)) return false;

  // clock on, then a reset pulse for a clean register state
  __IO uint32_t* en = bus.apb2 ? &CRM->apb2en : &CRM->apb1en;
  __IO uint32_t* rst = bus.apb2 ? &CRM->apb2rst : &CRM->apb1rst;
  *en |= (1UL << bus.bit);
  *rst |= (1UL << bus.bit);
  *rst &= ~(1UL << bus.bit);

  auto USARTx = usart->USARTx;
  auto speed = _get_pin_speed(params->baudrate);

  if (usart->half_duplex) {
    gpio_clear(usart->rxGPIO);  // before the pin is an output
    gpio_init(usart->rxGPIO, GPIO_OUT, speed);
    gpio_init(usart->txGPIO, GPIO_IN_PU, speed);
    USARTx->ctrl3_bit.slben = TRUE;
  } else {
    // F1-style pins: RX is a plain input (a MUX pin would be an output)
    if (usart->rxGPIO != GPIO_UNDEF && (params->direction & ETX_Dir_RX)) {
      gpio_init(usart->rxGPIO, GPIO_IN_PU, speed);
    }
    if (usart->txGPIO != GPIO_UNDEF && (params->direction & ETX_Dir_TX)) {
      gpio_init_af(usart->txGPIO, 0, speed);
    }
  }

  _set_div(USARTx, params->baudrate);

  uint32_t ctrl1 = 0;
  if (is8E2) {
    ctrl1 |= (1UL << 12) | (1UL << 10);  // DBN: 9 bits with the parity, PEN
    USARTx->ctrl2 = 2UL << 12;           // STOPBN: 2 stop bits
  }
  if (params->direction & ETX_Dir_RX) ctrl1 |= (1UL << 2);  // REN
  if ((params->direction & ETX_Dir_TX) && !usart->half_duplex) {
    ctrl1 |= (1UL << 3);  // TEN
  }
  USARTx->ctrl1 = ctrl1;
  USARTx->ctrl1_bit.uen = TRUE;

  if ((params->direction & ETX_Dir_TX) && usart->txDMA) {
    _enable_dma_clock(usart->txDMA);
    USARTx->ctrl3_bit.dmaten = TRUE;
  }

  return true;
}

void at32_usart_init_rx_dma(const at32_usart_t* usart, const void* buffer,
                            uint32_t length)
{
  auto ch = usart->rxDMA;
  if (!ch) return;

  _enable_dma_clock(ch);
  ch->ctrl = 0;
  ch->paddr = (uint32_t)&usart->USARTx->dt;
  ch->maddr = (uint32_t)buffer;
  ch->dtcnt = length;
  ch->ctrl = DMA_CTRL_LM | DMA_CTRL_MINCM | DMA_CTRL_CHPL(DMA_PRIORITY_LOW);
  ch->ctrl |= DMA_CTRL_CHEN;

  // With RX DMA, ERRIEN raises the USART interrupt for ORE/FE/NE
  usart->USARTx->ctrl3_bit.dmaren = TRUE;
  usart->USARTx->ctrl3_bit.errien = TRUE;
  _enable_usart_irq(usart);
}

void at32_usart_deinit(const at32_usart_t* usart)
{
  _disable_dma_channel(usart->rxDMA);
  _disable_dma_channel(usart->txDMA);

  // An IRQ latched before NVIC_DisableIRQ() would access a clock-gated
  // peripheral: barrier and clear pending (as the STM32 driver).
  NVIC_DisableIRQ(usart->IRQn);
  __DSB();
  __ISB();
  NVIC_ClearPendingIRQ(usart->IRQn);

  _usart_bus bus;
  if (_get_bus(usart->USARTx, &bus)) {
    __IO uint32_t* en = bus.apb2 ? &CRM->apb2en : &CRM->apb1en;
    __IO uint32_t* rst = bus.apb2 ? &CRM->apb2rst : &CRM->apb1rst;
    *rst |= (1UL << bus.bit);
    *rst &= ~(1UL << bus.bit);
    *en &= ~(1UL << bus.bit);
  }

  if (usart->rxGPIO != GPIO_UNDEF) {
    gpio_init(usart->rxGPIO, GPIO_IN, GPIO_PIN_SPEED_LOW);
  }
  if (usart->txGPIO != GPIO_UNDEF) {
    gpio_init(usart->txGPIO, GPIO_IN, GPIO_PIN_SPEED_LOW);
  }
}

void at32_usart_enable_tx_irq(const at32_usart_t* usart)
{
  auto USARTx = usart->USARTx;
  if (USARTx->ctrl3_bit.dmaten) {
    at32_usart_wait_for_tx_dma(usart);
    USARTx->ctrl3_bit.dmaten = FALSE;
  }

  if (!NVIC_GetEnableIRQ(usart->IRQn)) {
    _enable_usart_irq(usart);
  }

  USARTx->ctrl1_bit.tdbeien = TRUE;
}

void at32_usart_set_idle_irq(const at32_usart_t* usart, uint32_t enabled)
{
  if (enabled) {
    usart->USARTx->ctrl1_bit.idleien = TRUE;
    _enable_usart_irq(usart);
  } else {
    usart->USARTx->ctrl1_bit.idleien = FALSE;
  }
}

void at32_usart_send_byte(const at32_usart_t* usart, uint8_t byte)
{
  while (!(usart->USARTx->sts & USART_TDBE_FLAG));
  usart->USARTx->dt = byte;
}

void at32_usart_send_buffer(const at32_usart_t* usart, const uint8_t* data,
                            uint32_t size)
{
  if (!size || !at32_usart_tx_completed(usart)) {
    // nothing to send or transmission already in progress
    return;
  }

  auto USARTx = usart->USARTx;
  auto ch = usart->txDMA;
  if (!ch) {
    // bytes are fetched one by one through on_send()
    USARTx->ctrl1_bit.tdbeien = TRUE;
    return;
  }

  _enable_dma_clock(ch);
  ch->ctrl = 0;
  ch->paddr = (uint32_t)&USARTx->dt;
  ch->maddr = (uint32_t)data;
  ch->dtcnt = size;
  ch->ctrl = DMA_CTRL_DTD | DMA_CTRL_MINCM | DMA_CTRL_CHPL(DMA_PRIORITY_VERY_HIGH);
  USARTx->ctrl3_bit.dmaten = TRUE;
  if (usart->half_duplex) {
    _half_duplex_output(usart);
    USARTx->sts = ~USART_TDC_FLAG;
  }
  ch->ctrl |= DMA_CTRL_CHEN;
  if (usart->half_duplex) USARTx->ctrl1_bit.tdcien = TRUE;
}

static bool _tx_dma_busy(const at32_usart_t* usart)
{
  auto ch = usart->txDMA;
  return ch && (ch->ctrl & DMA_CTRL_CHEN) && ch->dtcnt;
}

uint8_t at32_usart_tx_completed(const at32_usart_t* usart)
{
  auto USARTx = usart->USARTx;
  // the line is not turned back yet
  if (usart->half_duplex && USARTx->ctrl1_bit.tdcien) return 0;

  if (USARTx->ctrl3_bit.dmaten) {
    if (_tx_dma_busy(usart)) return 0;
  } else if (USARTx->ctrl1_bit.tdbeien) {
    return 0;
  }

  return (USARTx->sts & USART_TDBE_FLAG) ? 1 : 0;
}

void at32_usart_wait_for_tx_dma(const at32_usart_t* usart)
{
  while (_tx_dma_busy(usart));
}

uint32_t at32_usart_get_baudrate(const at32_usart_t* usart)
{
  uint32_t div = usart->USARTx->baudr;
  if (!div) return 0;
  return _get_periph_clock(usart->USARTx) / div;
}

void at32_usart_set_baudrate(const at32_usart_t* usart, uint32_t baudrate)
{
  _set_div(usart->USARTx, baudrate);
}

uint32_t at32_usart_rx_dma_remaining(const at32_usart_t* usart)
{
  return usart->rxDMA->dtcnt;
}

bool at32_usart_rx_dma_enabled(const at32_usart_t* usart)
{
  return usart->rxDMA && usart->USARTx->ctrl3_bit.dmaren;
}

void at32_usart_isr(const at32_usart_t* usart, etx_serial_callbacks_t* cb,
                    at32_usart_errors* errors)
{
  auto USARTx = usart->USARTx;
  uint32_t status = USARTx->sts;

  uint32_t err = status & USART_RX_ERRORS;
  bool idle = USARTx->ctrl1_bit.idleien && (status & USART_IDLEF_FLAG);

  if (err || idle) {
    // Counted before the clear: STS read then DT read clears the error
    // flags and IDLEF together. With RX DMA the DMA has normally taken the
    // byte already (same accepted risk as the STM32 IDLE clear).
    if (errors) {
      if (status & USART_ROERR_FLAG) errors->ore = errors->ore + 1;
      if (status & USART_FERR_FLAG) errors->fe = errors->fe + 1;
      if (status & USART_NERR_FLAG) errors->ne = errors->ne + 1;
    }
    (void)USARTx->dt;
    if (err && cb->on_error) cb->on_error();
  }

  // IRQ based send: TDBE IRQ is enabled only during transfer
  if (USARTx->ctrl1_bit.tdbeien && (status & USART_TDBE_FLAG)) {
    uint8_t data;
    if (cb->on_send && cb->on_send(&data)) {
      USARTx->dt = data;
    } else {
      USARTx->ctrl1_bit.tdbeien = FALSE;
    }
  }

  if (usart->half_duplex && USARTx->ctrl1_bit.tdcien &&
      (status & USART_TDC_FLAG)) {
    if (_tx_dma_busy(usart)) {
      // the DMA is late: the frame goes on
      USARTx->sts = ~USART_TDC_FLAG;
    } else {
      USARTx->ctrl1_bit.tdcien = FALSE;
      _half_duplex_input(usart);
    }
  }

  if (idle && cb->on_idle) cb->on_idle(cb->on_idle_ctx);
}
