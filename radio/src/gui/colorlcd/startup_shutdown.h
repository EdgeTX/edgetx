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

#include <stdint.h>

#include <functional>

class Window;

Window* drawFatalErrorScreen(const char* message);
void runFatalErrorScreen(const char* message);

// Boot-time modal loop: pumps the UI (MainWindow::run) and the power button until
// closeCondition() returns true. Used only by the boot blockers (keys-stuck,
// splash, fatal error), which run sequentially in edgeTxInit() before perMain()
// exists, so there is no main loop to poll them and they must block here.
//
// Do NOT call this from inside the main run loop or an event handler: it pumps
// run(), so a re-entrant call would nest the run loop -- exactly the footgun that
// MainWindow::blockUntilClose() used to be (now removed). isError forces the
// backlight on and first waits for the power button to be released.
void bootBlockUntilClose(const std::function<bool(void)>& closeCondition,
                         bool isError = false);

// Screen templates
void drawSleepBitmap();
void drawShutdownAnimation(uint32_t duration, uint32_t totalDuration,
                           const char* message);
void cancelShutdownAnimation();
