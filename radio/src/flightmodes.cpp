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


#include "flightmodes.h"
#include "names.h"

#include "customfn.h"
#include "edgetx.h"
#include "model_arena.h"
#include "tasks/mixer_task.h"

#include <string.h>

static const FlightModeData _defaultFlightMode = {};
static const GVarData _defaultGVar = {};

uint16_t getFlightModeCount() { return MAX_FLIGHT_MODES; }
uint16_t getGVarCount() { return MAX_GVARS; }

uint8_t flightModesAllocated()
{
  return g_modelArena.sectionCount(ARENA_FLIGHT_MODES);
}

uint8_t gvarsAllocated() { return g_modelArena.sectionCount(ARENA_GVAR_DATA); }

static gvar_t defaultGVarValue(uint8_t fm) { return fm == 0 ? 0 : GVAR_MAX + 1; }

static gvar_t* gvarValues()
{
  return reinterpret_cast<gvar_t*>(
      g_modelArena.sectionBase(ARENA_GVAR_VALUES));
}

// Resize flight modes and GVars together, keeping the values matrix
// (flight modes × GVars) in step. New entries get their defaults. On
// failure (model memory full) nothing changes.
static bool resize(uint8_t nFm, uint8_t nGv)
{
  uint8_t oldFm = flightModesAllocated();
  uint8_t oldGv = gvarsAllocated();
  if (nFm == oldFm && nGv == oldGv) return true;

  MixerPause pause;

  // Shrink: move the values kept towards the start, then cut
  uint8_t keepFm = nFm < oldFm ? nFm : oldFm;
  uint8_t keepGv = nGv < oldGv ? nGv : oldGv;
  if (keepFm < oldFm || keepGv < oldGv) {
    gvar_t* v = gvarValues();
    for (uint8_t fm = 0; fm < keepFm; fm++)
      for (uint8_t gv = 0; gv < keepGv; gv++)
        v[fm * keepGv + gv] = v[fm * oldGv + gv];
    g_modelArena.trimSectionTo(ARENA_GVAR_VALUES, keepFm * keepGv);
    g_modelArena.trimSectionTo(ARENA_GVAR_DATA, keepGv);
    g_modelArena.trimSectionTo(ARENA_FLIGHT_MODES, keepFm);
    oldFm = keepFm;
    oldGv = keepGv;
  }

  // Grow: allocate everything, then spread the values out from the end
  if (nFm > oldFm || nGv > oldGv) {
    if (!g_modelArena.ensureSectionCapacity(ARENA_FLIGHT_MODES, nFm) ||
        !g_modelArena.ensureSectionCapacity(ARENA_GVAR_DATA, nGv) ||
        !g_modelArena.ensureSectionCapacity(ARENA_GVAR_VALUES, nFm * nGv)) {
      g_modelArena.trimSectionTo(ARENA_GVAR_DATA, oldGv);
      g_modelArena.trimSectionTo(ARENA_FLIGHT_MODES, oldFm);
      return false;
    }
    gvar_t* v = gvarValues();
    for (int fm = nFm - 1; fm >= 0; fm--) {
      for (int gv = nGv - 1; gv >= 0; gv--) {
        v[fm * nGv + gv] = (fm < oldFm && gv < oldGv) ? v[fm * oldGv + gv]
                                                      : defaultGVarValue(fm);
      }
    }
  }
  return true;
}

const FlightModeData* flightModeAddress(uint8_t idx)
{
  if (idx < flightModesAllocated())
    return reinterpret_cast<const FlightModeData*>(
               g_modelArena.sectionBase(ARENA_FLIGHT_MODES)) + idx;
  return &_defaultFlightMode;
}

FlightModeData* flightModeAllocAt(uint8_t idx)
{
  if (idx >= MAX_FLIGHT_MODES) return nullptr;
  if (idx >= flightModesAllocated() && !resize(idx + 1, gvarsAllocated()))
    return nullptr;
  return reinterpret_cast<FlightModeData*>(
             g_modelArena.sectionBase(ARENA_FLIGHT_MODES)) + idx;
}

FlightModeData* flightModeIfAllocated(uint8_t idx)
{
  if (idx >= flightModesAllocated()) return nullptr;
  return reinterpret_cast<FlightModeData*>(
             g_modelArena.sectionBase(ARENA_FLIGHT_MODES)) + idx;
}

