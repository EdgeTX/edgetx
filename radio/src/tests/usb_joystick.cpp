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

#include "gtests.h"

#if defined(USBJ_EX)

#include "usb_joystick.h"

class UsbJoystickTest : public EdgeTxTest {};

// A hat switch, and axes that change the usage page each time. The sanitizer
// finds a buffer that is too small.
TEST_F(UsbJoystickTest, LongestDescriptor)
{
  g_model.usbJoystickExtMode = 1;
  for (int i = 0; i < USBJ_MAX_JOYSTICK_CHANNELS; i++)
    g_model.usbJoystickCh[i].mode = i % 2 ? USBJOYS_CH_AXIS : USBJOYS_CH_SIM;
  auto& last = g_model.usbJoystickCh[USBJ_MAX_JOYSTICK_CHANNELS - 1];
  last.mode = USBJOYS_CH_SIM;
  last.param = USBJOYS_SIM_HAT;

  setupUSBJoystick();
  const usbReport_t desc = usbReportDesc();
  EXPECT_EQ(desc.size, 189);
  EXPECT_EQ(desc.ptr[desc.size - 1], 0xC0);  // END_COLLECTION

  g_model.usbJoystickExtMode = 0;
  setupUSBJoystick();
}

#endif
