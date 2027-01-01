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

// First step of the RT under the bootloader, which has no boot guard.
// Without any reset flag the start counts as a power-on. For the RT on the RC
// MCU and for its tests on a PC.

#include <stdint.h>

// CRM CTRLSTS
#define CTRLSTS_PIN (1u << 26)
#define CTRLSTS_POWER_ON (1u << 27)  // or the supply was too low
#define CTRLSTS_SOFTWARE (1u << 28)
#define CTRLSTS_WATCHDOG (1u << 29)

// Changes only the no-init block, because it runs before .data and .bss are set
// up. Returns the cause of the start (RESET_*), which the caller has to pass to
// rtSetResetCause() after that.
uint32_t rtBoot(uint32_t ctrlsts);
void rtSetResetCause(uint32_t cause);
