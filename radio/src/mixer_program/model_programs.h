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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#pragma once

#include <stdint.h>

// Programs of the model, as sources for the mixes.
//
// Prototype: they are in a text file next to the model, for example
// MODELS/model1.prg for MODELS/model1.yml. The model itself only refers to the
// sources. The file has one "key: value" in each line:
//
//   program: name          starts an instance
//   image: 0101...         output of "mixprog asm" in one line
//   source: I0             the inputs in their order, each either a source,
//   trim: I0               the trim of a source,
//   switch: SA2            or a switch (0 or 1)
//   param: 1.5             the parameters in their order
//   curve: 1               the curves in their order, from 1
//
// Lines that start with # are comments.

// Reads the file of the model, and starts all programs again. Without a file,
// or after an error in it, no program runs.
void modelProgramsLoad(const char* modelFilename);

// The same with a text. 0, or the line with the error.
uint16_t modelProgramsParse(const char* text, uint32_t len);

void modelProgramsClear();

// Only called by the mixer: the time of a cycle, and then every pass.
//
// The period of the mixer depends on the module and its feedback, so the time
// is measured and not derived from the period. It is taken once for each
// cycle: all programs, and all passes of a fade, work with the same time. What
// a program gets is the time since the last pass with commit, see mixProgRun().
void modelProgramsSetTime(uint32_t us);
void modelProgramsRun(bool commit);

// Value from the last pass. output: program * MAX_PROGRAM_OUTPUTS + output
int16_t modelProgramsValue(uint8_t output);

bool modelProgramsHasOutput(uint8_t output);
