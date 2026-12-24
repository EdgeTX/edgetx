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

#include "hal/gpio.h"
#include "hal/i2c_driver.h"
#include "touch.h"

// Goodix GT911 touch controller
typedef struct {
  etx_i2c_bus_t bus;
  gpio_t rst_gpio;
  gpio_t int_gpio;

  // Screen size, and the panel rotation relative to the screen (0, 90, 180
  // or 270 degrees): points are reported in screen coordinates
  uint16_t width;
  uint16_t height;
  uint16_t rotation;

  // Configuration (registers 0x8048 to 0x80FE) written at init when the
  // chip holds an older version, or nullptr to keep the chip's;
  // config_inverted turns the panel by 180 degrees in it
  const uint8_t* config;
  uint8_t config_version;
  bool config_inverted;
} gt911_t;

#define GT911_CONFIG_SIZE 183

// Configurations of the 480x272 panels in use
extern const uint8_t gt911_config_t18[GT911_CONFIG_SIZE];
extern const uint8_t gt911_config_default[GT911_CONFIG_SIZE];

// Resets and probes the chip, then reads it on its interrupt. Returns false
// if no GT911 answers.
bool gt911_init(const gt911_t* dev);

// Write the configuration at the next init, whatever the chip's version
void gt911_force_config();

extern bool touchGT911Flag;
extern uint16_t touchGT911fwver;
extern uint8_t touchGT911cfgver;  // the chip's configuration version
extern uint32_t touchGT911hiccups;

#define HAS_TOUCH_PANEL() (touchGT911Flag == true)

// Touch panel API (touchPanelInit() is the board's, calling gt911_init())
bool touchPanelInit();
void touchPanelDeInit();
struct TouchState touchPanelRead();
bool touchPanelEventOccured();
struct TouchState getInternalTouchState();
