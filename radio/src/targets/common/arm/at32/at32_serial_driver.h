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

#include "at32_usart_driver.h"
#include "hal/serial_driver.h"

#include "memory_sections.h"

// Serial buffer to be defined in boards (length: power of 2)
struct at32_serial_buffer {
  uint8_t* buffer;
  uint32_t length;
};

// Serial port to be defined in boards (as stm32_serial_port);
// etx_serial_driver.init() takes this struct cast as (void*).
// Half duplex: txDMA is set, tx_buffer is not used
struct at32_serial_port {
  const at32_usart_t* usart;
  const at32_serial_buffer rx_buffer;
  const at32_serial_buffer tx_buffer;
};

extern const etx_serial_driver_t AT32SerialDriver;

// ORE/FE/NE counters of an initialised port (ctx from init()), or nullptr
const at32_usart_errors* at32_serial_get_errors(void* ctx);

#define DEFINE_AT32_SERIAL_PORT(p,usart,rx_buf_len,tx_buf_len)  \
  static uint8_t p ## _RXBuffer[rx_buf_len] __DMA_NO_CACHE;     \
  static uint8_t p ## _TXBuffer[tx_buf_len] __DMA_NO_CACHE;     \
  static const at32_serial_port p ## _AT32Serial = {            \
    &usart,                                                     \
    { p ## _RXBuffer, rx_buf_len },                             \
    { p ## _TXBuffer, tx_buf_len },                             \
  }

#define REF_AT32_SERIAL_PORT(p) ((void*)& p ## _AT32Serial)
