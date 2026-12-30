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

// Outputs of the Lua mixer scripts, which run in the UI

#include <string.h>

#include "edgetx.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "tasks/mixer_task.h"

using namespace rtif;

#define TABLE_TIMEOUT 300 /*ms*/
#define RETURN_TIME 250   /*ms*/
static_assert(RETURN_TIME < TABLE_TIMEOUT, "a loss during the return");

// The last table. The link task writes it, only readers of a higher priority
// may use it without a lock.
static int16_t values[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS];
static uint8_t states[MAX_SCRIPTS];
static bool received;  // since the activation of the model or the start
static uint32_t tableMs;

// After a loss the outputs move from these values to the ones of the table
static int16_t from[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS];
static bool returning;
static uint32_t returnMs;

static bool isLost()
{
  return !received || time_get_ms() - tableMs >= TABLE_TIMEOUT;
}

// 255: it has not run yet. Its lines are on, as for a slot without a script.
static bool isFailed(uint8_t state)
{
  return state != LUAMIX_OK && state != LUAMIX_NOT_RUN;
}

static int16_t fallback(uint8_t script, uint8_t output)
{
  const LuaFallbackData& f = g_model.splitExt.scripts[script].outputs[output];
  return f.mode == LUA_FALLBACK_VALUE ? f.value : values[script][output];
}

int16_t rtifLuaOut(uint8_t script, uint8_t output)
{
  if (isLost()) return fallback(script, output);
  const int32_t to = values[script][output];
  if (!returning) return to;
  const uint32_t time = time_get_ms() - returnMs;
  if (time >= RETURN_TIME) return to;
  const int32_t start = from[script][output];
  return start + (to - start) * (int32_t)time / RETURN_TIME;
}

bool rtifLuaScriptNotOk(uint8_t script) { return isFailed(states[script]); }

void rtifLuaTable(const uint8_t* payload)
{
  // A script or an output that is not in the table
  int16_t newValues[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS] = {};
  uint8_t newStates[MAX_SCRIPTS];
  memset(newStates, LUAMIX_NOT_RUN, sizeof(newStates));

  LuamixOut head;
  memcpy(&head, payload, sizeof(head));
  payload += sizeof(head);
  for (int i = 0; i < MAX_SCRIPTS; i++) {
    if (!(head.mask & 1 << i)) continue;
    LuamixScript script;
    memcpy(&script, payload, sizeof(script));
    payload += sizeof(script);
    newStates[i] = script.state;
    memcpy(newValues[i], payload, script.n * sizeof(int16_t));
    payload += script.n * sizeof(int16_t);
    for (int16_t& value : newValues[i])
      value = limit<int16_t>(-RESX, value, RESX);
  }

  scheduler_suspend();
  const uint32_t now = time_get_ms();
  if (isLost()) {
    for (int i = 0; i < MAX_SCRIPTS; i++)
      for (int j = 0; j < MAX_SCRIPT_OUTPUTS; j++) from[i][j] = fallback(i, j);
    returnMs = now;
    returning = true;
  }
  // With the pulses off there is nothing to continue from
  if (!mixerTaskRunning() || now - returnMs >= RETURN_TIME) returning = false;
  // The lines of a failed script were off
  for (int i = 0; i < MAX_SCRIPTS; i++)
    if (isFailed(states[i])) memcpy(from[i], newValues[i], sizeof(from[i]));
  memcpy(values, newValues, sizeof(values));
  memcpy(states, newStates, sizeof(states));
  received = true;
  tableMs = now;
  scheduler_resume();
}

void rtifLuaClear()
{
  scheduler_suspend();
  memset(values, 0, sizeof(values));
  memset(states, LUAMIX_NOT_RUN, sizeof(states));
  received = false;
  returning = false;
  scheduler_resume();
  rtifLuaEndHold();
}

void rtifLuaSave(int16_t (&out)[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS],
                 uint8_t (&state)[MAX_SCRIPTS])
{
  memcpy(out, values, sizeof(out));
  memcpy(state, states, sizeof(state));
}

void rtifLuaRestore(const int16_t (&out)[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS],
                    const uint8_t (&state)[MAX_SCRIPTS])
{
  memcpy(values, out, sizeof(values));
  memcpy(states, state, sizeof(states));
}

// ---- Startup hold, only for housekeeping

// Scripts that a throttle needed since the pulses are off. A change of the
// model does not start the pulses.
static uint16_t heldScripts;

bool rtifLuaHold()
{
  for (int i = 0; i < MAX_SCRIPTS; i++)
    for (const LuaFallbackData& output : g_model.splitExt.scripts[i].outputs)
      if (output.throttle) heldScripts |= 1 << i;
  if (!heldScripts) return false;
  if (isLost()) return true;
  for (int i = 0; i < MAX_SCRIPTS; i++)
    if (heldScripts & 1 << i && states[i] != LUAMIX_OK) return true;
  return false;
}

void rtifLuaEndHold() { heldScripts = 0; }
