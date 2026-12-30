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

#include "rtif/rtif_owned.h"

#include <string.h>

namespace rtif
{

static_assert(sizeof(trim_t) == 2 && sizeof(gvar_t) == 2 &&
                  sizeof(ModelCoreData::failsafeChannels) ==
                      2 * MAX_OUTPUT_CHANNELS,
              "owned values are 16 bits");

// First index of each kind
constexpr int FIRST_GVAR = MAX_FLIGHT_MODES * MAX_TRIMS;
constexpr int FIRST_LS_STATE = FIRST_GVAR + MAX_FLIGHT_MODES * MAX_GVARS;
constexpr int FIRST_FAILSAFE = FIRST_LS_STATE + MAX_LOGICAL_SWITCHES;

// The 16 bits of a value, not for logical switches
static const uint8_t* address(const ModelCoreData& model, int index)
{
  if (index < FIRST_GVAR)
    return (const uint8_t*)&model.flightModeData[index / MAX_TRIMS]
        .trim[index % MAX_TRIMS];
  if (index < FIRST_LS_STATE) {
    index -= FIRST_GVAR;
    return (const uint8_t*)&model.flightModeData[index / MAX_GVARS]
        .gvars[index % MAX_GVARS];
  }
  return (const uint8_t*)&model.failsafeChannels[index - FIRST_FAILSAFE];
}

static bool isLsState(int index)
{
  return index >= FIRST_LS_STATE && index < FIRST_FAILSAFE;
}

uint16_t readOwned(const ModelCoreData& model, int index)
{
  if (isLsState(index)) return model.logicalSw[index - FIRST_LS_STATE].lsState;
  uint16_t raw;
  memcpy(&raw, address(model, index), sizeof(raw));
  return raw;
}

void writeOwned(ModelCoreData& model, int index, uint16_t raw)
{
  if (isLsState(index))
    model.logicalSw[index - FIRST_LS_STATE].lsState = raw;
  else
    memcpy((uint8_t*)address(model, index), &raw, sizeof(raw));
}

OwnedValue toOwnedValue(int index, uint16_t raw)
{
  if (index < FIRST_GVAR)
    return {OWNED_TRIM,
            (uint8_t)(index / MAX_TRIMS << 4 | index % MAX_TRIMS), raw};
  if (index < FIRST_LS_STATE) {
    index -= FIRST_GVAR;
    return {OWNED_GVAR,
            (uint8_t)(index / MAX_GVARS << 4 | index % MAX_GVARS),
            (int16_t)raw};
  }
  if (index < FIRST_FAILSAFE)
    return {OWNED_LS_STATE, (uint8_t)(index - FIRST_LS_STATE), raw};
  return {OWNED_FAILSAFE, (uint8_t)(index - FIRST_FAILSAFE), (int16_t)raw};
}

int ownedIndex(const OwnedValue& entry)
{
  const int high = entry.idx >> 4;
  const int low = entry.idx & 15;
  switch (entry.field) {
    case OWNED_TRIM:
      return high * MAX_TRIMS + low;
    case OWNED_GVAR:
      return FIRST_GVAR + high * MAX_GVARS + low;
    case OWNED_LS_STATE:
      return FIRST_LS_STATE + entry.idx;
    default:
      return FIRST_FAILSAFE + entry.idx;
  }
}

}  // namespace rtif
