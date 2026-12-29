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

#pragma once

#include <string.h>

#include "model_arena.h"
#include "tasks/mixer_task.h"

// Objects referenced by number (logical switches, special functions) stored
// in an arena section as a list sorted by number: only the ones that are set
// up take memory, and their numbers can have gaps. T has a 'number' field.
//
// Run-time state stays in arrays indexed by number; code walking the list
// uses entry->number to reach it. Changes run under MixerPause.
template <class T>
class NumberedList
{
 public:
  NumberedList(Arena& arena, uint8_t section) :
      _arena(arena), _section(section)
  {
  }

  T* entries() const
  {
    return reinterpret_cast<T*>(_arena.sectionBase(_section));
  }

  uint16_t count() const { return _arena.sectionCount(_section); }

  // Highest number + 1, 0 when empty
  uint16_t extent() const
  {
    uint16_t n = count();
    return n ? entries()[n - 1].number + 1 : 0;
  }

  // Position of the entry with that number, or where it would be inserted
  uint16_t lowerBound(uint8_t number) const
  {
    const T* e = entries();
    uint16_t lo = 0, hi = count();
    while (lo < hi) {
      uint16_t mid = (lo + hi) / 2;
      if (e[mid].number < number)
        lo = mid + 1;
      else
        hi = mid;
    }
    return lo;
  }

  T* find(uint8_t number) const
  {
    uint16_t pos = lowerBound(number);
    if (pos < count() && entries()[pos].number == number)
      return entries() + pos;
    return nullptr;
  }

  // Entry with that number, created empty if needed; nullptr when full
  T* alloc(uint8_t number)
  {
    T* e = find(number);
    if (e) return e;
    MixerPause pause;
    uint16_t pos = lowerBound(number);
    if (!_arena.insertInSection(_section, pos, sizeof(T))) return nullptr;
    e = entries() + pos;
    memset((void*)e, 0, sizeof(T));
    e->number = number;
    return e;
  }

  void remove(uint8_t number)
  {
    T* e = find(number);
    if (!e) return;
    MixerPause pause;
    _arena.deleteFromSection(_section, e - entries(), sizeof(T));
  }

  void removeIf(bool (*isEmpty)(const T&))
  {
    MixerPause pause;
    for (uint16_t pos = count(); pos-- > 0;) {
      if (isEmpty(entries()[pos]))
        _arena.deleteFromSection(_section, pos, sizeof(T));
    }
  }

  // Move the entries numbered 'from' and above by one: up (insert a free
  // number at 'from') or down (after removing 'from'). Up fails when the
  // last number is in use.
  bool shift(uint8_t from, bool up, uint8_t maxCount)
  {
    MixerPause pause;
    T* e = entries();
    uint16_t n = count();
    if (up && n > 0 && e[n - 1].number >= maxCount - 1) return false;
    for (uint16_t pos = lowerBound(from); pos < n; pos++) {
      if (up)
        e[pos].number = e[pos].number + 1;
      else if (e[pos].number > 0)
        e[pos].number = e[pos].number - 1;
    }
    return true;
  }

 private:
  Arena& _arena;
  uint8_t _section;
};
