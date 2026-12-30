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

// Settings for the USB device core of the Artery library, which includes this
// file

#pragma once

#include <stddef.h>

#include "at32f403a_407.h"

#if defined(__cplusplus)
extern "C" {
#endif

#define USB_EPT_MAX_NUM 8
#define USB_EPT_AUTO_MALLOC_BUFFER  // places in the packet memory

// Only for a remote wakeup, which no driver here uses
void usb_delay_ms(uint32_t ms);

#if defined(__cplusplus)
}
#endif
