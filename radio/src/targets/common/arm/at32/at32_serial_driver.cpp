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

// Serial driver on top of at32_usart_driver, same behaviour as
// stm32_serial_driver.cpp for the DMA case (half duplex: see
// at32_usart_driver.h).

#include "at32_serial_driver.h"
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))

struct at32_buffer_state {
  volatile uint32_t ridx;
  volatile uint32_t widx;
};

struct at32_send_buffer {
  volatile const uint8_t* buf;
  volatile uint32_t len;
};

struct at32_serial_state {
  const at32_serial_port* sp;
  at32_buffer_state rx_buf;
  union {
    at32_buffer_state tx_fifo;
    at32_send_buffer  tx_buf;
  } u;
  etx_serial_callbacks_t callbacks;
  at32_usart_errors errors;
};

enum _AT32_USART {
  _AT32_USART1,
  _AT32_USART2,
  _AT32_USART3,
  _AT32_UART4,
  _AT32_MAX_UARTS
};

static at32_serial_state _serial_states[_AT32_MAX_UARTS];

// Serial context used by the callbacks below
static volatile at32_serial_state* _isr_state;

static uint8_t _on_send_fifo(uint8_t* data)
{
  auto st = _isr_state;
  auto& buf_st = st->u.tx_fifo;

  if (buf_st.ridx == buf_st.widx) return 0;

  const auto& tx_buf = st->sp->tx_buffer;
  *data = tx_buf.buffer[buf_st.ridx];
  buf_st.ridx = (buf_st.ridx + 1) & (tx_buf.length - 1);

  return 1;
}

static uint8_t _on_send_single_buffer(uint8_t* data)
{
  auto sb = &_isr_state->u.tx_buf;
  if (!sb->len) return 0;

  *data = *(sb->buf++);
  sb->len--;

  return 1;
}

static inline void _usart_isr_handler(_AT32_USART n)
{
  auto st = &(_serial_states[n]);
  if (!st->sp) return;

  // keep the callbacks re-entrant (see stm32_serial_driver.cpp)
  auto old_st = _isr_state;
  _isr_state = st;

  at32_usart_isr(st->sp->usart, &st->callbacks, &st->errors);

  _isr_state = old_st;
}

