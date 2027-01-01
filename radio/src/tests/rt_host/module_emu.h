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

// The UARTs, the supply and the BOOT strap of both RF modules. A UART sends
// with its baud rate, 10 bits for each byte.

#include <stddef.h>
#include <stdint.h>

#include <vector>

// Before the tasks run: 1 ms has passed, and this is what the module has sent
void moduleEmuReceive(int module, const uint8_t* data, size_t size);

struct ModuleEmu {
  std::vector<uint8_t> sent;  // to the module since the last call
  uint32_t baudrate;          // 0: no UART is open
  uint8_t uarts;              // number of open ones
  bool supply;
  bool bootStrap;
  uint32_t frames;            // for the module since the start
};
ModuleEmu moduleEmuAnswer(int module);
// Of the first serial port, 0: closed
uint32_t moduleEmuAuxBaudrate();
// The supplies that the bootloader has kept, one bit for each module
void moduleEmuStart(uint32_t pins);
// The module takes no more bytes
void moduleEmuStop(int module);
