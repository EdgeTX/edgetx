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

// The link to Android, for the RT on the RC MCU and for its tests on a PC.

#include <stdint.h>

// Analog input of the left vertical axis, whatever the stick mode, as the
// bootloader reads it
constexpr uint8_t LEFT_VERTICAL = 1;

// Each byte from Android, only in the link task. The first block of a firmware
// for the bootloader resets the RT, so that the next ones reach it. It is
// ignored with a UI, and with the left stick down, because then the bootloader
// starts the RT again at once.
// Without a UI the RT also answers the original app, which needs that to install
// its firmware. port: that of rtifLinkPort, for the answer.
void rtUiByte(void* port, uint8_t byte);
