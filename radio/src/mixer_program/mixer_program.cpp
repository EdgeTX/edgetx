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

#include "mixer_program.h"

#include <string.h>

// All values of a run are in one array
enum {
  SLOT_REG = 0,
  SLOT_STATE = SLOT_REG + MIXPROG_MAX_REGISTERS,
  SLOT_OUTPUT = SLOT_STATE + MIXPROG_MAX_STATE,
  SLOT_INPUT = SLOT_OUTPUT + MIXPROG_MAX_OUTPUTS,
  SLOT_PARAM = SLOT_INPUT + MIXPROG_MAX_INPUTS,
  SLOT_DT = SLOT_PARAM + MIXPROG_MAX_PARAMS,
  SLOT_FIRST,
  SLOT_CONST,
  SLOT_COUNT = SLOT_CONST + MIXPROG_MAX_CONSTS,
  SLOT_NONE = 0xFF,
};

// Works with every compiler option for floating point numbers
static inline bool isFinite(float x)
{
  uint32_t bits;
  memcpy(&bits, &x, sizeof(bits));
  return (bits & 0x7F800000) != 0x7F800000;
}

static uint8_t operandSlot(const MixProg* prog, uint8_t operand)
{
  const uint8_t i = operand & 0x1F;
  switch (operand & 0xE0) {
    case MIXPROG_REG:
      return i < MIXPROG_MAX_REGISTERS ? SLOT_REG + i : SLOT_NONE;
    case MIXPROG_STATE:
      return i < prog->stateCount ? SLOT_STATE + i : SLOT_NONE;
    case MIXPROG_OUTPUT:
      return i < prog->outputCount ? SLOT_OUTPUT + i : SLOT_NONE;
    case MIXPROG_INPUT:
      return i < prog->inputCount ? SLOT_INPUT + i : SLOT_NONE;
    case MIXPROG_PARAM:
      return i < prog->paramCount ? SLOT_PARAM + i : SLOT_NONE;
    case MIXPROG_DT:
      return operand <= MIXPROG_FIRST ? SLOT_DT + i : SLOT_NONE;
    case MIXPROG_CONST:
      return i < prog->constCount ? SLOT_CONST + i : SLOT_NONE;
    default:
      return SLOT_NONE;
  }
}

// written: a bit for every slot that can be written
static MixProgError loadInsn(const MixProg* prog, MixProgInsn* insn,
                             uint32_t* written)
{
  const uint8_t op = insn->op;
  const bool isUnary = op >= MIXPROG_MOV && op <= MIXPROG_SIN;
  const bool isBinary = op >= MIXPROG_ADD && op <= MIXPROG_SLEW;
  const bool readsD = op >= MIXPROG_CMOV && op <= MIXPROG_SLEW;
  if (!isUnary && !isBinary && op != MIXPROG_CURVE) return MIXPROG_ERR_OP;

  const uint8_t a = operandSlot(prog, insn->a);
  const uint8_t b = isBinary ? operandSlot(prog, insn->b) : insn->b;
  const uint8_t d = operandSlot(prog, insn->d);
  if (a == SLOT_NONE || b == SLOT_NONE || d >= SLOT_INPUT ||
      (isUnary && b) || (op == MIXPROG_CURVE && b >= prog->curveCount))
    return MIXPROG_ERR_OPERAND;

  if ((a < SLOT_INPUT && !(*written & 1u << a)) ||
      (isBinary && b < SLOT_INPUT && !(*written & 1u << b)) ||
      (readsD && !(*written & 1u << d)))
    return MIXPROG_ERR_NOT_SET;
  *written |= 1u << d;

  insn->a = a;
  insn->b = b;
  insn->d = d;
  return MIXPROG_OK;
}