#define DEFINE_USART_IRQ(usart)              \
  extern "C" void usart##_IRQHandler(void)   \
  {                                          \
    _usart_isr_handler(_AT32_##usart);       \
  }

DEFINE_USART_IRQ(USART1)
DEFINE_USART_IRQ(USART2)
DEFINE_USART_IRQ(USART3)
DEFINE_USART_IRQ(UART4)

static at32_serial_state* _find_state(const at32_usart_t* usart)
{
  if (usart->USARTx == USART1) return &_serial_states[_AT32_USART1];
  if (usart->USARTx == USART2) return &_serial_states[_AT32_USART2];
  if (usart->USARTx == USART3) return &_serial_states[_AT32_USART3];
  if (usart->USARTx == UART4) return &_serial_states[_AT32_UART4];
  return nullptr;
}

static inline void _fifo_clear(at32_buffer_state* buf_st)
{
  buf_st->widx = buf_st->ridx = 0;
}

static inline bool _fifo_full(at32_buffer_state* buf_st, uint32_t length)
{
  return ((buf_st->widx + 1) & (length - 1)) == buf_st->ridx;
}

static inline void _fifo_push(uint8_t c, at32_buffer_state* buf_st,
                              uint32_t length, uint8_t* buf)
{
  buf[buf_st->widx] = c;
  buf_st->widx = (buf_st->widx + 1) & (length - 1);
}

// DMA write index into the circular RX buffer
static inline uint32_t _rx_widx(const at32_serial_state* st)
{
  auto sp = st->sp;
  if (at32_usart_rx_dma_enabled(sp->usart)) {
    uint32_t len = sp->rx_buffer.length;
    return (len - at32_usart_rx_dma_remaining(sp->usart)) & (len - 1);
  }
  return st->rx_buf.widx;
}

static void* at32_serial_init(void* hw_def, const etx_serial_init* params)
{
  auto sp = (const at32_serial_port*)hw_def;
  if (!sp) return nullptr;

  auto usart = sp->usart;
  auto st = _find_state(usart);
  if (!st || st->sp) return nullptr;

  memset(st, 0, sizeof(at32_serial_state));

  // set before the USART is enabled, an interrupt may come first
  st->sp = sp;

  if (!at32_usart_init(usart, params)) {
    st->sp = nullptr;
    return nullptr;
  }

  if ((params->direction & ETX_Dir_TX) && sp->tx_buffer.length > 0) {
    st->callbacks.on_send = _on_send_fifo;
  }

  if (params->direction & ETX_Dir_RX) {
    at32_usart_init_rx_dma(usart, sp->rx_buffer.buffer, sp->rx_buffer.length);
    st->rx_buf.ridx = _rx_widx(st);
  }

  return (void*)st;
}

static void at32_serial_deinit(void* ctx)
{
  auto st = (at32_serial_state*)ctx;
  // !st->sp: state already freed, make de-init idempotent
  if (!st || !st->sp) return;

  at32_usart_deinit(st->sp->usart);
  memset(st, 0, sizeof(at32_serial_state));
}

static void at32_serial_send_byte(void* ctx, uint8_t c)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return;

  auto sp = st->sp;
  auto buf_len = sp->tx_buffer.length;
  if (buf_len > 0) {
    auto buf_st = &st->u.tx_fifo;
    if (_fifo_full(buf_st, buf_len)) return;
    _fifo_push(c, buf_st, buf_len, sp->tx_buffer.buffer);
    at32_usart_enable_tx_irq(sp->usart);
  } else {
    // no TX FIFO: synchronous send
    at32_usart_send_byte(sp->usart, c);
  }
}

static void at32_serial_send_buffer(void* ctx, const uint8_t* data, uint32_t size)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return;

  // no cache and no DMA-inaccessible RAM on the AT32F403A: any buffer works
  auto sp = st->sp;
  auto usart = sp->usart;
  if (usart->txDMA) {
    at32_usart_send_buffer(usart, data, size);
    return;
  }

  // no internal buffer: send one buffer at a time
  if (!sp->tx_buffer.length) {
    st->u.tx_buf.buf = data;
    st->u.tx_buf.len = size;
    st->callbacks.on_send = _on_send_single_buffer;
    at32_usart_enable_tx_irq(usart);
    return;
  }

  // else stack single bytes into our internal buffer
  while (size > 0) {
    at32_serial_send_byte(ctx, *data++);
    size--;
  }
}

static bool at32_serial_tx_completed(void* ctx)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return true;

  return at32_usart_tx_completed(st->sp->usart);
}

static void at32_wait_tx_completed(void* ctx)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return;

  while (!at32_usart_tx_completed(st->sp->usart));
}

static int at32_serial_get_byte(void* ctx, uint8_t* data)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return -1;

  const auto& rx_buf = st->sp->rx_buffer;
  auto buf_len = rx_buf.length;
  if (!buf_len) return -1;

  auto& buf_st = st->rx_buf;
  if (buf_st.ridx == _rx_widx(st)) return 0;

  *data = rx_buf.buffer[buf_st.ridx];
  buf_st.ridx = (buf_st.ridx + 1) & (buf_len - 1);

  return 1;
}

static int at32_serial_get_last_byte(void* ctx, uint32_t idx, uint8_t* data)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return -1;

  const auto& rx_buf = st->sp->rx_buffer;
  auto buf_len = rx_buf.length;
  if (!buf_len) return -1;

  // the read cursor is not checked: this may return data already read
  uint32_t ridx = (buf_len + _rx_widx(st) - idx) & (buf_len - 1);
  *data = rx_buf.buffer[ridx];

  return 1;
}

