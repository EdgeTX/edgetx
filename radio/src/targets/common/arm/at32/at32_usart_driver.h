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

#pragma once

#include <stdint.h>
#include "hal/serial_driver.h"
#include "at32_gpio.h"

// AT32F403A USART, 8N1 or 8E2, full duplex or half duplex on one line.
// Half duplex: receives, except from at32_usart_send_buffer() until the last
// byte is out. Needs both DMA channels; this is the only way to send. If it is
// opened only to receive, the direction pin stays low.
// DMA channels are fixed per USART (F1-style DMA, flexible mode off):
// USART1 TX CH4 / RX CH5, USART2 TX CH7 / RX CH6, USART3 TX CH2 / RX CH3
// (DMA1), UART4 TX DMA2 CH5 / RX DMA2 CH3. No DMA interrupts are used.
struct at32_usart_t {
  usart_type*        USARTx;
  gpio_t             txGPIO;  // half duplex: the data line
  gpio_t             rxGPIO;  // half duplex: direction, high while sending

  IRQn_Type          IRQn;
  uint8_t            IRQ_Prio;

  dma_channel_type*  txDMA;  // nullptr: TX by TDBE interrupt
  dma_channel_type*  rxDMA;  // required for RX (circular, idle callback)

  bool               half_duplex;
};

// Receive errors, counted in the USART interrupt
struct at32_usart_errors {
  volatile uint32_t ore;
  volatile uint32_t fe;
  volatile uint32_t ne;
};

bool at32_usart_init(const at32_usart_t* usart, const etx_serial_init* params);
void at32_usart_init_rx_dma(const at32_usart_t* usart, const void* buffer,
                            uint32_t length);
void at32_usart_deinit(const at32_usart_t* usart);

void at32_usart_enable_tx_irq(const at32_usart_t* usart);
void at32_usart_set_idle_irq(const at32_usart_t* usart, uint32_t enabled);

void at32_usart_send_byte(const at32_usart_t* usart, uint8_t byte);
void at32_usart_send_buffer(const at32_usart_t* usart, const uint8_t* data,
                            uint32_t size);
uint8_t at32_usart_tx_completed(const at32_usart_t* usart);
void at32_usart_wait_for_tx_dma(const at32_usart_t* usart);

uint32_t at32_usart_get_baudrate(const at32_usart_t* usart);
void at32_usart_set_baudrate(const at32_usart_t* usart, uint32_t baudrate);

// Number of bytes the RX DMA has still to write before it wraps
uint32_t at32_usart_rx_dma_remaining(const at32_usart_t* usart);
bool at32_usart_rx_dma_enabled(const at32_usart_t* usart);

void at32_usart_isr(const at32_usart_t* usart, etx_serial_callbacks_t* cb,
                    at32_usart_errors* errors);
