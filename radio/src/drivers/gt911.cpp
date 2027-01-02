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


#include "gt911.h"

#include <stdlib.h>
#include <string.h>

#include "debug.h"
#include "definitions.h"
#include "delays_driver.h"
#include "os/sleep.h"
#include "stm32_gpio.h"
#include "timers_driver.h"

#define GT911_I2C_ADDR 0x14
#define GT911_ID       "911"

#define GT911_COMMAND_REG          0x8040
#define GT911_CONFIG_REG           0x8047
#define GT911_MODULE_SWITCH1_REG   0x804D
#define GT911_CONFIG_CHECKSUM_REG  0x80FF
#define GT911_PRODUCT_ID_REG       0x8140
#define GT911_FIRMWARE_VERSION_REG 0x8144
#define GT911_READ_XY_REG          0x814E

#define GT911_TIMEOUT  3    // ms, for the coordinates to be ready
#define GT911_TAP_TIME 250  // ms
#define GT911_MAX_TP   5

// Configuration written in chunks: each fits the I2C timeout at 100 kHz
#define GT911_CONFIG_CHUNK 32

PACK(struct gt911_point_t {
  uint8_t track;
  uint16_t x;
  uint16_t y;
  uint16_t size;
  uint8_t reserved;
});

bool touchGT911Flag = false;
uint16_t touchGT911fwver = 0;
uint8_t touchGT911cfgver = 0;
uint32_t touchGT911hiccups = 0;

static const gt911_t* _dev = nullptr;
static bool _force_config = false;
static volatile bool _event_occured = false;
static TouchState _state = {};
static uint32_t _down_time = 0;
static uint32_t _tap_time = 0;
static short _tap_count = 0;

static void _gt911_isr() { _event_occured = true; }

static bool gt911_read(uint16_t reg, uint8_t* buf, uint16_t len)
{
  return i2c_read(_dev->bus, GT911_I2C_ADDR, reg, 2, buf, len) == 0;
}

static bool gt911_write(uint16_t reg, uint8_t* buf, uint16_t len)
{
  return i2c_write(_dev->bus, GT911_I2C_ADDR, reg, 2, buf, len) == 0;
}

static bool gt911_send_config()
{
  // version, then the configuration
  uint8_t cfg[1 + GT911_CONFIG_SIZE];
  cfg[0] = _dev->config_version;
  memcpy(cfg + 1, _dev->config, GT911_CONFIG_SIZE);
  if (_dev->config_inverted) {
    cfg[GT911_MODULE_SWITCH1_REG - GT911_CONFIG_REG] |= 0xC0;
  }

  uint8_t sum = 0;
  for (uint16_t i = 0; i < sizeof(cfg); i++) sum += cfg[i];

  for (uint16_t i = 0; i < sizeof(cfg); i += GT911_CONFIG_CHUNK) {
    uint16_t len = sizeof(cfg) - i;
    if (len > GT911_CONFIG_CHUNK) len = GT911_CONFIG_CHUNK;
    if (!gt911_write(GT911_CONFIG_REG + i, cfg + i, len)) return false;
  }

  // checksum, then "config fresh"
  uint8_t chk[2] = {(uint8_t)(~sum + 1), 1};
  return gt911_write(GT911_CONFIG_CHECKSUM_REG, chk, 2);
}

