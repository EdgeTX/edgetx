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

#include "names.h"
#include "model_arena.h"

#include <string.h>

// Entry: kind, index, characters, '\0'
#define ENTRY_OVERHEAD 3

static inline uint8_t* storeBase()
{
  return NAMES_ARENA.sectionBase(NAMES_SECTION);
}

static inline uint16_t storeSize()
{
  return NAMES_ARENA.sectionCount(NAMES_SECTION);
}

static inline uint16_t entryKey(const uint8_t* entry)
{
  return (entry[0] << 8) | entry[1];
}

static inline uint16_t makeKey(NameKind kind, uint8_t index)
{
  return (kind << 8) | index;
}

static inline uint16_t entrySize(const uint8_t* entry)
{
  return ENTRY_OVERHEAD + strlen((const char*)entry + 2);
}

// Offset of the entry for 'key', or of where it would be inserted
static uint16_t findEntry(uint16_t key, bool& found)
{
  const uint8_t* base = storeBase();
  uint16_t size = storeSize();
  uint16_t offset = 0;
  while (offset < size) {
    uint16_t k = entryKey(base + offset);
    if (k >= key) {
      found = (k == key);
      return offset;
    }
    offset += entrySize(base + offset);
  }
  found = false;
  return offset;
}

const char* nameGet(NameKind kind, uint8_t index)
{
  bool found;
  uint16_t offset = findEntry(makeKey(kind, index), found);
  if (!found) return "";
  return (const char*)storeBase() + offset + 2;
}

bool nameIsSet(NameKind kind, uint8_t index)
{
  bool found;
  findEntry(makeKey(kind, index), found);
  return found;
}

bool nameSetN(NameKind kind, uint8_t index, const char* name, size_t len)
{
  // Copy first: 'name' may point into the store
  char buf[NAME_MAX_LEN];
  if (len > NAME_MAX_LEN) len = NAME_MAX_LEN;
  len = strnlen(name, len);
  while (len > 0 && name[len - 1] == ' ') len--;
  memcpy(buf, name, len);

  if (len == 0) {
    nameClear(kind, index);
    return true;
  }

  bool found;
  uint16_t offset = findEntry(makeKey(kind, index), found);
  uint16_t newSize = ENTRY_OVERHEAD + len;

  if (found) {
    uint16_t oldSize = entrySize(storeBase() + offset);
    if (newSize > oldSize) {
      if (!NAMES_ARENA.insertElements(NAMES_SECTION, offset + oldSize,
                                       newSize - oldSize))
        return false;
    } else if (newSize < oldSize) {
      NAMES_ARENA.deleteElements(NAMES_SECTION, offset + newSize,
                                  oldSize - newSize);
    }
  } else if (!NAMES_ARENA.insertElements(NAMES_SECTION, offset, newSize)) {
    return false;
  }

  // The arena may have moved
  uint8_t* entry = storeBase() + offset;
  entry[0] = kind;
  entry[1] = index;
  memcpy(entry + 2, buf, len);
  entry[2 + len] = '\0';
  return true;
}

bool nameSet(NameKind kind, uint8_t index, const char* name, size_t maxLen)
{
  if (!name) {
    nameClear(kind, index);
    return true;
  }
  return nameSetN(kind, index, name, maxLen);
}

void nameClear(NameKind kind, uint8_t index)
{
  bool found;
  uint16_t offset = findEntry(makeKey(kind, index), found);
  if (found) {
    NAMES_ARENA.deleteElements(NAMES_SECTION, offset,
                                entrySize(storeBase() + offset));
  }
}

// Add 'delta' to the index of the names of 'kind' from 'from' up.
// The order is kept: indexes stay distinct and keep their order.
static void shiftIndexes(NameKind kind, uint8_t from, int8_t delta)
{
  bool found;
  uint16_t offset = findEntry(makeKey(kind, from), found);
  uint8_t* base = storeBase();
  uint16_t size = storeSize();
  while (offset < size && base[offset] == kind) {
    base[offset + 1] += delta;
    offset += entrySize(base + offset);
  }
}

void namesInsert(NameKind kind, uint8_t index)
{
  // An object pushed past the last index loses its name
  nameClear(kind, 0xFF);
  shiftIndexes(kind, index, 1);
}

void namesRemove(NameKind kind, uint8_t index)
{
  nameClear(kind, index);
  if (index < 0xFF) shiftIndexes(kind, index + 1, -1);
}

void namesSwap(NameKind kind, uint8_t a, uint8_t b)
{
  char nameA[NAME_MAX_LEN + 1];
  char nameB[NAME_MAX_LEN + 1];
  strncpy(nameA, nameGet(kind, a), NAME_MAX_LEN);
  nameA[NAME_MAX_LEN] = '\0';
  strncpy(nameB, nameGet(kind, b), NAME_MAX_LEN);
  nameB[NAME_MAX_LEN] = '\0';

  // Shrink first, so that a full arena does not get in the way
  if (strlen(nameA) > strlen(nameB)) {
    nameSet(kind, a, nameB);
    nameSet(kind, b, nameA);
  } else {
    nameSet(kind, b, nameA);
    nameSet(kind, a, nameB);
  }
}

void namesClearKind(NameKind kind)
{
  bool found;
  uint16_t start = findEntry(makeKey(kind, 0), found);
  uint16_t end = start;
  const uint8_t* base = storeBase();
  uint16_t size = storeSize();
  while (end < size && base[end] == kind) end += entrySize(base + end);
  if (end > start) NAMES_ARENA.deleteElements(NAMES_SECTION, start, end - start);
}

void namesReset()
{
  NAMES_ARENA.trimSectionTo(NAMES_SECTION, 0);
}

bool namesConsistent()
{
  const uint8_t* base = storeBase();
  uint16_t size = storeSize();
  uint16_t offset = 0;
  int32_t lastKey = -1;
  while (offset < size) {
    if (size - offset < ENTRY_OVERHEAD) return false;
    if (base[offset] >= NAME_KIND_COUNT) return false;
    uint16_t key = entryKey(base + offset);
    if ((int32_t)key <= lastKey) return false;
    lastKey = key;
    size_t len = strnlen((const char*)base + offset + 2, size - offset - 2);
    if (len == 0 || len > NAME_MAX_LEN || len == size - offset - 2u)
      return false;  // empty, too long or not terminated
    offset += ENTRY_OVERHEAD + len;
  }
  return true;
}
