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

// Host stub of edgetx.h for the host tests (run.sh): only what
// usb_joystick.cpp uses

#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <cmath>

#include "definitions.h"
#include "edgetx_helpers.h"
#include "maths.h"
#include "usb_joystick.h"

#include "usb_joystick_channel.h"  // run.sh takes it from datastructs_private.h

struct ModelCoreData {
  uint8_t usbJoystickExtMode;
  uint8_t usbJoystickIfMode;
  uint8_t usbJoystickCircularCut;
  USBJoystickChData usbJoystickCh[USBJ_MAX_JOYSTICK_CHANNELS];
};
struct RadioCoreData {
  int8_t vBatMin, vBatMax;
};

extern ModelCoreData g_model;
extern RadioCoreData g_eeGeneral;
extern int16_t channelOutputs[32];
extern uint8_t g_vbat100mV;
extern volatile uint32_t g_tmr10ms;

USBJoystickChData* usbJChAddress(uint8_t idx);