// Bus lock held by the caller
static bool _gt911_init()
{
  if (touchGT911Flag) {
    gpio_init_int(_dev->int_gpio, GPIO_IN_PU, GPIO_RISING, _gt911_isr);
    return true;
  }

  TRACE("GT911: init");

  // reset, selecting I2C address 0x14 (INT low on RST rising edge)
  gpio_init(_dev->rst_gpio, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_init(_dev->int_gpio, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  if (i2c_init(_dev->bus) < 0) {
    TRACE("GT911 ERROR: i2c_init failed");
  }

  gpio_clear(_dev->rst_gpio);
  gpio_set(_dev->int_gpio);
  delay_us(200);

  gpio_set(_dev->rst_gpio);
  delay_ms(6);

  gpio_clear(_dev->int_gpio);
  delay_ms(55);

  gpio_init(_dev->int_gpio, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
  delay_ms(50);

  uint8_t tmp[4] = {0};
  if (!gt911_read(GT911_PRODUCT_ID_REG, tmp, 4)) {
    TRACE("GT911 ERROR: product ID read failed");
  }

  if (strcmp((char*)tmp, GT911_ID) != 0) {
    TRACE("GT911: chip NOT FOUND");
    return false;
  }

  TRACE("GT911: chip detected");
  tmp[0] = 0x02;
  if (!gt911_write(GT911_COMMAND_REG, tmp, 1)) {
    TRACE("GT911 ERROR: write to command register failed");
  }

  if (!gt911_read(GT911_CONFIG_REG, &touchGT911cfgver, 1)) {
    TRACE("GT911 ERROR: configuration register read failed");
  }
  TRACE("GT911: chip config version %x", touchGT911cfgver);

  if (_dev->config &&
      (_force_config || touchGT911cfgver < _dev->config_version)) {
    TRACE("GT911: sending config version %x", _dev->config_version);
    if (!gt911_send_config()) {
      TRACE("GT911 ERROR: sending configuration failed");
    }
    if (!gt911_read(GT911_CONFIG_REG, &touchGT911cfgver, 1)) {
      TRACE("GT911 ERROR: configuration register read failed");
    }
  }
  _force_config = false;

  if (!gt911_read(GT911_FIRMWARE_VERSION_REG, tmp, 2)) {
    TRACE("GT911 ERROR: reading firmware version failed");
  } else {
    touchGT911fwver = (tmp[1] << 8) + tmp[0];
    TRACE("GT911: FW version %u", touchGT911fwver);
  }

  delay_ms(10);
  tmp[0] = 0x00;
  if (!gt911_write(GT911_COMMAND_REG, tmp, 1)) {  // end reset
    TRACE("GT911 ERROR: write to command register failed");
  }
  touchGT911Flag = true;

  gpio_init_int(_dev->int_gpio, GPIO_IN_PU, GPIO_RISING, _gt911_isr);
  return true;
}

bool gt911_init(const gt911_t* dev)
{
  _dev = dev;
  i2c_lock(dev->bus);
  bool ok = _gt911_init();
  i2c_unlock(dev->bus);
  return ok;
}

void gt911_force_config() { _force_config = true; }

void touchPanelDeInit()
{
  if (!_dev) return;
  gpio_int_disable(_dev->int_gpio);
  touchGT911Flag = false;
}

// Bus lock held by the caller
static void _gt911_reinit()
{
  touchGT911hiccups++;
  TRACE("GT911: re-init");
  touchPanelDeInit();
  if (i2c_deinit(_dev->bus) < 0) TRACE("GT911 ERROR: i2c_deinit failed");
  if (!_gt911_init()) TRACE("GT911 ERROR: re-init failed");
}

static void _gt911_to_screen(gt911_point_t* p)
{
  uint16_t x = p->x;
  uint16_t y = p->y;
  switch (_dev->rotation) {
    case 90:
      p->x = _dev->height - y - 1;
      p->y = x;
      break;
    case 180:
      p->x = _dev->width - x - 1;
      p->y = _dev->height - y - 1;
      break;
    case 270:
      p->x = y;
      p->y = _dev->width - x - 1;
      break;
    default:
      break;
  }
}

// Bus lock held by the caller
static void _gt911_read_state()
{
  uint8_t state = 0;
  uint32_t start = timersGetMsTick();
  do {
    if (!gt911_read(GT911_READ_XY_REG, &state, 1)) {
      TRACE("GT911 ERROR: status read failed");
      _gt911_reinit();
      return;
    }
    if (state & 0x80u) break;  // ready
    sleep_ms(1);
  } while (timersGetMsTick() - start < GT911_TIMEOUT);

  _state.deltaX = 0;
  _state.deltaY = 0;
  if (state & 0x80u) {
    uint8_t points = state & 0x0Fu;
    uint32_t now = timersGetMsTick();
    _state.tapCount = 0;

    if (points > 0 && points <= GT911_MAX_TP) {
      gt911_point_t p;
      if (!gt911_read(GT911_READ_XY_REG + 1, (uint8_t*)&p, sizeof(p))) {
        TRACE("GT911 ERROR: points read failed");
        _gt911_reinit();
        return;
      }
      _gt911_to_screen(&p);

      if (_state.event == TE_NONE || _state.event == TE_UP ||
          _state.event == TE_SLIDE_END) {
        _state.event = TE_DOWN;
        _state.startX = _state.x = p.x;
        _state.startY = _state.y = p.y;
        _down_time = now;
      } else {
        _state.deltaX = p.x - _state.x;
        _state.deltaY = p.y - _state.y;
        if (_state.event == TE_SLIDE || abs(_state.deltaX) >= SLIDE_RANGE ||
            abs(_state.deltaY) >= SLIDE_RANGE) {
          _state.event = TE_SLIDE;
          _state.x = p.x;
          _state.y = p.y;
        }
      }
    } else {
      if (_state.event == TE_SLIDE) {
        _state.event = TE_SLIDE_END;
      } else if (_state.event == TE_DOWN) {
        _state.event = TE_UP;
        if (now - _down_time <= GT911_TAP_TIME) {
          if (now - _tap_time > GT911_TAP_TIME)
            _tap_count = 1;
          else
            _tap_count++;
          _state.tapCount = _tap_count;
          _tap_time = now;
        }
      } else {
        _state.event = TE_NONE;
      }
    }
  }

  uint8_t zero = 0;
  if (!gt911_write(GT911_READ_XY_REG, &zero, 1)) {
    TRACE("GT911 ERROR: clearing status failed");
  }
}

struct TouchState touchPanelRead()
{
  if (!_dev || !_event_occured) return _state;
  _event_occured = false;

  i2c_lock(_dev->bus);
  _gt911_read_state();
  i2c_unlock(_dev->bus);

  return _state;
}

bool touchPanelEventOccured() { return _event_occured; }

struct TouchState getInternalTouchState() { return _state; }
