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

#include "usb_gamepad.h"

#include <string.h>

static uint16_t toUnsigned11(int16_t value)
{
  if (value <= -1024) return 0;
  if (value >= 1024) return 2048;
  return value + 1024;
}

static void packAxis(uint8_t* dst, int16_t value)
{
  // 0..2048 -> -32768..32767
  int32_t axis = ((int32_t)toUnsigned11(value) * 65535) / 2048 - 32768;
  dst[0] = (uint8_t)(axis & 0xFF);
  dst[1] = (uint8_t)((axis >> 8) & 0xFF);
}

static uint8_t packTrigger(int16_t value)
{
  return ((uint32_t)toUnsigned11(value) * 255) / 2048;
}

void usbGamepadPackReport(const int16_t* channels, bool leftTriggerUsed,
                       bool rightTriggerUsed, uint8_t* report)
{
  static const struct {
    uint8_t channel;
    uint8_t bit;  // bit number in the 16 bit button field
  } buttons[] = {
      {4, 12},   // A
      {7, 13},   // B
      {8, 14},   // X
      {9, 15},   // Y
      {10, 8},   // LB
      {11, 9},   // RB
      {12, 6},   // left stick click
      {13, 7},   // right stick click
      {14, 0},   // D-pad up
      {15, 1},   // D-pad down
      {16, 2},   // D-pad left
      {17, 3},   // D-pad right
      {18, 4},   // Start
      {19, 5},   // Back
  };

  memset(report, 0, USB_GAMEPAD_REPORT_SIZE);

  report[0] = 0x00;  // message type: input report
  report[1] = USB_GAMEPAD_REPORT_SIZE;

  uint16_t pressed = 0;
  for (const auto& button : buttons) {
    if (channels[button.channel] > 0) pressed |= 1u << button.bit;
  }
  report[2] = (uint8_t)(pressed & 0xFF);
  report[3] = (uint8_t)(pressed >> 8);

  report[4] = leftTriggerUsed ? packTrigger(channels[5]) : 0;
  report[5] = rightTriggerUsed ? packTrigger(channels[6]) : 0;

  packAxis(report + 6, channels[3]);   // left X
  packAxis(report + 8, channels[2]);   // left Y
  packAxis(report + 10, channels[0]);  // right X
  packAxis(report + 12, channels[1]);  // right Y

  // bytes 14..19 are reserved
}
