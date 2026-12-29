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

#include "mixes.h"
#include "names.h"
#include "tasks/mixer_task.h"
#include "hal/adc_driver.h"
#include "model_arena.h"

#include "edgetx.h"

static uint8_t _nb_mix_lines;

MixData* mixAddress(uint8_t idx) {
  return reinterpret_cast<MixData*>(
      g_modelArena.sectionBase(ARENA_MIXES)) + idx;
}

MixData* mixAllocAt(uint8_t idx) {
  if (idx >= g_modelArena.sectionCount(ARENA_MIXES)) {
    if (!g_modelArena.ensureSectionCapacity(ARENA_MIXES, idx + 1))
      return nullptr;
  }
  // the line handed out is a line: the mixer walks up to it
  if (idx >= _nb_mix_lines) _nb_mix_lines = idx + 1;
  return mixAddress(idx);
}

// Never past the section: the count is cached and the arena can be emptied
// (model load, reset) before it is refreshed
uint8_t getMixCount()
{
  uint16_t lines = g_modelArena.sectionCount(ARENA_MIXES);
  return _nb_mix_lines < lines ? _nb_mix_lines : lines;
}

// Slow up/down calculation array
extern int32_t act [MAX_MIXERS];

constexpr SourceTypeMask insertMixMask =
  SRC_TYPE_BIT(SOURCE_TYPE_INPUT) |
  SRC_TYPE_BIT(SOURCE_TYPE_POT) |
  SRC_TYPE_BIT(SOURCE_TYPE_SWITCH);

void insertMix(uint8_t idx, uint8_t channel)
{
  mixerTaskStop();

  if (!g_modelArena.insertInSection(ARENA_MIXES, idx, sizeof(MixData))) {
    mixerTaskStart();
    return;
  }

  MixData * mix = mixAddress(idx);
  mix->destCh = channel;
  mix->srcRaw = nthAvailableSource(channel, insertMixMask);
  mix->weight.setNumeric(100);
  mixerTaskStart();
  namesInsert(NAME_MIX, idx);

  // Update slow up/down array
  memmove(&act[idx + 1], &act[idx], (getMixCount() - idx) * sizeof(int32_t));
  act[idx] = 0;

  _nb_mix_lines += 1;
  storageDirty(EE_MODEL);
}

void deleteMix(uint8_t idx)
{
  mixerTaskStop();

  // Update slow up/down array (before section delete changes addresses)
  uint8_t count = getMixCount();
  memmove(&act[idx], &act[idx + 1], (count - idx - 1) * sizeof(int32_t));
  act[count - 1] = 0;

  g_modelArena.deleteFromSection(ARENA_MIXES, idx, sizeof(MixData));
  mixerTaskStart();
  namesRemove(NAME_MIX, idx);

  _nb_mix_lines -= 1;
  storageDirty(EE_MODEL);
}

void copyMix(uint8_t src, uint8_t dst, uint8_t channel)
{
  mixerTaskStop();
  MixData sourceMix;
  memcpy(&sourceMix, mixAddress(src), sizeof(MixData));

  if (!g_modelArena.insertInSection(ARENA_MIXES, dst, sizeof(MixData))) {
    mixerTaskStart();
    return;
  }

  MixData* mix = mixAddress(dst);
  memcpy(mix, &sourceMix, sizeof(MixData));
  mix->destCh = channel;
  mixerTaskStart();
  namesInsert(NAME_MIX, dst);
  if (src >= dst) src++;
  nameSet(NAME_MIX, dst, nameGet(NAME_MIX, src));

  _nb_mix_lines += 1;
  storageDirty(EE_MODEL);
}

// Move the mixer line at 'idx' up or down
// by one position and return the new index.
uint8_t moveMix(uint8_t idx, bool up)
{
  MixData * x, * y;
  int8_t tgt_idx = (up ? idx-1 : idx+1);

  x = mixAddress(idx);

  if (tgt_idx < 0) {
    if (x->destCh > 0) {
      x->destCh--;
      storageDirty(EE_MODEL);
    }
    return idx;
  }

  if (tgt_idx == getMixCount()) {
    if (x->destCh < MAX_OUTPUT_CHANNELS - 1) {
      x->destCh++;
      storageDirty(EE_MODEL);
    }
    return idx;
  }

  y = mixAddress(tgt_idx);
  uint8_t destCh = x->destCh;

  // If current target is empty or
  // assigned to a different channel:
  //
  // TODO: check what happens with the mixer
  //       when channel is changed on-the-fly
  //
  if(y->srcRaw.isNone() || destCh != y->destCh) {
    if (up) {
      if (destCh > 0) {
	x->destCh--;
	storageDirty(EE_MODEL);
      }
    }
    else {
      if (destCh < MAX_OUTPUT_CHANNELS - 1) {
	x->destCh++;
	storageDirty(EE_MODEL);
      }
    }
    return idx;
  }

  mixerTaskStop();
  memswap(x, y, sizeof(MixData));
  mixerTaskStart();
  namesSwap(NAME_MIX, idx, tgt_idx);

  storageDirty(EE_MODEL);
  return tgt_idx;
}

static uint8_t _countMixLines()
{
  // search for first blank within the allocated section
  uint8_t i = 0;
  uint8_t limit = g_modelArena.sectionCount(ARENA_MIXES);
  while (i < limit) {
    if (is_memclear(mixAddress(i), sizeof(MixData))) break;
    i++;
  }
  return i;
}

void updateMixCount()
{
  _nb_mix_lines = _countMixLines();
}