bool isFlightModeEmpty(uint8_t idx)
{
  // a name is a setting too
  if (nameIsSet(NAME_FLIGHT_MODE, idx)) return false;
  if (idx >= flightModesAllocated()) return true;
  if (memcmp(flightModeAddress(idx), &_defaultFlightMode,
             sizeof(FlightModeData)) != 0)
    return false;
  for (uint8_t gv = 0; gv < gvarsAllocated(); gv++) {
    if (GVAR_VALUE(gv, idx) != defaultGVarValue(idx)) return false;
  }
  return true;
}

void flightModeClear(uint8_t idx)
{
  if (idx == 0) return;
  nameClear(NAME_FLIGHT_MODE, idx);
  if (idx >= flightModesAllocated()) return;
  {
    MixerPause pause;
    memset(flightModeAllocAt(idx), 0, sizeof(FlightModeData));
    gvar_t* v = gvarValues();
    for (uint8_t gv = 0; gv < gvarsAllocated(); gv++)
      v[idx * gvarsAllocated() + gv] = defaultGVarValue(idx);
  }
  flightModesGVarsTrimTrailing();
}

const GVarData* gvarDataAddress(uint8_t idx)
{
  if (idx < gvarsAllocated())
    return reinterpret_cast<const GVarData*>(
               g_modelArena.sectionBase(ARENA_GVAR_DATA)) + idx;
  return &_defaultGVar;
}

GVarData* gvarAllocAt(uint8_t idx)
{
  if (idx >= MAX_GVARS) return nullptr;
  if (idx >= gvarsAllocated() && !resize(flightModesAllocated(), idx + 1))
    return nullptr;
  return reinterpret_cast<GVarData*>(
             g_modelArena.sectionBase(ARENA_GVAR_DATA)) + idx;
}

bool isGVarEmpty(uint8_t idx)
{
  if (nameIsSet(NAME_GVAR, idx)) return false;
  if (idx >= gvarsAllocated()) return true;
  if (memcmp(gvarDataAddress(idx), &_defaultGVar, sizeof(GVarData)) != 0)
    return false;
  for (uint8_t fm = 0; fm < flightModesAllocated(); fm++) {
    if (GVAR_VALUE(idx, fm) != defaultGVarValue(fm)) return false;
  }
  return true;
}

void gvarClear(uint8_t idx)
{
  nameClear(NAME_GVAR, idx);
  if (idx >= gvarsAllocated()) return;
  {
    MixerPause pause;
    memset(gvarAllocAt(idx), 0, sizeof(GVarData));
    gvar_t* v = gvarValues();
    for (uint8_t fm = 0; fm < flightModesAllocated(); fm++)
      v[fm * gvarsAllocated() + idx] = defaultGVarValue(fm);
  }
  flightModesGVarsTrimTrailing();
}

int16_t* gvarValueAllocAt(uint8_t gv, uint8_t fm)
{
  if (gv >= MAX_GVARS || fm >= MAX_FLIGHT_MODES) return nullptr;
  uint8_t nFm = flightModesAllocated();
  uint8_t nGv = gvarsAllocated();
  if (fm >= nFm) nFm = fm + 1;
  if (gv >= nGv) nGv = gv + 1;
  if (!resize(nFm, nGv)) return nullptr;
  return &gvarValues()[fm * nGv + gv];
}

bool gvarValueStore(uint8_t gv, uint8_t fm, int16_t value)
{
  if (gv >= gvarsAllocated() || fm >= flightModesAllocated()) return false;
  gvarValues()[fm * gvarsAllocated() + gv] = value;
  return true;
}

// Number of GVars special functions adjust (highest index + 1)
static uint8_t referencedGVars()
{
  uint8_t n = 0;
#if defined(GVARS)
  auto scan = [&](const CustomFunctionData* cfn) {
    if (cfn->func == FUNC_ADJUST_GVAR && CFN_GVAR_INDEX(cfn) + 1 > n)
      n = CFN_GVAR_INDEX(cfn) + 1;
  };
  for (uint8_t i = 0; i < getCustomFnCount(); i++) scan(customFnAddress(i));
  for (uint8_t i = 0; i < getGlobalFnCount(); i++) scan(globalFnAddress(i));
#endif
  return n < MAX_GVARS ? n : MAX_GVARS;
}

void gvarsAllocReferenced()
{
  uint8_t n = referencedGVars();
  if (n > gvarsAllocated()) gvarAllocAt(n - 1);
}

void flightModesGVarsTrimTrailing()
{
  uint8_t nFm = flightModesAllocated();
  while (nFm > 1 && isFlightModeEmpty(nFm - 1)) nFm--;
  uint8_t minGv = referencedGVars();
  uint8_t nGv = gvarsAllocated();
  while (nGv > minGv && isGVarEmpty(nGv - 1)) nGv--;
  resize(nFm > 0 ? nFm : 1, nGv);
}