MixProgError mixProgLoad(const void* image, uint32_t size, MixProg* prog,
                         uint16_t* pos)
{
  static_assert(SLOT_INPUT <= 32, "written has too few bits");
  uint16_t dummy;
  if (!pos) pos = &dummy;
  *pos = 0;
  memset(prog, 0, sizeof(*prog));

  MixProgHeader h;
  // The version comes first: a newer header can be longer
  if (!size) return MIXPROG_ERR_SIZE;
  const uint8_t* bytes = (const uint8_t*)image;
  if (!bytes[0] || bytes[0] > MIXPROG_VERSION) return MIXPROG_ERR_VERSION;
  if (size < sizeof(h)) return MIXPROG_ERR_SIZE;
  memcpy(&h, bytes, sizeof(h));

  if (h.hook != MIXPROG_HOOK_SOURCE && h.hook != MIXPROG_HOOK_SWITCH)
    return MIXPROG_ERR_HOOK;
  if (!h.codeCount || h.codeCount > MIXPROG_MAX_CODE ||
      h.constCount > MIXPROG_MAX_CONSTS || h.stateCount > MIXPROG_MAX_STATE ||
      !h.outputCount || h.outputCount > MIXPROG_MAX_OUTPUTS ||
      (h.hook == MIXPROG_HOOK_SWITCH && h.outputCount > 1) ||
      h.inputCount > MIXPROG_MAX_INPUTS || h.paramCount > MIXPROG_MAX_PARAMS ||
      h.curveCount > MIXPROG_MAX_CURVES)
    return MIXPROG_ERR_COUNT;
  if (h.reserved[0] || h.reserved[1]) return MIXPROG_ERR_RESERVED;
  const uint32_t constSize = h.constCount * sizeof(float);
  const uint32_t codeSize = h.codeCount * sizeof(MixProgInsn);
  if (size != sizeof(h) + constSize + codeSize) return MIXPROG_ERR_SIZE;

  prog->hook = h.hook;
  prog->codeCount = h.codeCount;
  prog->constCount = h.constCount;
  prog->stateCount = h.stateCount;
  prog->outputCount = h.outputCount;
  prog->inputCount = h.inputCount;
  prog->paramCount = h.paramCount;
  prog->curveCount = h.curveCount;
  memcpy(prog->constants, bytes + sizeof(h), constSize);
  memcpy(prog->code, bytes + sizeof(h) + constSize, codeSize);

  for (uint8_t i = 0; i < prog->constCount; i++)
    if (!isFinite(prog->constants[i])) return MIXPROG_ERR_CONST;

  uint32_t written = ((1u << prog->stateCount) - 1) << SLOT_STATE;
  for (uint8_t i = 0; i < prog->codeCount; i++) {
    const MixProgError error = loadInsn(prog, &prog->code[i], &written);
    if (error) {
      *pos = i;
      return error;
    }
  }
  const uint32_t outputs = ((1u << prog->outputCount) - 1) << SLOT_OUTPUT;
  return (written & outputs) == outputs ? MIXPROG_OK : MIXPROG_ERR_OUTPUT;
}

bool mixProgInit(MixProgInstance* inst, const MixProg* prog,
                 const float* params)
{
  memset(inst, 0, sizeof(*inst));
  for (uint8_t i = 0; i < prog->paramCount; i++) {
    if (!isFinite(params[i])) return false;
    inst->params[i] = params[i];
  }
  inst->prog = prog;
  return true;
}

// Without the C library, whose sinf() needs several KB. The error is below
// 0.0002.
static float sinDegrees(float x)
{
  x /= 360;
  if (x > 1e6f || x < -1e6f) return 0;  // no useful precision left
  x -= (int32_t)x;                      // -1 to 1 turns
  if (x > 0.5f) x -= 1;
  if (x < -0.5f) x += 1;
  if (x > 0.25f) x = 0.5f - x;
  if (x < -0.25f) x = -0.5f - x;
  x *= 6.2831853f;
  const float x2 = x * x;
  return x * (1 - x2 * (1 / 6.0f - x2 * (1 / 120.0f - x2 * (1 / 5040.0f))));
}

