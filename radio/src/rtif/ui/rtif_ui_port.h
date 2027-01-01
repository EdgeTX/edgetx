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

// The port that connects the UI to the RT. The target implements it. Only the
// link thread calls it.

#include <stddef.h>
#include <stdint.h>

void rtPortOpen();
void rtPortClose();

// Copies at most size received bytes and returns their number. Does not wait.
size_t rtPortRead(uint8_t* data, size_t size);

// Only while rtPortTxIdle() is true: all bytes of the last call are on the
// line. The function copies the bytes.
void rtPortWrite(const uint8_t* data, size_t len);
bool rtPortTxIdle();
