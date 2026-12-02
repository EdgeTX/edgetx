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

#include "persistent_ram.h"

#include "edgetx.h"
#include "fw_version.h"
#include "hal/abnormal_reboot.h"
#include "names.h"

#include <type_traits>

#if defined(PERSISTENT_RAM)
  #include "stm32_hal.h"
#endif

// The live data is used as found in RAM: it must not need construction
static_assert(std::is_trivially_default_constructible<ModelData>::value &&
              std::is_trivially_destructible<ModelData>::value,
              "ModelData must be plain data");
static_assert(std::is_trivially_default_constructible<RadioData>::value &&
              std::is_trivially_destructible<RadioData>::value,
              "RadioData must be plain data");
static_assert(std::is_trivially_default_constructible<Arena>::value &&
              std::is_trivially_destructible<Arena>::value,
              "Arena must be plain data");

#define PERSISTENT_RAM_MAGIC 0x5A1EDA7A

struct PersistentRamHeader {
  uint32_t magic;        // PERSISTENT_RAM_MAGIC while the data is complete
  uint32_t fingerprint;  // firmware that wrote the data
  int32_t changes;       // arena changes in progress
};

static PersistentRamHeader header __PERSIST __attribute__((aligned(32)));
static bool restored = false;

// Identifies this firmware and its data layout: a bootloader does not clear
// the reset flags, so a watchdog reset followed by flashing another firmware
// still looks like a watchdog reset to that firmware.
static uint32_t fingerprint()
{
  uint32_t h = 2166136261u;  // FNV-1a
  auto mix = [&h](const void* data, size_t len) {
    auto p = static_cast<const uint8_t*>(data);
    while (len--) {
      h ^= *p++;
      h *= 16777619u;
    }
  };

  mix(vers_stamp, strlen(vers_stamp));
#if defined(COLORLCD)
  mix(date_stamp, strlen(date_stamp));
  mix(time_stamp, strlen(time_stamp));
#endif

  const uint32_t layout[] = {
      sizeof(ModelData),
      sizeof(RadioData),
      sizeof(Arena),
      sizeof(MixData),
      sizeof(ExpoData),
      sizeof(LogicalSwitchData),
      sizeof(CustomFunctionData),
      sizeof(FlightModeData),
      MODEL_ARENA_MAX_SIZE,
      RADIO_ARENA_MAX_SIZE,
      (uint32_t)(uintptr_t)&g_model,
      (uint32_t)(uintptr_t)&g_eeGeneral,
      (uint32_t)(uintptr_t)&g_modelArena,
      (uint32_t)(uintptr_t)&g_radioArena,
  };
  mix(layout, sizeof(layout));
  return h;
}

// Write the cached data back to RAM, so that it is there after a reset
#if defined(PERSISTENT_RAM) && defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
extern uint32_t _spersist;
extern uint32_t _epersist;

static void cacheClean(const void* addr, uint32_t size)
{
  if (SCB->CCR & SCB_CCR_DC_Msk) {
    SCB_CleanDCache_by_Addr((uint32_t*)addr, size);
  }
}

static void cacheCleanAll()
{
  cacheClean(&_spersist, (uint8_t*)&_epersist - (uint8_t*)&_spersist);
}

#define PERSISTENT_RAM_CACHED
#else
static inline void cacheClean(const void*, uint32_t) {}
static inline void cacheCleanAll() {}
#endif

static bool isValid() { return header.magic == PERSISTENT_RAM_MAGIC; }

bool persistentRamHeaderValid()
{
  return isValid() && header.fingerprint == fingerprint() &&
         header.changes == 0;
}

// Numbers strictly increasing and below max: the mixer indexes run-time
// state arrays with them
template <class T>
static bool numberedListValid(const Arena& arena, uint8_t section,
                              uint8_t max)
{
  uint16_t count = arena.sectionCount(section);
  if (count > max) return false;
  auto entries = reinterpret_cast<const T*>(arena.sectionBase(section));
  for (uint16_t i = 0; i < count; i++) {
    if (entries[i].number >= max) return false;
    if (i > 0 && entries[i].number <= entries[i - 1].number) return false;
  }
  return true;
}

bool persistentRamDataConsistent()
{
  const Arena& m = g_modelArena;

  if (m.sectionCount(ARENA_MIXES) > MAX_MIXERS ||
      m.sectionCount(ARENA_EXPOS) > MAX_EXPOS ||
      m.sectionCount(ARENA_CURVES) > MAX_CURVES ||
      m.sectionCount(ARENA_POINTS) > MAX_CURVE_POINTS ||
      m.sectionCount(ARENA_FLIGHT_MODES) > MAX_FLIGHT_MODES ||
      m.sectionCount(ARENA_FLIGHT_MODES) < 1)  // FM0 always exists
    return false;

#if defined(GVARS)
  // GVar values: allocated flight modes x allocated GVars (flightmodes.h)
  if (m.sectionCount(ARENA_GVAR_DATA) > MAX_GVARS ||
      m.sectionCount(ARENA_GVAR_VALUES) !=
          m.sectionCount(ARENA_FLIGHT_MODES) * m.sectionCount(ARENA_GVAR_DATA))
    return false;
#endif

  if (!numberedListValid<LogicalSwitchData>(m, ARENA_LOGICAL_SW,
                                            MAX_LOGICAL_SWITCHES) ||
      !numberedListValid<CustomFunctionData>(m, ARENA_CUSTOM_FN,
                                             MAX_SPECIAL_FUNCTIONS) ||
      !numberedListValid<CustomFunctionData>(g_radioArena,
                                             RADIO_ARENA_CUSTOM_FN,
                                             MAX_SPECIAL_FUNCTIONS))
    return false;

  // Only the user interface reads names, but a broken store would crash it
  return namesConsistent();
}

void persistentRamInit()
{
#if defined(PERSISTENT_RAM)
  // Arena checks first: the data checks read the arenas
  restored = UNEXPECTED_SHUTDOWN() && persistentRamHeaderValid() &&
             modelArenaRestore() && radioArenaRestore() &&
             persistentRamDataConsistent();
  if (restored) return;
#endif

  restored = false;
  header.magic = 0;
  header.changes = 0;
  cacheClean(&header, sizeof(header));
  memset(&g_eeGeneral, 0, sizeof(g_eeGeneral));
  memset(&g_model, 0, sizeof(g_model));
  modelArenaInit();
  radioArenaInit();
}

bool persistentRamRestored() { return restored; }

void persistentRamInvalidate()
{
  header.magic = 0;
  cacheClean(&header, sizeof(header));
}

void persistentRamValidate()
{
  header.fingerprint = fingerprint();
  // Everything in RAM before the data is declared complete
  cacheCleanAll();
  header.magic = PERSISTENT_RAM_MAGIC;
  cacheClean(&header, sizeof(header));
}

void persistentRamBeginChange()
{
  __atomic_add_fetch(&header.changes, 1, __ATOMIC_SEQ_CST);
  cacheClean(&header, sizeof(header));
}

void persistentRamEndChange()
{
  // The change in RAM before it is declared over
  if (isValid()) cacheCleanAll();
  __atomic_sub_fetch(&header.changes, 1, __ATOMIC_SEQ_CST);
  cacheClean(&header, sizeof(header));
}

void persistentRamSync()
{
#if defined(PERSISTENT_RAM_CACHED)
  static tmr10ms_t lastSync;
  tmr10ms_t now = get_tmr10ms();
  if (isValid() && (tmr10ms_t)(now - lastSync) >= 100) {
    lastSync = now;
    cacheCleanAll();
  }
#endif
}
