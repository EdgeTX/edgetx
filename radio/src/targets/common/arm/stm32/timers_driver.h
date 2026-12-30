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

#include "edgetx_types.h"

extern "C" volatile tmr10ms_t g_tmr10ms;
static inline tmr10ms_t get_tmr10ms() { return g_tmr10ms; }

void watchdogSuspend(uint32_t timeout);

void timersInit();

uint32_t timersGetMsTick();
uint32_t timersGetUsTick();

// 10 ms ticks counted by the 1 ms timer interrupt. Unlike get_tmr10ms(),
// advanced by per10ms() in the RTOS timer task, it keeps counting when that
// task does not get the CPU: the mixer times everything it does with it, so
// that a starved timer task cannot freeze fades, delays or the emergency
// power off. Full 32 bit counter: differences are wrap safe as long as they
// are computed as (tmr10ms_t)(now - then).
tmr10ms_t timersGet10msTick();

// declared "weak", to be implemented by application
void per5ms();
void per10ms();
