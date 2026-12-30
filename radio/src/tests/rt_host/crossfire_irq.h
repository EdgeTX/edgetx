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

// Included before pulses/crossfire.cpp for the AX12: it then sets its callbacks
// for the end of a frame as in the firmware, and module_emu.cpp calls them.

#include "edgetx.h"
#include "hal/module_driver.h"
#include "hal/module_port.h"
#include "mixer_scheduler.h"
#include "pulses/crossfire.h"
#include "telemetry/crossfire.h"

#undef SIMU
#define AT32
#define TELEMETRY_RX_FRAME_EXTI_LINE 4  // not used
