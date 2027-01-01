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

#include "names.h"

#include "edgetx.h"

// Arrays with the names in ModelData, a name that fills its place has no
// terminating 0
struct NameStorage {
  uint16_t offset;
  uint8_t len;
  uint8_t stride;
  uint8_t count;
};

#define NAMES(field) \
  {offsetof(ModelData, field), sizeof(ModelData::field[0]), \
   sizeof(ModelData::field[0]), DIM(ModelData::field)}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
// Order of NameKind
static constexpr NameStorage nameStorage[] = {
    NAMES(inputNames),
    NAMES(expoNames),
    NAMES(mixNames),
    NAMES(limitNames),
    NAMES(flightModeNames),
    NAMES(curveNames),
    NAMES(gvarNames),
    NAMES(timerNames),
#if defined(LUA_MODEL_SCRIPTS)
    {offsetof(ModelData, scriptsData) + offsetof(ScriptData, name),
     LEN_SCRIPT_NAME, sizeof(ScriptData), MAX_SCRIPTS},
#else
    {},
#endif
#if defined(DATA_FUNCTION_SWITCHES)
    NAMES(customSwitchNames),
#endif
};
#pragma GCC diagnostic pop

constexpr bool nameLengthsFit()
{
  for (const auto& names : nameStorage) {
    if (names.len > NAME_MAX_LEN) return false;
  }
  return true;
}
static_assert(nameLengthsFit(), "NAME_MAX_LEN is too small");

static char* nameAddress(NameKind kind, uint8_t index)
{
  const NameStorage& names = nameStorage[kind];
  return (char*)&g_model + names.offset + index * names.stride;
}

char* nameCopy(char* dest, NameKind kind, uint8_t index)
{
  size_t len = nameStorage[kind].len;
  strncpy(dest, nameAddress(kind, index), len);
  dest[len] = '\0';
  return dest + strlen(dest);
}

const char* nameGet(NameKind kind, uint8_t index)
{
  static char name[NAME_MAX_LEN + 1];
  nameCopy(name, kind, index);
  return name;
}

bool nameIsSet(NameKind kind, uint8_t index)
{
  return *nameAddress(kind, index) != '\0';
}

bool nameSet(NameKind kind, uint8_t index, const char* name, size_t maxLen)
{
  size_t size = nameStorage[kind].len;
  size_t len = strnlen(name, min(size, maxLen));
  while (len > 0 && name[len - 1] == ' ') len--;

  char* dest = nameAddress(kind, index);
  memcpy(dest, name, len);
  memset(dest + len, 0, size - len);
  return true;
}

void nameClear(NameKind kind, uint8_t index) { nameSet(kind, index, ""); }

void namesInsert(NameKind kind, uint8_t index)
{
  uint8_t last = nameStorage[kind].count - 1;
  nameClear(kind, last);
  for (uint8_t i = last; i > index; i--) namesSwap(kind, i, i - 1);
}

void namesRemove(NameKind kind, uint8_t index)
{
  uint8_t last = nameStorage[kind].count - 1;
  nameClear(kind, index);
  for (uint8_t i = index; i < last; i++) namesSwap(kind, i, i + 1);
}

void namesSwap(NameKind kind, uint8_t a, uint8_t b)
{
  memswap(nameAddress(kind, a), nameAddress(kind, b), nameStorage[kind].len);
}

void namesClearKind(NameKind kind)
{
  for (uint8_t i = 0; i < nameStorage[kind].count; i++) nameClear(kind, i);
}
