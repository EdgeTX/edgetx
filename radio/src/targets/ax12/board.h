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

#include "at32_gpio.h"
#include "at32_timer.h"  // boardTick1ms()
#include "definitions.h"
#include "edgetx_constants.h"
#include "hal.h"
#include "hal/adc_driver.h"
#include "hal/serial_port.h"
#include "hal/watchdog_driver.h"
#include "hal_settings.h"
#include "targets/common/arm/stm32/cpu_id.h"
#include "targets/common/arm/stm32/delays_driver.h"

// Split RT board id (image header and HELLO boardId, rt_image_header.h):
// unique across split targets, 0 invalid. The CMake build reads it from here.
#define RT_BOARD_ID 1

// Pins after a reset: module power off, ESP32 BOOT released. Then
// boardInitRt() (rt_board.cpp) starts the drivers.
void boardInit();
void boardInitRt();

// ADC1: 7 inputs in the EdgeTX analog order (analog_inputs.cpp)
#define ADC_INPUTS_NUM 7
extern const etx_hal_adc_driver_t _adc_driver;

// Key/LED matrix (key_driver.cpp). keysInit() starts the scan.
// Bits: 0-3 gauge, 4-9 group buttons
void ledsSetMatrix(uint32_t bits);
void keysTick1ms();

// The board interface that the core uses on the RT, as targets/ax12/ui/board.h
// without display, touch, backlight, SD card and audio

extern uint16_t sessionTimer;

#define SLAVE_MODE()                    (g_model.trainerData.mode == TRAINER_MODE_SLAVE)

void boardOff();

// Pulses driver
#define INTERNAL_MODULE_OFF()
#define INTERNAL_MODULE_ON()
#define EXTERNAL_MODULE_ON()
#define EXTERNAL_MODULE_OFF()
#define IS_INTERNAL_MODULE_ON()         (false)
#define IS_EXTERNAL_MODULE_ON()         (false)

#if defined(FUNCTION_SWITCHES)
#define NUM_FUNCTIONS_SWITCHES 6
#define NUM_FUNCTIONS_GROUPS   3
#define DEFAULT_FS_CONFIG                                         \
  (SWITCH_2POS << 10) + (SWITCH_2POS << 8) + (SWITCH_2POS << 6) + \
      (SWITCH_2POS << 4) + (SWITCH_2POS << 2) + (SWITCH_2POS << 0)
#define DEFAULT_FS_GROUPS                                 \
  (1 << 10) + (1 << 8) + (1 << 6) + (1 << 4) + (1 << 2) + \
      (1 << 0)
#define DEFAULT_FS_STARTUP_CONFIG                         \
  ((FS_START_PREVIOUS << 10) + (FS_START_PREVIOUS << 8) + \
   (FS_START_PREVIOUS << 6) + (FS_START_PREVIOUS << 4) +  \
   (FS_START_PREVIOUS << 2) + (FS_START_PREVIOUS << 0))
#else
#define NUM_FUNCTIONS_SWITCHES 0
#endif

#define NUM_TRIMS                       4
#define DEFAULT_STICK_DEADZONE          2

// one Li-ion cell
#define BATTERY_WARN                  35 // 3.5V
#define BATTERY_MIN                   33 // 3.3V
#define BATTERY_MAX                   42 // 4.2V

// Power driver
#define SOFT_PWR_CTRL
#define POWER_ON_DELAY               10 // 1s
void pwrInit();
uint32_t pwrCheck();
void pwrOn();
void pwrOff();
bool pwrPressed();
bool pwrOffPressed();
#define pwrForcePressed() false
uint32_t pwrPressedDuration();

// Telemetry driver
#define INTMODULE_FIFO_SIZE            512
#define TELEMETRY_FIFO_SIZE            512

#define DEBUG_BAUDRATE                  115200
#define LUA_DEFAULT_BAUDRATE            115200

extern uint8_t currentTrainerMode;
void checkTrainerSettings();

// Aux serial ports
const etx_serial_port_t* auxSerialGetPort(int port_nr);

// No display or backlight on the RT (the UI owns them): board answer
#define BACKLIGHT_LEVEL_MAX             100
#define BACKLIGHT_FORCED_ON             BACKLIGHT_LEVEL_MAX + 1
#define BACKLIGHT_LEVEL_MIN             1
#define BACKLIGHT_ENABLE()
#define BACKLIGHT_DISABLE()

// software IRQ line for the CRSF external-module frame (pulses/crossfire.cpp)
#define TELEMETRY_RX_FRAME_EXTI_LINE    4
