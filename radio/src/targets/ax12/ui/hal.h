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

// RadioMaster AX12 Android UI (native build only): no MCU peripherals,
// everything comes from boards/hw_defs/ax12.json.

#pragma once

#include "hal_settings.h"

#include "../hal_link.h"

// Modules, as in ../hal.h
#define DEFAULT_INT_CROSSFIRE_BR_IDX    3
#define MUTUALLY_EXCLUSIVE_MODULES
#define EXTMODULE_USART                 USART3
#define EXTMODULE_MULTI_USART           UART4
