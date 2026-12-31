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

#include "mixer_program_format.h"

// Small programs that run in the mixer, see docs/development/mixer-programs.md
//
// Prototype: the mixer does not use it yet.

#define MIXPROG_MAX_DT 0.1f  // seconds

// A program that has been checked and translated for the interpreter. Not
// public: it can change with every firmware.
struct MixProg {
  uint8_t hook;
  uint8_t codeCount;
  uint8_t constCount;
  uint8_t stateCount;
  uint8_t outputCount;
  uint8_t inputCount;
  uint8_t paramCount;
  uint8_t curveCount;
  float constants[MIXPROG_MAX_CONSTS];
  MixProgInsn code[MIXPROG_MAX_CODE];
};

enum MixProgError : uint8_t {
  MIXPROG_OK,
  MIXPROG_ERR_SIZE,      // shorter or longer than the header says
  MIXPROG_ERR_VERSION,   // needs a newer firmware
  MIXPROG_ERR_HOOK,
  MIXPROG_ERR_COUNT,     // more than the limit, or no code or output
  MIXPROG_ERR_RESERVED,  // not 0
  MIXPROG_ERR_CONST,     // not a finite number
  MIXPROG_ERR_OP,        // unknown instruction
  MIXPROG_ERR_OPERAND,   // the program does not have it, or cannot write to it
  MIXPROG_ERR_NOT_SET,   // register or output is read before it is written
  MIXPROG_ERR_OUTPUT,    // output is never written
};

// Checks and translates an image, which does not have to be aligned. pos (can
// be null) is set to the instruction with the error, or to 0. After an error,
// prog must not be used.
MixProgError mixProgLoad(const void* image, uint32_t size, MixProg* prog,
                         uint16_t* pos);

struct MixProgInstance {
  const MixProg* prog;
  float params[MIXPROG_MAX_PARAMS];
  float state[MIXPROG_MAX_STATE];
  bool started;  // a run has been committed
};

// Starts again without state. False if a parameter is not a finite number.
bool mixProgInit(MixProgInstance* inst, const MixProg* prog,
                 const float* params);

// Value of a curve that is mapped to the program, 1 is 100%
typedef float (*MixProgCurve)(void* ctx, uint8_t curve, float x);

struct MixProgInputs {
  const float* values;  // prog->inputCount finite numbers
  float dt;             // seconds since the last run with commit
  MixProgCurve curve;
  void* curveCtx;
};

// Sets prog->outputCount outputs. Without commit, the instance does not
// change: for the flight modes that are being faded out.
void mixProgRun(MixProgInstance* inst, const MixProgInputs* in, bool commit,
                float* outputs);

// Value of an output (1 is 100%) as a mixer source, rounded and limited
int16_t mixProgToSource(float value);