void mixProgRun(MixProgInstance* inst, const MixProgInputs* in, bool commit,
                float* outputs)
{
  const MixProg* prog = inst->prog;
  // Not on the small stack of the mixer: only one program runs at a time
  static float v[SLOT_COUNT];
  memcpy(v + SLOT_STATE, inst->state, prog->stateCount * sizeof(float));
  memcpy(v + SLOT_INPUT, in->values, prog->inputCount * sizeof(float));
  memcpy(v + SLOT_PARAM, inst->params, prog->paramCount * sizeof(float));
  memcpy(v + SLOT_CONST, prog->constants, prog->constCount * sizeof(float));
  // also 0 if dt is not a number
  const float dt = in->dt;
  v[SLOT_DT] = dt > 0 ? (dt < MIXPROG_MAX_DT ? dt : MIXPROG_MAX_DT) : 0;
  v[SLOT_FIRST] = inst->started ? 0 : 1;

  const MixProgInsn* const end = prog->code + prog->codeCount;
  for (const MixProgInsn* insn = prog->code; insn < end; insn++) {
    const float a = v[insn->a];
    float r;
    if (insn->op < MIXPROG_ADD) {
      switch (insn->op) {
        case MIXPROG_MOV:   r = a; break;
        case MIXPROG_NEG:   r = -a; break;
        case MIXPROG_ABS:   r = a < 0 ? -a : a; break;
        case MIXPROG_NOT:   r = a == 0; break;
        case MIXPROG_SQRT:  r = a > 0 ? __builtin_sqrtf(a) : 0; break;
        case MIXPROG_SIN:   r = sinDegrees(a); break;
        default:            r = 0; break;  // mixProgLoad() refuses it
      }
    } else if (insn->op == MIXPROG_CURVE) {
      r = in->curve ? in->curve(in->curveCtx, insn->b, a) : 0;
    } else {
      const float b = v[insn->b];
      switch (insn->op) {
        case MIXPROG_ADD:   r = a + b; break;
        case MIXPROG_SUB:   r = a - b; break;
        case MIXPROG_MUL:   r = a * b; break;
        case MIXPROG_DIV:   r = b != 0 ? a / b : 0; break;
        case MIXPROG_MIN:   r = a < b ? a : b; break;
        case MIXPROG_MAX:   r = a > b ? a : b; break;
        case MIXPROG_CLAMP: {
          const float limit = b < 0 ? -b : b;
          r = a > limit ? limit : a < -limit ? -limit : a;
          break;
        }
        case MIXPROG_GT:    r = a > b; break;
        case MIXPROG_GE:    r = a >= b; break;
        case MIXPROG_EQ:    r = a == b; break;
        case MIXPROG_AND:   r = a != 0 && b != 0; break;
        case MIXPROG_OR:    r = a != 0 || b != 0; break;
        case MIXPROG_CMOV:  r = a != 0 ? b : v[insn->d]; break;
        case MIXPROG_MLA:   r = v[insn->d] + a * b; break;
        case MIXPROG_LERP: {
          // not a + (b - a) * t, which can miss b at the end
          const float t = v[insn->d];
          r = a * (1 - t) + b * t;
          break;
        }
        case MIXPROG_RAMP: {
          const float x = v[insn->d] - a;
          r = b != 0 ? x / b : x > 0;  // no duration: a step
          r = r > 1 ? 1 : r > 0 ? r : 0;
          break;
        }
        case MIXPROG_SLEW: {
          const float d = v[insn->d];
          const float step = b < 0 ? -b : b;
          const float diff = a - d;
          r = diff > step ? d + step : diff < -step ? d - step : a;
          break;
        }
        default:            r = 0; break;
      }
    }
    v[insn->d] = isFinite(r) ? r : 0;
  }

  memcpy(outputs, v + SLOT_OUTPUT, prog->outputCount * sizeof(float));
  if (commit) {
    memcpy(inst->state, v + SLOT_STATE, prog->stateCount * sizeof(float));
    inst->started = true;
  }
}

int16_t mixProgToSource(float value)
{
  value *= 1024;
  if (value >= INT16_MAX) return INT16_MAX;
  if (value <= -INT16_MAX) return -INT16_MAX;
  return (int16_t)(value < 0 ? value - 0.5f : value + 0.5f);
}
