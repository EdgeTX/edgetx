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

// Included by the Artery device header (at32f403a_407.h): selects the
// peripheral headers (register structs and instances) used by the AT32
// drivers. The sources of the Artery library are only used for USB, see
// CMakeLists.txt.

#pragma once

#define HEXT_VALUE 12000000U  // AX12 crystal

#include "at32f403a_407_crm.h"
#include "at32f403a_407_gpio.h"
#include "at32f403a_407_tmr.h"
#include "at32f403a_407_usart.h"
#include "at32f403a_407_dma.h"
#include "at32f403a_407_adc.h"
#include "at32f403a_407_flash.h"
#include "at32f403a_407_wdt.h"
#include "at32f403a_407_debug.h"
#include "at32f403a_407_misc.h"

#define USB_MODULE_ENABLED
#include "at32f403a_407_usb.h"
#define ACC_MODULE_ENABLED
#include "at32f403a_407_acc.h"
