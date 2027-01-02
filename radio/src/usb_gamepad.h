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

#include <stdbool.h>
#include <stdint.h>

// Wired Xbox 360 controller input report
#define USB_GAMEPAD_REPORT_SIZE 20

// Number of channels used by the fixed mapping below
#define USB_GAMEPAD_CHANNELS 20

/*
  Builds an Xbox 360 input report from channel outputs (+/-1024 = +/-100%).

  The mapping is fixed (channel order AETR, sticks laid out as Mode 2):

    CH1  Right stick X (aileron)     CH11 LB
    CH2  Right stick Y (elevator)    CH12 RB
    CH3  Left stick Y  (throttle)    CH13 Left stick click
    CH4  Left stick X  (rudder)      CH14 Right stick click
    CH5  A                           CH15 D-pad up
    CH6  Left trigger  (analog)      CH16 D-pad down
    CH7  Right trigger (analog)      CH17 D-pad left
    CH8  B                           CH18 D-pad right
    CH9  X                           CH19 Start
    CH10 Y                           CH20 Back

  Buttons are pressed while their channel is > 0. The triggers are analog so
  that 3-position switches and pots can be used. A channel without any mix sits
  at 0, which would read as a half pulled trigger, so the caller has to tell
  whether the trigger channels are in use.

  The Guide button is deliberately not mapped: the host OS acts on it.
*/
void usbGamepadPackReport(const int16_t* channels, bool leftTriggerUsed,
                       bool rightTriggerUsed, uint8_t* report);
