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

// The public format of mixer programs: docs/development/mixer-programs.md
//
// Files of users contain it, and it is sent between the processors of a split
// radio. Never change or reuse a number, and never change what an instruction
// does. Everything new gets a new number and a new version.

#define MIXPROG_VERSION 1

// Limits of version 1, the same on all radios
#define MIXPROG_MAX_CODE 64
#define MIXPROG_MAX_REGISTERS 16
#define MIXPROG_MAX_STATE 8
#define MIXPROG_MAX_OUTPUTS 8
#define MIXPROG_MAX_INPUTS 8
#define MIXPROG_MAX_PARAMS 16
#define MIXPROG_MAX_CONSTS 32
#define MIXPROG_MAX_CURVES 4

enum MixProgHook : uint8_t {
  MIXPROG_HOOK_SOURCE = 1,
  MIXPROG_HOOK_SWITCH = 2,
};

enum MixProgOp : uint8_t {
  // 0x01 to 0x3F: d, a
  MIXPROG_MOV = 0x01,
  MIXPROG_NEG = 0x02,
  MIXPROG_ABS = 0x03,
  MIXPROG_NOT = 0x04,
  MIXPROG_SQRT = 0x05,
  MIXPROG_SIN = 0x06,
  // 0x40 to 0x7F: d, a, b
  MIXPROG_ADD = 0x40,
  MIXPROG_SUB = 0x41,
  MIXPROG_MUL = 0x42,
  MIXPROG_DIV = 0x43,
  MIXPROG_MIN = 0x44,
  MIXPROG_MAX = 0x45,
  MIXPROG_CLAMP = 0x46,
  MIXPROG_GT = 0x47,
  MIXPROG_GE = 0x48,
  MIXPROG_EQ = 0x49,
  MIXPROG_AND = 0x4A,
  MIXPROG_OR = 0x4B,
  // These also read d
  MIXPROG_CMOV = 0x4C,
  MIXPROG_MLA = 0x4D,
  MIXPROG_LERP = 0x4E,
  MIXPROG_RAMP = 0x4F,
  MIXPROG_SLEW = 0x50,
  // 0x80 to 0x9F: d, a, and b is a number and not an operand
  MIXPROG_CURVE = 0x80,
};

// Operands: 3 bits for the kind, 5 bits for the number
enum MixProgOperand : uint8_t {
  MIXPROG_REG = 0x00,
  MIXPROG_STATE = 0x20,
  MIXPROG_OUTPUT = 0x40,
  // From here on read only
  MIXPROG_INPUT = 0x60,
  MIXPROG_PARAM = 0x80,
  MIXPROG_DT = 0xA0,
  MIXPROG_FIRST = 0xA1,
  MIXPROG_CONST = 0xC0,
};

struct MixProgInsn {
  uint8_t op;
  uint8_t d;
  uint8_t a;
  uint8_t b;  // 0 if not used
};

struct MixProgHeader {
  uint8_t version;
  uint8_t hook;
  uint16_t codeCount;
  uint8_t constCount;
  uint8_t stateCount;
  uint8_t outputCount;
  uint8_t inputCount;
  uint8_t paramCount;
  uint8_t curveCount;
  uint8_t reserved[2];  // 0
};

// Constants and code follow the header without gaps, all in little endian
template <uint8_t consts, uint16_t code>
struct MixProgImage {
  MixProgHeader header;
  float constants[consts];
  MixProgInsn instructions[code];
};

static_assert(sizeof(MixProgInsn) == 4 && sizeof(MixProgHeader) == 12 &&
                  sizeof(MixProgImage<1, 1>) == 20,
              "the format must not depend on the compiler");
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,
              "the format is little endian");

#define MIXPROG_MAX_IMAGE \
  sizeof(MixProgImage<MIXPROG_MAX_CONSTS, MIXPROG_MAX_CODE>)
