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

#include "hal/serial_driver.h"

// CLI task function
void cliStart();

// Input injection commands (key, trim, switch, stick, touch, rotary) and
// file access commands (lsl, fread, fwrite, rm, mkdir) are for debug and
// benchmark (PERF_PROBES) builds only
#if defined(CLI) && (defined(DEBUG) || defined(PERF_PROBES)) && !defined(BOOT)
#define CLI_INPUT_INJECT
#define CLI_FILE_ACCESS
#endif

#if defined(CLI_INPUT_INJECT)
#include "hal/switch_driver.h"

// Key mask held by the "key" CLI command, 0 when none
uint32_t cliInjectedKeys();
// Trim switch mask held by the "trim" CLI command, 0 when none
uint32_t cliInjectedTrims();
// Switch position held by the "switch" CLI command: false when none
bool cliInjectedSwitch(uint8_t idx, SwitchHwPos* pos);
// Value in [-1024..1024] held by the "stick" CLI command for the analog
// input (ADC index): false when none
bool cliInjectedAnalog(uint8_t idx, int16_t* value);
// Runs a model load requested by the "model" CLI command (UI task)
void cliCheckModelRequest();
#endif

// Connect serial driver to CLI
void cliSetSerialDriver(void* ctx, const etx_serial_driver_t* drv);
