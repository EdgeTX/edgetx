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

#include "hal/serial_port.h"
#include "definitions.h"

#include <stdbool.h>
#include <stdint.h>

// USB driver
enum usbMode {
  USB_UNSELECTED_MODE,
  USB_JOYSTICK_MODE,
  USB_MASS_STORAGE_MODE,
  USB_SERIAL_MODE,
  USB_DFU_MODE,
#if defined(USB_SERIAL)
  USB_MAX_MODE=USB_SERIAL_MODE,
#else
  USB_MAX_MODE=USB_MASS_STORAGE_MODE,
#endif
};

// Control line state bits
#define CTRL_LINE_STATE_DTR (1 << 0)
#define CTRL_LINE_STATE_RTS (1 << 1)

int  usbPlugged();
void usbInit();
void usbStart();
void usbStop();
bool usbStarted();
bool usbPluggedInStorageMode();
bool usbPluggedInJoystickMode();
bool usbPluggedInVCPMode();

EXTERN_C(int getSelectedUsbMode());
void setSelectedUsbMode(int mode);

// USB CDC
uint32_t usbSerialFreeSpace();
uint32_t usbSerialDroppedCount();
void usbSerialSetLowLatency(bool enable);
// Number of times the host dropped DTR (closed the port), sent a break
uint32_t usbSerialHangupCount();
uint32_t usbSerialBreakCount();
extern const etx_serial_port_t UsbSerialPort;

// USB HID
#if defined(USBJ_EX)
void usbJoystickRestart();
#endif
void usbJoystickUpdate();

// USB joystick of an RT, there from the start to the end, only with
// RT_USB_JOYSTICK. The settings of the model must not change during
// usbJoystickSetup() and usbJoystickUpdate(); after the start, the caller holds
// the lock of the mixer task for both.
void usbJoystickStart();  // when the model is loaded
void usbJoystickSetup();  // after a change of the settings
void usbJoystickPoll();   // from housekeeping: connects some time after a change

// USB DFU
int usbRegisterDFUMedia(const void* dfu_media);
