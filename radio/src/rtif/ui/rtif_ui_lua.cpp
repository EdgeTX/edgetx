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

// The outputs of the Lua mixer scripts for the RT. It gets what the mixer of an
// unsplit radio would read, but only while it runs the model of these scripts.

#include "edgetx.h"
#include "lua/lua_api.h"
#include "os/time.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_parts.h"

using namespace rtif;

static bool scriptsLoaded;  // those in memory belong to the model
static uint16_t haveRun;    // of them, a bit for each
static uint32_t clearedMs;
// Lua outputs for which the user has got the notice about the throttle
static uint64_t noticed;

void rtifUiLuaUnload()
{
  scriptsLoaded = false;
  noticed = 0;
  uiLink.setLuamix(nullptr, 0);
}

void rtifUiLuaCleared()
{
  scriptsLoaded = !rtifUiIsLoading();
  haveRun = 0;
  clearedMs = time_get_ms();
  uiLink.setLuamix(nullptr, 0);
}

void rtifUiLuaHasRun(uint8_t script) { haveRun |= 1 << script; }

void rtifUiLuaReplaced(uint8_t script)
{
  haveRun &= ~(1 << script);
  g_model.splitExt.scripts[script] = {};
}

#if defined(LUA_MODEL_SCRIPTS)
// Without this limit, a script that never ends would keep the outputs of the
// scripts before the reload
constexpr uint32_t FIRST_RUN_MS = 1000;

static_assert((int)SCRIPT_OK == (int)LUAMIX_OK, "state");
static_assert(SCRIPT_MIX_FIRST == 0, "reference");

static bool hasFile(uint8_t script)
{
  return g_model.scriptsData[script].file[0];
}

static uint8_t scriptState(uint8_t script)
{
  for (int i = 0; i < luaScriptsCount; i++)
    if (scriptInternalData[i].reference == script &&
        scriptInternalData[i].state != SCRIPT_OK)
      return scriptInternalData[i].state;
  return haveRun >> script & 1 ? LUAMIX_OK : LUAMIX_NOT_RUN;
}

bool rtifUiUsesLua()
{
  if (luaState == INTERPRETER_PANIC) return false;
  for (int i = 0; i < MAX_SCRIPTS; i++)
    if (hasFile(i)) return true;
  return false;
}

bool rtifUiWaitsForLua()
{
  if (!rtifUiUsesLua()) return false;
  if (!scriptsLoaded) return true;
  for (int i = 0; i < MAX_SCRIPTS; i++)
    if (hasFile(i) && scriptState(i) == LUAMIX_NOT_RUN) return true;
  return false;
}

// False while the UI does not know the outputs
static bool isReady()
{
  if (!scriptsLoaded || !rtifUiMirrorOpen() ||
      luaState == INTERPRETER_RELOAD_PERMANENT_SCRIPTS)
    return false;
  if (luaState == INTERPRETER_PANIC ||
      time_get_ms() - clearedMs >= FIRST_RUN_MS)
    return true;
  for (int i = 0; i < MAX_SCRIPTS; i++)
    if (hasFile(i) && scriptState(i) == LUAMIX_NOT_RUN) return false;
  return true;
}

// Without the UI, HOLD keeps a throttle where it is. One script after the other
static void evalNotice()
{
  uint64_t outputs = rtif::luaThrottleOutputs(g_model);
  for (int i = 0; i < MAX_SCRIPTS * MAX_SCRIPT_OUTPUTS; i++) {
    const int script = i / MAX_SCRIPT_OUTPUTS;
    if (!hasFile(script) || g_model.splitExt.scripts[script]
                                    .outputs[i % MAX_SCRIPT_OUTPUTS]
                                    .mode != LUA_FALLBACK_HOLD)
      outputs &= ~(1ull << i);
  }
  noticed &= outputs;
  if (noticed == outputs || rtifUiNotice()) return;
  int script = 0;
  uint64_t mask = (1 << MAX_SCRIPT_OUTPUTS) - 1;  // of the script
  for (; !(outputs & ~noticed & mask); script++) mask <<= MAX_SCRIPT_OUTPUTS;
  noticed |= outputs & mask;
  static char text[100];
  snprintf(text, sizeof(text), STR_LUA_THROTTLE_NOTICE, script + 1);
  rtifUiShowNotice(text);
}

void rtifUiLuaOutputs()
{
  if (!isReady()) {
    uiLink.setLuamix(nullptr, 0);
    return;
  }
  uint8_t table[MAX_PAYLOAD];
  uint8_t len = sizeof(LuamixOut);
  LuamixOut head = {0};
  for (int i = 0; i < MAX_SCRIPTS; i++) {
    if (!hasFile(i)) continue;
    head.mask |= 1 << i;
    const LuamixScript script = {scriptState(i), MAX_SCRIPT_OUTPUTS};
    memcpy(table + len, &script, sizeof(script));
    len += sizeof(script);
    for (int j = 0; j < MAX_SCRIPT_OUTPUTS; j++) {
      const LuaFallbackData& fallback = g_model.splitExt.scripts[i].outputs[j];
      int16_t value = scriptInputsOutputs[i].outputs[j].value;
      if (script.state == LUAMIX_NOT_RUN) value = 0;
      // No script runs any more
      if (fallback.mode == LUA_FALLBACK_VALUE &&
          (script.state == LUAMIX_NOT_RUN || luaState == INTERPRETER_PANIC))
        value = fallback.value;
      memcpy(table + len, &value, sizeof(value));
      len += sizeof(value);
    }
  }
  memcpy(table, &head, sizeof(head));
  uiLink.setLuamix(table, len);
  evalNotice();
}
#else
bool rtifUiUsesLua() { return false; }
bool rtifUiWaitsForLua() { return false; }
void rtifUiLuaOutputs() {}
#endif
