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

// What the serial port to the RC MCU does besides the link (rtif_ui_port.h).
// For the GUI: the functions can be called from any thread.

#include "rt_iap.h"

enum class RtPortMode : uint8_t {
  LISTENING,  // for 1 s, sends nothing: which program runs?
  LINK,       // the link uses the port
  ORIGINAL,   // original firmware: the port is closed, for the original app
  // RtIap uses the port, until rtPortFlashEnd(). Or until the original firmware
  // is heard after WRITTEN: then ORIGINAL.
  FLASH,
  CLOSED,  // only with RT_UPDATE: until rtPortStart()
};

struct RtPortStatus {
  RtPortMode mode;
  int error;      // errno of open(), 0: the port is open
  bool isSilent;  // LINK: for 15 s no byte has come, longer than a reset takes
  RtIap::State flash;
  uint8_t percent;  // of flash
};

RtPortStatus rtPortStatus();

// No other app uses the port. Only if it is CLOSED.
void rtPortStart();

// See RtIap for these. The result is in rtPortStatus().flash.
void rtPortFlashEnter(const uint8_t* parkingPage);
bool rtPortFlashPage0(uint8_t* page);  // copies it, false if not READY
bool rtPortFlashRead(uint8_t* area);
bool rtPortFlashWrite(const uint8_t* image, size_t size, bool clearRest);

// Also the confirmation that the stick is down: only now the port sends again,
// and RF can start. False while the flash is written.
bool rtPortFlashEnd();
