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

#pragma once

// Conditions that decide the content of ModelData, RadioData and the stored
// enums. The headers that define them test these macros, not the board, the
// MCU or the LCD, so that two builds for different hardware can use the same
// layout. By default each macro follows the hardware. A split build takes them
// from the split profile instead. Conditions that matter only for B&W radios
// are not listed here.
//
// Do not include board.h, hal.h or a header that needs them: many files get
// this header without them, and hal.h changes macros such as VOLUME_LEVEL_MAX.
// A value that comes from there is expanded where the macro is used, after
// these headers. A flag that comes from there (MODULE_BATTERY_SENSOR,
// STATUS_LED_SETTINGS) is not listed here: test it together with DATA_SPLIT.
// DATA_TRIMS is a number. All other flags are defined or not, and so are the
// two function switch counts: never define those as 0.

#if defined(RTIF_SPLIT) || defined(SPLIT_PROFILE)

#include "rtif/split_profile_v1.h"

#else

// Counts, name lengths, screens, themes and shortcuts of color radios
#if defined(COLORLCD)
  #define DATA_COLORLCD
#endif

#if defined(STM32H7)
  #define DATA_COLORLCD_SENSORS 99
#else
  #define DATA_COLORLCD_SENSORS 60
#endif

#if defined(STM32H7) || defined(STM32H7RS) || defined(STM32H5)
  #define DATA_GVARS 15
#else
  #define DATA_GVARS 9
#endif

#define DATA_TRIMS NUM_TRIMS

#if defined(FUNCTION_SWITCHES)
  #define DATA_FUNCTION_SWITCHES NUM_FUNCTIONS_SWITCHES
  #define DATA_FUNCTION_SWITCH_GROUPS NUM_FUNCTIONS_GROUPS
#endif

#if defined(FUNCTION_SWITCHES_RGB_LEDS)
  #define DATA_FUNCTION_SWITCHES_RGB_LEDS
#endif

// Sources and switches
#if defined(DEBUG_LATENCY)
  #define DATA_LATENCY_SWITCH
#endif

#if defined(IMU)
  #define DATA_IMU
#endif

#if defined(PCBHORUS)
  #define DATA_SPACEMOUSE
#endif

#if defined(LUMINOSITY_SENSOR)
  #define DATA_LUMINOSITY_SENSOR
#endif

#if defined(VOICE_CONTROL_SENSOR)
  #define DATA_VOICE_CONTROL_SENSOR
#endif

// Special functions and other enums
#if defined(HAPTIC)
  #define DATA_HAPTIC
#endif

#if defined(STM32F2) || defined(STM32F4)
  #define DATA_UART_SAMPLE_MODE
#endif

#if defined(VIDEO_SWITCH)
  #define DATA_VIDEO_SWITCH
#endif

#if defined(DEBUG)
  #define DATA_FUNC_TEST
#endif

// Model and radio settings
#if !defined(PCBHORUS)
  #define DATA_CURR_MODEL
#endif

#if defined(USE_HATS_AS_KEYS)
  #define DATA_HATS_MODE
#endif

#if defined(STICK_DEAD_ZONE)
  #define DATA_STICK_DEAD_ZONE
#endif

#if defined(USB_CHARGE_CONTROL)
  #define DATA_USB_CHARGE_CONTROL
#endif

#if defined(STATUS_LED_PWM)
  #define DATA_STATUS_LED_PWM
#endif

#endif