static int at32_serial_get_buffered_bytes(void* ctx)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return -1;

  auto buf_len = st->sp->rx_buffer.length;
  if (!buf_len) return -1;

  return (_rx_widx(st) - st->rx_buf.ridx) & (buf_len - 1);
}

static inline void _copy_buffer_chunk(const at32_serial_buffer& rx_buf,
                                      at32_buffer_state& buf_st,
                                      uint8_t* buf, uint32_t len)
{
  memcpy(buf, rx_buf.buffer + buf_st.ridx, len);
  buf_st.ridx = (buf_st.ridx + len) & (rx_buf.length - 1);
}

static int at32_serial_copy_rx_buffer(void* ctx, uint8_t* buf, uint32_t len)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return -1;

  const auto& rx_buf = st->sp->rx_buffer;
  auto buf_len = rx_buf.length;
  if (!buf_len) return -1;

  auto& buf_st = st->rx_buf;
  uint32_t widx = _rx_widx(st);
  if (buf_st.ridx == widx) return 0;

  int res = 0;
  if (buf_st.ridx > widx) {
    auto cp_len = MIN(len, buf_len - buf_st.ridx);
    _copy_buffer_chunk(rx_buf, buf_st, buf, cp_len);
    buf += cp_len;
    len -= cp_len;
    res += cp_len;
  }

  if (buf_st.ridx < widx) {
    auto cp_len = MIN(len, widx - buf_st.ridx);
    _copy_buffer_chunk(rx_buf, buf_st, buf, cp_len);
    res += cp_len;
  }

  return res;
}

static void at32_serial_clear_rx_buffer(void* ctx)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return;

  if (at32_usart_rx_dma_enabled(st->sp->usart)) {
    st->rx_buf.ridx = _rx_widx(st);
  } else {
    _fifo_clear(&st->rx_buf);
  }
}

static uint32_t at32_serial_get_baudrate(void* ctx)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return 0;

  return at32_usart_get_baudrate(st->sp->usart);
}

static void at32_serial_set_baudrate(void* ctx, uint32_t baudrate)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return;

  at32_usart_set_baudrate(st->sp->usart, baudrate);
}

static void at32_serial_set_idle_cb(void* ctx, void (*on_idle)(void*), void* param)
{
  auto st = (at32_serial_state*)ctx;
  if (!st) return;

  st->callbacks.on_idle = on_idle;
  st->callbacks.on_idle_ctx = param;
  at32_usart_set_idle_irq(st->sp->usart, on_idle != nullptr);
}

const at32_usart_errors* at32_serial_get_errors(void* ctx)
{
  auto st = (at32_serial_state*)ctx;
  if (!st || !st->sp) return nullptr;

  return &st->errors;
}

const etx_serial_driver_t AT32SerialDriver = {
  .init = at32_serial_init,
  .deinit = at32_serial_deinit,
  .sendByte = at32_serial_send_byte,
  .sendBuffer = at32_serial_send_buffer,
  .txCompleted = at32_serial_tx_completed,
  .waitForTxCompleted = at32_wait_tx_completed,
  .enableRx = nullptr,  // half duplex: on again after each frame
  .getByte = at32_serial_get_byte,
  .getLastByte = at32_serial_get_last_byte,
  .getBufferedBytes = at32_serial_get_buffered_bytes,
  .copyRxBuffer = at32_serial_copy_rx_buffer,
  .clearRxBuffer = at32_serial_clear_rx_buffer,
  .getBaudrate = at32_serial_get_baudrate,
  .setBaudrate = at32_serial_set_baudrate,
  .setPolarity = nullptr,
  .setHWOption = nullptr,
  .setReceiveCb = nullptr,
  .setIdleCb = at32_serial_set_idle_cb,
  .setBaudrateCb = nullptr,
};
