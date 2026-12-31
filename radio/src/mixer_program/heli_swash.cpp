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

#include "heli_swash.h"

#include <string.h>

#include "edgetx.h"
#include "mixer_program.h"

int getSourceTrimValue(int source, int stickValue);

enum {
  // Inputs, 1 is 100%
  ELE = MIXPROG_INPUT,
  ELE_TRIM,
  AIL,
  AIL_TRIM,
  COL,
  // Parameters
  RING = MIXPROG_PARAM,
  W_ELE,
  W_AIL,
  W_COL,
  // Outputs
  CYC1 = MIXPROG_OUTPUT,
  CYC2,
  CYC3,
  // Constants
  ONE = MIXPROG_CONST,
  HALF,
  SIN60,
  // Registers
  R_ELE = MIXPROG_REG,
  R_AIL,
  R_COL,
  R_TMP,
};

static const float constants[] = {1, 0.5f, 0.8660254f};

// All types: ring, trims and weights
static const MixProgInsn beginCode[] = {
    {MIXPROG_MUL, R_ELE, ELE, ELE},
    {MIXPROG_MUL, R_AIL, AIL, AIL},
    {MIXPROG_ADD, R_TMP, R_ELE, R_AIL},
    {MIXPROG_SQRT, R_TMP, R_TMP, 0},
    {MIXPROG_DIV, R_TMP, RING, R_TMP},
    {MIXPROG_MIN, R_TMP, R_TMP, ONE},
    {MIXPROG_MUL, R_ELE, ELE, R_TMP},
    {MIXPROG_ADD, R_ELE, R_ELE, ELE_TRIM},
    {MIXPROG_MUL, R_ELE, R_ELE, W_ELE},
    {MIXPROG_MUL, R_AIL, AIL, R_TMP},
    {MIXPROG_ADD, R_AIL, R_AIL, AIL_TRIM},
    {MIXPROG_MUL, R_AIL, R_AIL, W_AIL},
    {MIXPROG_MUL, R_COL, COL, W_COL},
};

static const MixProgInsn code120[] = {
    {MIXPROG_SUB, CYC1, R_COL, R_ELE},
    {MIXPROG_MUL, R_ELE, R_ELE, HALF},
    {MIXPROG_ADD, R_COL, R_COL, R_ELE},
    {MIXPROG_MUL, R_AIL, R_AIL, SIN60},
    {MIXPROG_ADD, CYC2, R_COL, R_AIL},
    {MIXPROG_SUB, CYC3, R_COL, R_AIL},
};

static const MixProgInsn code120x[] = {
    {MIXPROG_SUB, CYC1, R_COL, R_AIL},
    {MIXPROG_MUL, R_AIL, R_AIL, HALF},
    {MIXPROG_ADD, R_COL, R_COL, R_AIL},
    {MIXPROG_MUL, R_ELE, R_ELE, SIN60},
    {MIXPROG_ADD, CYC2, R_COL, R_ELE},
    {MIXPROG_SUB, CYC3, R_COL, R_ELE},
};

static const MixProgInsn code140[] = {
    {MIXPROG_SUB, CYC1, R_COL, R_ELE},
    {MIXPROG_ADD, R_COL, R_COL, R_ELE},
    {MIXPROG_ADD, CYC2, R_COL, R_AIL},
    {MIXPROG_SUB, CYC3, R_COL, R_AIL},
};

static const MixProgInsn code90[] = {
    {MIXPROG_SUB, CYC1, R_COL, R_ELE},
    {MIXPROG_ADD, CYC2, R_COL, R_AIL},
    {MIXPROG_SUB, CYC3, R_COL, R_AIL},
};

bool heliSwashLoad(uint8_t type, MixProg* prog)
{
  const MixProgInsn* code;
  uint8_t count;
  switch (type) {
    case SWASH_TYPE_120:  code = code120; count = DIM(code120); break;
    case SWASH_TYPE_120X: code = code120x; count = DIM(code120x); break;
    case SWASH_TYPE_140:  code = code140; count = DIM(code140); break;
    case SWASH_TYPE_90:   code = code90; count = DIM(code90); break;
    default:              return false;
  }

  MixProgImage<DIM(constants), DIM(beginCode) + DIM(code120)> image;
  image.header = {MIXPROG_VERSION, MIXPROG_HOOK_SOURCE,
                  (uint16_t)(DIM(beginCode) + count),
                  DIM(constants), 0 /* state */, 3, 5, 4, 0 /* curves */,
                  {0, 0}};
  memcpy(image.constants, constants, sizeof(constants));
  memcpy(image.instructions, beginCode, sizeof(beginCode));
  memcpy(image.instructions + DIM(beginCode), code,
         count * sizeof(MixProgInsn));
  const uint32_t size =
      sizeof(image) - (DIM(code120) - count) * sizeof(MixProgInsn);
  return mixProgLoad(&image, size, prog, nullptr) == MIXPROG_OK;
}

static float percentToFloat(int value) { return value / 100.0f; }

void heliSwashRun(int16_t* cyc)
{
  static MixProg prog;
  static MixProgInstance inst;
  static SwashRingData loaded;
  static bool active = false;

  // The pages of the UI write to the model directly
  const SwashRingData swash = g_model.swashR;
  if (memcmp(&loaded, &swash, sizeof(loaded))) {
    if (swash.type != loaded.type) active = heliSwashLoad(swash.type, &prog);
    if (active) {
      const float params[] = {
          swash.value ? percentToFloat(swash.value) : 1e6f,  // 0: no ring
          percentToFloat(swash.elevatorWeight),
          percentToFloat(swash.aileronWeight),
          percentToFloat(swash.collectiveWeight)};
      mixProgInit(&inst, &prog, params);
    }
    loaded = swash;
  }
  if (!active) {
    memset(cyc, 0, 3 * sizeof(cyc[0]));
    return;
  }

  constexpr float scale = 1.0f / RESX;
  const float values[] = {
      getValue(swash.elevatorSource) * scale,
      getSourceTrimValue(swash.elevatorSource, 0) * scale,
      getValue(swash.aileronSource) * scale,
      getSourceTrimValue(swash.aileronSource, 0) * scale,
      getValue(swash.collectiveSource) * scale,
  };
  const MixProgInputs in = {values, 0, nullptr, nullptr};
  float outputs[3];
  mixProgRun(&inst, &in, true, outputs);  // no state: every pass is the same
  for (uint8_t i = 0; i < 3; i++) cyc[i] = mixProgToSource(outputs[i]);
}
