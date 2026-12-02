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

#include "customfn.h"
#include "edgetx.h"
#include "model_arena.h"
#include "numbered_list.h"

static bool cfnIsEmpty(const CustomFunctionData& cfn)
{
  return cfn.swtch.isNone();
}

static NumberedList<CustomFunctionData> modelList()
{
  return NumberedList<CustomFunctionData>(g_modelArena, ARENA_CUSTOM_FN);
}

static NumberedList<CustomFunctionData> radioList()
{
  return NumberedList<CustomFunctionData>(g_radioArena, RADIO_ARENA_CUSTOM_FN);
}

static CustomFunctionData* cfnFind(const NumberedList<CustomFunctionData>& list,
                                   uint8_t number)
{
  static CustomFunctionData empty;
  CustomFunctionData* cfn = list.find(number);
  if (cfn) return cfn;
  memset((void*)&empty, 0, sizeof(empty));
  return &empty;
}

// A function no longer stored at a number starts again from scratch there
static void cfnResetState(CustomFunctionsContext& ctx, uint8_t number)
{
  if (number < MAX_SPECIAL_FUNCTIONS) ctx.lastFunctionTime[number] = 0;
}

static void cfnRemoveEmpty(NumberedList<CustomFunctionData> list,
                           CustomFunctionsContext& ctx)
{
  MixerPause pause;
  for (uint16_t pos = 0; pos < list.count(); pos++) {
    const CustomFunctionData& cfn = list.entries()[pos];
    if (cfnIsEmpty(cfn)) cfnResetState(ctx, cfn.number);
  }
  list.removeIf(cfnIsEmpty);
}

static void cfnDelete(NumberedList<CustomFunctionData> list, uint8_t number)
{
  MixerPause pause;
  list.remove(number);
  list.shift(number, false, MAX_SPECIAL_FUNCTIONS);
}

static bool cfnStore(NumberedList<CustomFunctionData> list,
                     CustomFunctionsContext& ctx, uint8_t number,
                     const CustomFunctionData& src)
{
  if (number >= MAX_SPECIAL_FUNCTIONS) return false;
  MixerPause pause;
  if (cfnIsEmpty(src)) {
    list.remove(number);
    cfnResetState(ctx, number);
    return true;
  }
  CustomFunctionData* cfn = list.alloc(number);
  if (!cfn) return false;
  *cfn = src;
  cfn->number = number;
  return true;
}

// ---- Model functions ----

CustomFunctionData* customFnAddress(uint8_t number)
{
  return cfnFind(modelList(), number);
}

CustomFunctionData* customFnAllocAt(uint8_t number)
{
  if (number >= MAX_SPECIAL_FUNCTIONS) return nullptr;
  return modelList().alloc(number);
}

uint8_t getCustomFnCount() { return modelList().extent(); }

void customFnRemoveEmpty() { cfnRemoveEmpty(modelList(), modelFunctionsContext); }

bool insertCustomFn(uint8_t number)
{
  if (!modelList().shift(number, true, MAX_SPECIAL_FUNCTIONS)) return false;
  storageDirty(EE_MODEL);
  return true;
}

void deleteCustomFn(uint8_t number)
{
  cfnDelete(modelList(), number);
  storageDirty(EE_MODEL);
}

void clearCustomFn(uint8_t number)
{
  {
    MixerPause pause;
    modelList().remove(number);
    cfnResetState(modelFunctionsContext, number);
  }
  storageDirty(EE_MODEL);
}

bool customFnStore(uint8_t number, const CustomFunctionData& src)
{
  return cfnStore(modelList(), modelFunctionsContext, number, src);
}

uint8_t customFnEntryCount() { return modelList().count(); }

CustomFunctionData* customFnEntries() { return modelList().entries(); }

// ---- Radio (global) functions ----

CustomFunctionData* globalFnAddress(uint8_t number)
{
  return cfnFind(radioList(), number);
}

CustomFunctionData* globalFnAllocAt(uint8_t number)
{
  if (number >= MAX_SPECIAL_FUNCTIONS) return nullptr;
  return radioList().alloc(number);
}

uint8_t getGlobalFnCount() { return radioList().extent(); }

void globalFnRemoveEmpty() { cfnRemoveEmpty(radioList(), globalFunctionsContext); }

bool insertGlobalFn(uint8_t number)
{
  if (!radioList().shift(number, true, MAX_SPECIAL_FUNCTIONS)) return false;
  storageDirty(EE_GENERAL);
  return true;
}

void deleteGlobalFn(uint8_t number)
{
  cfnDelete(radioList(), number);
  storageDirty(EE_GENERAL);
}

void clearGlobalFn(uint8_t number)
{
  {
    MixerPause pause;
    radioList().remove(number);
    cfnResetState(globalFunctionsContext, number);
  }
  storageDirty(EE_GENERAL);
}

bool globalFnStore(uint8_t number, const CustomFunctionData& src)
{
  return cfnStore(radioList(), globalFunctionsContext, number, src);
}

uint8_t globalFnEntryCount() { return radioList().count(); }

CustomFunctionData* globalFnEntries() { return radioList().entries(); }
