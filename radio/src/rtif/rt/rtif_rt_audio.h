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

#include <stdint.h>

#include "edgetx_types.h"

// Audio entry points of the RT role: audio.h maps its macros to these
// instead of the audio queue.

extern tmr10ms_t timeAutomaticPromptsSilence;

void audioEvent(unsigned int index);
void audioTrimPress(int value);
void audioTimerCountdown(uint8_t timer, int value);

void playModelEvent(uint8_t category, uint8_t index, event_t event=0);

void rtifPlayDuration(int seconds, uint8_t flags, uint8_t id);
// name: file name of the special function, at most LEN_FUNCTION_NAME
// characters, not NUL-terminated when full
void rtifPlayFile(const char * name, uint8_t flags, uint8_t id);
void rtifPlayValue(mixsrc_t source, uint8_t id);
