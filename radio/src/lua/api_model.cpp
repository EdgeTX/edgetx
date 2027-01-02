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

#define LUA_LIB

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include "edgetx.h"
#include "lua_api.h"
#include "../timers.h"
#include "model_init.h"
#include "gvars.h"
#include "mixes.h"

#include "lua_states.h"

#include <storage/sdcard_yaml.h>

// Convert ValueOrSource to Lua integer
// Numeric values pass through; source values use packed SourceRef::toUint32()
// which is always >= 0x01000000, distinguishable from numeric values.
static int32_t valueOrSourceToLuaInt(const ValueOrSource& vs)
{
  if (vs.isSource) {
    return (int32_t)vs.toSourceRef().toUint32();
  }
  return vs.value;
}

// Convert Lua integer to ValueOrSource
// Values >= 0x01000000 are packed SourceRef values
static ValueOrSource luaIntToValueOrSource(int32_t val)
{
  ValueOrSource vs = {};
  if (val >= 0x01000000) {
    SourceRef ref = SourceRef::fromUint32((uint32_t)val);
    vs.setSource(ref);
  } else {
    vs.setNumeric(val);
  }
  return vs;
}

// Logical switch parameters are sources, switches or numbers, depending on the
// function. Sources and switches have the same number as everywhere else in Lua.
enum LuaLswParam : uint8_t { LUA_LSW_NUMBER, LUA_LSW_SOURCE, LUA_LSW_SWITCH };

static LuaLswParam luaLswV1Type(uint8_t func)
{
  switch (lswFamily(func)) {
    case LS_FAMILY_BOOL:
    case LS_FAMILY_STICKY:
    case LS_FAMILY_EDGE:
      return LUA_LSW_SWITCH;
    case LS_FAMILY_TIMER:
      return LUA_LSW_NUMBER;
    default:
      return LUA_LSW_SOURCE;
  }
}

static LuaLswParam luaLswV2Type(uint8_t func)
{
  switch (lswFamily(func)) {
    case LS_FAMILY_BOOL:
    case LS_FAMILY_STICKY:
      return LUA_LSW_SWITCH;
    case LS_FAMILY_COMP:
      return LUA_LSW_SOURCE;
    default:
      return LUA_LSW_NUMBER;
  }
}

static int32_t lswParamToLuaInt(const LSValue& v, LuaLswParam type)
{
  if (type == LUA_LSW_SOURCE) return (int32_t)v.source.toUint32();
  if (type == LUA_LSW_SWITCH) return (int32_t)v.swtch.toUint32();
  return v.value;
}

static LSValue luaIntToLswParam(int32_t val, LuaLswParam type)
{
  LSValue v = {};
  if (type == LUA_LSW_SOURCE)
    v.source = SourceRef::fromUint32((uint32_t)val);
  else if (type == LUA_LSW_SWITCH)
    v.swtch = SwitchRef::fromUint32((uint32_t)val);
  else
    v.value = val;
  return v;
}

// True if the value of a special function is a source
static bool luaCfnValueIsSource(const CustomFunctionData* cfn)
{
  switch (CFN_FUNC(cfn)) {
    case FUNC_PLAY_VALUE:
    case FUNC_VOLUME:
    case FUNC_BACKLIGHT:
      return true;
    case FUNC_ADJUST_GVAR:
      return CFN_GVAR_MODE(cfn) == FUNC_ADJUST_GVAR_SOURCE ||
             CFN_GVAR_MODE(cfn) == FUNC_ADJUST_GVAR_SOURCERAW;
    default:
      return false;
  }
}

// Output limits: numbers are relative to -/+100% in storage, absolute in Lua
static int32_t limitToLuaInt(const ValueOrSource& vs, int numOffset)
{
  if (vs.isSource) return valueOrSourceToLuaInt(vs);
  return vs.value + numOffset;
}

static ValueOrSource luaIntToLimit(int32_t val, int numOffset)
{
  if (val >= 0x01000000) return luaIntToValueOrSource(val);
  ValueOrSource vs = {};
  vs.setNumeric(val - numOffset);
  return vs;
}

#if defined(MULTIMODULE)
#include "pulses/multi.h"
#endif

#if defined(DSMP)
#include "pulses/dsmp.h"
#endif

/*luadoc
@function model.getInfo()

Get current Model information

@retval table model information:
 * `name` (string) model name
 * `extendedLimits` (boolean) extended limits enabled
 * `jitterFilter` (number) model level ADC filter
 * `usbMode` (number) model level USB mode (0 = global, 1 = ask, 2 = joystick, 3 = storage, 4 = serial)
 * `bitmap` (string) bitmap name (not present on X7)
 * `filename` (string) model filename

@status current Introduced in 2.0.6, changed in 2.2.0, filename added in 2.6.0, extendedLimits, jitterFilter, and labels added in 2.8.0, usbMode added in 3.0.0
*/
static int luaModelGetInfo(lua_State *L)
{
  lua_newtable(L);
  lua_pushtablenstring(L, "name", g_model.header.name);
  lua_pushtableboolean(L, "extendedLimits", g_model.extendedLimits);
  lua_pushtableinteger(L, "jitterFilter", g_model.jitterFilter);
  lua_pushtableinteger(L, "usbMode", g_model.usbMode);
#if LCD_DEPTH > 1
  lua_pushtablenstring(L, "bitmap", g_model.header.bitmap);
#endif

#if defined(STORAGE_MODELSLIST)
  lua_pushtablenstring(L, "labels", g_model.header.labels);
  lua_pushtablenstring(L, "filename", g_eeGeneral.currModelFilename);
#else
  lua_pushtablenstring(L, "labels", "");
  char fname[MODELIDX_STRLEN + sizeof(YAML_EXT)];
  getModelNumberStr(g_eeGeneral.currModel, fname);
  strcat(fname, YAML_EXT);
  lua_pushtablenstring(L, "filename", fname);
#endif

  return 1;
}

/*luadoc
@function model.setInfo(value)

Set the current Model information

@param value model information data, see model.getInfo()

@notice If a parameter is missing from the value, then
that parameter remains unchanged.

@status current Introduced in 2.0.6, extendedLimits and jitterFilter added in 2.8.0, usbMode added in 3.0.0
*/
static int luaModelSetInfo(lua_State *L)
{
  luaL_checktype(L, -1, LUA_TTABLE);
  for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
    luaL_checktype(L, -2, LUA_TSTRING); // key is string
    const char * key = luaL_checkstring(L, -2);
    if (!strcmp(key, "name")) {
      const char * name = luaL_checkstring(L, -1);
      strncpy(g_model.header.name, name, sizeof(g_model.header.name));
    }
    else if (!strcmp(key, "extendedLimits")) {
      g_model.extendedLimits = lua_toboolean(L, -1);
    }
    else if (!strcmp(key, "jitterFilter")) {
      auto j = lua_tointeger(L, -1);
      if (j > OVERRIDE_ON) j = OVERRIDE_ON;
      g_model.jitterFilter = j;
    }
    else if (!strcmp(key, "usbMode")) {
      auto m = lua_tointeger(L, -1);
      if (m < USBMODE_GLOBAL || m > USBMODE_SERIAL) m = USBMODE_GLOBAL;
      g_model.usbMode = m;
    }
#if LCD_DEPTH > 1
    else if (!strcmp(key, "bitmap")) {
      const char * name = luaL_checkstring(L, -1);
      strncpy(g_model.header.bitmap, name, LEN_BITMAP_NAME);
    }
#endif
  }
  storageDirty(EE_MODEL);
  return 0;
}

/*luadoc
@function model.getModule(index)

Get RF module parameters

`Type` values:
  * 0 NONE
  * 1 PPM
  * 2 XJT_PXX1
  * 3 ISRM_PXX2
  * 4 DSM2
  * 5 CROSSFIRE
  * 6 MULTIMODULE
  * 7 R9M_PXX1
  * 8 R9M_PXX2
  * 9 R9M_LITE_PXX1
  * 10 R9M_LITE_PXX2
  * 11 R9M_LITE_PRO_PXX1
  * 12 R9M_LITE_PRO_PXX2
  * 13 SBUS
  * 14 XJT_LITE_PXX2
  * 15 MODULE_TYPE_FLYSKY_AFHDS3,
  * 16 ??
  * 17 MODULE_TYPE_LEMON_DSMP

`subType` values for XJT_PXX1:
 * -1 OFF
 * 0 D16
 * 1 D8
 * 2 LR12

@param index (number) module index (0 for internal, 1 for external)

@retval nil requested module does not exist

@retval table module parameters:
 * `subType` (number) protocol index
 * `modelId` (number) receiver number
 * `firstChannel` (number) start channel (0 is CH1)
 * `channelsCount` (number) number of channels sent to module
 * `Type` (number) module type
 * if the module type is Multi additional information are available
 * `protocol` (number) protocol number (Multi only)
 * `subProtocol` (number) sub-protocol number (Multi only)
 * `channelsOrder` (number) first 4 channels expected order (Multi only)
 * if the module type is LemonDSMP additional info is available
 * `channelsOrder` (number) first 4 channels expected order (DSMP only)

@status current Introduced in 2.2.0
*/
static int luaModelGetModule(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < NUM_MODULES) {
    ModuleData & module = g_model.moduleData[idx];
    lua_newtable(L);
    lua_pushtableinteger(L, "subType", module.subType);
    lua_pushtableinteger(L, "modelId", g_model.header.modelId[idx]);
    lua_pushtableinteger(L, "firstChannel", module.channelsStart);
    lua_pushtableinteger(L, "channelsCount", module.getChannelsCount());
    lua_pushtableinteger(L, "Type", module.type);
#if defined(MULTIMODULE)
    if (module.type == MODULE_TYPE_MULTIMODULE) {
      int protocol = g_model.moduleData[idx].multi.rfProtocol + 1;
      int subprotocol = g_model.moduleData[idx].subType;
      lua_pushtableinteger(L, "protocol", protocol);
      lua_pushtableinteger(L, "subProtocol", subprotocol);
      if (getMultiModuleStatus(idx).isValid()) {
        if (getMultiModuleStatus(idx).ch_order == 0xFF)
          lua_pushtableinteger(L, "channelsOrder", -1);
        else
          lua_pushtableinteger(L, "channelsOrder", getMultiModuleStatus(idx).ch_order);
      }
      else {
        lua_pushtableinteger(L, "channelsOrder", -1);
      }
    }
#endif
#if defined(DSMP)
    if (module.type == MODULE_TYPE_LEMON_DSMP) {
      auto& status = getDSMPStatus(idx);
      int ch_order = -1;
      if (status.isValid() && status.ch_order != 0xFF) {
        ch_order = status.ch_order;
      }
      lua_pushtableinteger(L, "channelsOrder", ch_order);
    }
#endif
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setModule(index, value)

Set RF module parameters

@param index (number) module index (0 for internal, 1 for external)

@param value module parameters, see model.getModule()

@notice If a parameter is missing from the value, then
that parameter remains unchanged.

@status current Introduced in 2.2.0, modified in 2.3.12 (proto/subproto)
*/
static int luaModelSetModule(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);

  if (idx < NUM_MODULES) {
#if defined(MULTIMODULE)
    int protocol = -1;
    int subprotocol = -1;
#endif

    ModuleData & module = g_model.moduleData[idx];
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "Type")) {
        uint8_t newtype = luaL_checkinteger(L, -1);
        if (newtype != module.type) {
          setModuleType(idx, newtype);
        }
      }
      else if (!strcmp(key, "subType")) {
        module.subType = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "modelId")) {
        g_model.header.modelId[idx] = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "firstChannel")) {
        module.channelsStart = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "channelsCount")) {
        module.channelsCount = luaL_checkinteger(L, -1) - 8;
      }
#if defined(MULTIMODULE)
      else if (!strcmp(key, "protocol")) {
        protocol = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "subProtocol")) {
        subprotocol = luaL_checkinteger(L, -1);
      }
#endif
    }
#if defined(MULTIMODULE)
    if (protocol > 0 && subprotocol >= 0) {
      g_model.moduleData[idx].multi.rfProtocol = protocol - 1;
      g_model.moduleData[idx].subType = subprotocol;
    }
#endif
    storageDirty(EE_MODEL);
  }
  return 0;
}

/*luadoc
@function model.getTimer(timer)

Get model timer parameters

@param timer (number) timer index (0 for Timer 1)

@retval nil requested timer does not exist

@retval table timer parameters:
 * `mode` (number) timer trigger source: off, abs, stk,  stk%, sw/!sw, !m_sw/!m_sw
 * `start` (number) start value [seconds], 0 for up timer, 0> down timer
 * `value` (number) current value [seconds]
 * `countdownBeep` (number) countdown beep (0­ = silent, 1 =­ beeps, 2­ = voice)
 * `minuteBeep` (boolean) minute beep
 * `persistent` (number) persistent timer
 * `name` (string) timer name
 * `showElapsed` (boolean) show elapsed

@status current Introduced in 2.0.0, name added in 2.3.6, showElapsed added in 2.8.0
*/
static int luaModelGetTimer(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_TIMERS) {
    TimerData & timer = g_model.timers[idx];
    lua_newtable(L);
    lua_pushtableinteger(L, "mode", timer.mode);
    lua_pushtableinteger(L, "start", timer.start);
    lua_pushtableinteger(L, "value", timersStates[idx].val);
    lua_pushtableinteger(L, "countdownBeep", timer.countdownBeep);
    lua_pushtableboolean(L, "minuteBeep", timer.minuteBeep);
    lua_pushtableinteger(L, "persistent", timer.persistent);
    lua_pushtablenstring(L, "name", timer.name);
    lua_pushtableboolean(L, "showElapsed", timer.showElapsed);
    lua_pushtableinteger(L, "switch", timer.swtch.toUint32());
    lua_pushtableinteger(L, "countdownStart", timer.countdownStart);
    lua_pushtableinteger(L, "extraHaptic", timer.extraHaptic);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setTimer(timer, value)

Set model timer parameters

@param timer (number) timer index (0 for Timer 1)

@param value timer parameters, see model.getTimer()

@notice If a parameter is missing from the value, then
that parameter remains unchanged.

@status current Introduced in 2.0.0, name added in 2.3.6, showElapsed added in 2.8.0
*/
static int luaModelSetTimer(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);

  if (idx < MAX_TIMERS) {
    TimerData & timer = g_model.timers[idx];
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "mode")) {
        timer.mode = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "start")) {
        timer.start = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "value")) {
        timersStates[idx].val = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "countdownBeep")) {
        timer.countdownBeep = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "minuteBeep")) {
        timer.minuteBeep = lua_toboolean(L, -1);
      }
      else if (!strcmp(key, "persistent")) {
        timer.persistent = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "name")) {
        const char * name = luaL_checkstring(L, -1);
        strncpy(timer.name, name, sizeof(timer.name));
      }
      else if (!strcmp(key, "showElapsed")) {
        timer.showElapsed = lua_toboolean(L, -1);
      } 
      else if (!strcmp(key, "switch")) {
        timer.swtch = SwitchRef::fromUint32(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "countdownStart")) {
        timer.countdownStart = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "extraHaptic")) {
        timer.extraHaptic = lua_tointeger(L, -1);
      }
    }
    storageDirty(EE_MODEL);
  }
  return 0;
}

/*luadoc
@function model.resetTimer(timer)

Reset model timer to a startup value

@param timer (number) timer index (0 for Timer 1)

@status current Introduced in TODO
*/
static int luaModelResetTimer(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_TIMERS) {
    timerReset(idx);
  }
  return 0;
}

// Out of range switches are treated as no switch
static SwitchRef luaCheckSwitch(lua_Integer swtch)
{
  SwitchRef ref = SwitchRef::fromUint32((uint32_t)swtch);
  return isSwitchRefInRange(ref) ? ref : SwitchRef{};
}

// Curve function and custom curve values index arrays, so reset invalid ones
static void luaCheckCurveRef(CurveRef& curve)
{
  const ValueOrSource& v = curve.value;

  switch (curve.type) {
    case CURVE_REF_DIFF:
    case CURVE_REF_EXPO:
      // value is limited when used
      break;
    case CURVE_REF_FUNC:
      if (v.isSource || v.value < 0 || v.value >= CURVE_BASE)
        curve.value.setNumeric(0);
      break;
    case CURVE_REF_CUSTOM:
      if (v.isSource || abs(v.value) > MAX_CURVES)
        curve.value.setNumeric(0);
      break;
    default:
      curve.type = CURVE_REF_DIFF;
      curve.value.setNumeric(0);
      break;
  }
}

static unsigned int getFirstInput(unsigned int chn)
{
  for (unsigned int i=0; i<MAX_EXPOS; i++) {
    ExpoData * expo = expoAddress(i);
    if (expo->srcRaw.isNone() || expo->chn >= chn) {
      return i;
    }
  }
  return 0;
}

static unsigned int getInputsCountFromFirst(unsigned int chn, unsigned int first)
{
  unsigned int count = 0;
  for (unsigned int i=first; i<MAX_EXPOS; i++) {
    ExpoData * expo = expoAddress(i);
    if (expo->srcRaw.isNone() || expo->chn!=chn) break;
    count++;
  }
  return count;
}

static unsigned int getInputsCount(unsigned int chn)
{
  return getInputsCountFromFirst(chn, getFirstInput(chn));
}

/*luadoc
@function model.getInputsCount(input)

Return number of lines for given input

@param input (unsigned number) input number (use 0 for Input1)

@retval number number of configured lines for given input

@status current Introduced in 2.0.0
*/
static int luaModelGetInputsCount(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  int count = getInputsCount(chn);
  lua_pushinteger(L, count);
  return 1;
}

/*luadoc
@function model.deleteFlightModes()

Clear all flightModes

@status current Introduced in 2.3.10
*/
static int luaModelDeleteFlightModes(lua_State *L)
{
  memset(g_model.flightModeData, 0, sizeof(g_model.flightModeData));
  storageDirty(EE_MODEL);
  return 0;
}

/*luadoc
@function model.getFlightMode(index)

@param index (unsigned number) flight mode number (use 0 for FM0)
 
Return input data for given input and line number

@retval nil requested input or line does not exist

@retval table input data:
 * `name` (string) input line name
 * `switch` (number) input switch index
 * `fadeIn` (number) fade in value (in 0.1s)
 * `fadeOut` (number) fade out value (in 0.1s)
 * `trimsValues` (table) table of trim values:
   * `key` is trim number (zero based)
   * `value` is trim value
 * `trimsModes` (table) table of trim mode:
   * `key` is trim number (zero based)
   * `value` is trim mode

@status current Introduced in 2.3.10
*/
static int luaModelGetFlightMode(lua_State * L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_FLIGHT_MODES) {
    FlightModeData * fm = flightModeAddress(idx);
    lua_newtable(L);
    lua_pushtablenstring(L, "name", fm->name);
    lua_pushtableinteger(L, "switch", fm->swtch.toUint32());
    lua_pushtableinteger(L, "fadeIn", fm->fadeIn);
    lua_pushtableinteger(L, "fadeOut", fm->fadeOut);
    lua_pushstring(L, "trimsValues");
    lua_newtable(L);
    for (uint8_t i = 0; i < keysGetMaxTrims(); i++) {
      lua_pushinteger(L, i + 1);
      lua_pushinteger(L, fm->trim[i].value);
      lua_settable(L, -3);
    }
    lua_settable(L, -3);
    lua_pushstring(L, "trimsModes");
    lua_newtable(L);
    for (uint8_t i = 0; i < keysGetMaxTrims(); i++) {
      lua_pushinteger(L, i + 1);
      lua_pushinteger(L, fm->trim[i].mode);
      lua_settable(L, -3);
    }
    lua_settable(L, -3);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setFlightMode(index, params)

Set Flight mode parameters

@param index (unsigned number) flight mode number (use 0 for FM0)

@param params see model.getFlightMode return format for table format.

@status current Introduced in 2.3.10
*/
static int luaModelSetFlightMode(lua_State * L)
{
  unsigned int flightMode = luaL_checkinteger(L, 1);

  if (flightMode >= MAX_FLIGHT_MODES) {
    lua_pushinteger(L, 2);
    return 1;
  }
  FlightModeData * fm = flightModeAddress(flightMode);
  luaL_checktype(L, -1, LUA_TTABLE);
  auto max_trims = keysGetMaxTrims();
  for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
    luaL_checktype(L, -2, LUA_TSTRING); // key is string
    const char * key = luaL_checkstring(L, -2);
    if (!strcmp(key, "name")) {
      const char * name = luaL_checkstring(L, -1);
      strncpy(fm->name, name, sizeof(fm->name));
    }
    else if (!strcmp(key, "switch")) {
      fm->swtch = SwitchRef::fromUint32(luaL_checkinteger(L, -1));
    }
    else if (!strcmp(key, "fadeIn")) {
      fm->fadeIn = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "fadeOut")) {
      fm->fadeOut = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "trimsValues")) {
      luaL_checktype(L, -1, LUA_TTABLE);
      for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
        int idx = luaL_checkinteger(L, -2) - 1; // key is integer
        if (idx < 0 || idx >= max_trims) continue;
        int16_t val = luaL_checkinteger(L, -1);
        if (g_model.extendedTrims)
          val = limit<int16_t>(TRIM_EXTENDED_MIN, val, TRIM_EXTENDED_MAX);
        else
          val = limit<int16_t>(TRIM_MIN, val, TRIM_MAX);
        if (idx < max_trims)
          fm->trim[idx].value = val;
      }
    }
    else if (!strcmp(key, "trimsModes")) {
      luaL_checktype(L, -1, LUA_TTABLE);
      for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
        int idx = luaL_checkinteger(L, -2) - 1; // key is integer
        if (idx < 0 || idx >= max_trims) continue;
        uint16_t val = luaL_checkinteger(L, -1);
        if (idx < max_trims)
          fm->trim[idx].mode = (val & 0x1F);
      }
    }
  }
  storageDirty(EE_MODEL);
  lua_pushinteger(L, 0);
  return 1;
}

/*luadoc
@function model.getInput(input, line)

Return input data for given input and line number

@param input (unsigned number) input number (use 0 for Input1)

@param line  (unsigned number) input line (use 0 for first line)

@retval nil requested input or line does not exist

@retval table input data:
 * `name` (string) input line name
 * `inputName` (string) input input name
 * `source` (number) input source index
 * `scale` (number)  input scaling (for telemetry)
 * `weight` (number) input weight
 * `offset` (number) input offset
 * `switch` (number) input switch index
 * `curveType` (number) curve type (function, expo, custom curve)
 * `curveValue` (number) curve index
 * `carryTrim` deprecated, please use trimSource instead. WARNING: carryTrim was getting negative values (carryTrim = - trimSource)
 * `trimSource` (number) a positive number representing trim source
 * `side` (number) input side (positive, negative or all)
 * `flightModes` (number) bit-mask of active flight modes

@status current Introduced in 2.0.0, curveType/curveValue/carryTrim added in 2.3, inputName added 2.3.10, flighmode reworked in 2.3.11, broken carryTrim replaced by trimSource in 2.8.1, scale added in 2.10, side added in 2.11
*/
static int luaModelGetInput(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  unsigned int idx = luaL_checkinteger(L, 2);
  unsigned int first = getFirstInput(chn);
  unsigned int count = getInputsCountFromFirst(chn, first);
  if (idx < count) {
    ExpoData * expo = expoAddress(first+idx);
    lua_newtable(L);
    lua_pushtablenstring(L, "name", expo->name);
    lua_pushtablenstring(L, "inputName", g_model.inputNames[chn]);
    lua_pushtableinteger(L, "source", expo->srcRaw.toUint32());
    lua_pushtableinteger(L, "scale", expo->scale);
    lua_pushtableinteger(L, "weight", valueOrSourceToLuaInt(expo->weight));
    lua_pushtableinteger(L, "offset", valueOrSourceToLuaInt(expo->offset));
    lua_pushtableinteger(L, "switch", expo->swtch.toUint32());
    lua_pushtableinteger(L, "curveType", expo->curve.type);
    lua_pushtableinteger(L, "curveValue", valueOrSourceToLuaInt(expo->curve.value));
    lua_pushtableinteger(L, "trimSource", - expo->trimSource);
    lua_pushtableinteger(L, "side", expo->mode);
    lua_pushtableinteger(L, "flightModes", expo->flightModes);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.insertInput(input, line, value)

Insert an Input at specified line

@param input (unsigned number) input number (use 0 for Input1)

@param line  (unsigned number) input line (use 0 for first line)

@param value (table) input data, see model.getInput()

@status current Introduced in 2.0.0, curveType/curveValue/carryTrim added in 2.3, inputName added 2.3.10, broken carryTrim replaced by trimSource in EdgeTX 2.8.1, scale added in 2.10
*/
static int luaModelInsertInput(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  unsigned int idx = luaL_checkinteger(L, 2);

  unsigned int first = getFirstInput(chn);
  unsigned int count = getInputsCountFromFirst(chn, first);

  if (chn<MAX_INPUTS && getExposCount()<MAX_EXPOS && idx<=count) {
    idx = first + idx;
    s_currCh = chn + 1;
#if defined(COLORLCD)
    insertExpo(idx, chn);
#else
    insertExpo(idx);
#endif
    ExpoData * expo = expoAddress(idx);
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "name")) {
        const char * name = luaL_checkstring(L, -1);
        strncpy(expo->name, name, sizeof(expo->name));
      }
      else if (!strcmp(key, "inputName")) {
        const char * name = luaL_checkstring(L, -1);
        strncpy(g_model.inputNames[chn], name, LEN_INPUT_NAME);
      }
      else if (!strcmp(key, "source")) {
        expo->srcRaw = SourceRef::fromUint32(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "scale")) {
        expo->scale = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "side")) {
        expo->mode = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "weight")) {
        expo->weight = luaIntToValueOrSource(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "offset")) {
        expo->offset = luaIntToValueOrSource(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "switch")) {
        expo->swtch = luaCheckSwitch(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "curveType")) {
        expo->curve.type = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "curveValue")) {
        expo->curve.value = luaIntToValueOrSource(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "trimSource")) {
        expo->trimSource = - luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "flightModes")) {
        expo->flightModes = luaL_checkinteger(L, -1);
      }
    }
    luaCheckCurveRef(expo->curve);
  }

  return 0;
}

/*luadoc
@function model.deleteInput(input, line)

Delete line from specified input

@param input (unsigned number) input number (use 0 for Input1)

@param line  (unsigned number) input line (use 0 for first line)

@status current Introduced in 2.0.0
*/
static int luaModelDeleteInput(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  unsigned int idx = luaL_checkinteger(L, 2);

  int first = getFirstInput(chn);
  unsigned int count = getInputsCountFromFirst(chn, first);

  if (idx < count) {
    deleteExpo(first+idx);
  }

  return 0;
}

/*luadoc
@function model.deleteInputs()

Delete all Inputs

@status current Introduced in 2.0.0
*/
static int luaModelDeleteInputs(lua_State *L)
{
  clearInputs();
  storageDirty(EE_MODEL);
  return 0;
}

/*luadoc
@function model.defaultInputs()

Set all inputs to defaults

@status current Introduced in 2.0.0
*/
static int luaModelDefaultInputs(lua_State *L)
{
  clearInputs();
  setDefaultInputs();
  return 0;
}

static unsigned int getFirstMix(unsigned int chn)
{
  for (unsigned int i=0; i<MAX_MIXERS; i++) {
    MixData * mix = mixAddress(i);
    if (mix->srcRaw.isNone() || mix->destCh>=chn) {
      return i;
    }
  }
  return 0;
}

static unsigned int getMixesCountFromFirst(unsigned int chn, unsigned int first)
{
  unsigned int count = 0;
  for (unsigned int i=first; i<MAX_MIXERS; i++) {
    MixData * mix = mixAddress(i);
    if (mix->srcRaw.isNone() || mix->destCh!=chn) break;
    count++;
  }
  return count;
}

static unsigned int getMixesCount(unsigned int chn)
{
  return getMixesCountFromFirst(chn, getFirstMix(chn));
}

/*luadoc
@function model.getMixesCount(channel)

Get the number of Mixer lines that the specified Channel has

@param channel (unsigned number) channel number (use 0 for CH1)

@retval number number of mixes for requested channel

@status current Introduced in 2.0.0
*/
static int luaModelGetMixesCount(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  unsigned int count = getMixesCount(chn);
  lua_pushinteger(L, count);
  return 1;
}

/*luadoc
@function model.getMix(channel, line)

Get configuration for specified Mix

@param channel (unsigned number) channel number (use 0 for CH1)

@param line (unsigned number) mix number (use 0 for first line(mix))

@retval nil requested channel or line does not exist

@retval table mix data:
 * `name` (string) mix line name
 * `source` (number) source index
 * `weight` (number) weight value (-512 to 511) or source (>= 1024 or <= -1024)
 * `offset` (number) offset value (-512 to 511) or source (>= 1024 or <= -1024)
 * `switch` (number) switch index
 * `multiplex` (number) multiplex (0 = ADD, 1 = MULTIPLY, 2 = REPLACE)
 * `curveType` (number) curve type (function, expo, custom curve)
 * `curveValue` (number) curve index
 * `flightModes` (number) bit-mask of active flight modes
 * `carryTrim` (boolean) carry trim
 * `mixWarn` (number) warning (0 = off, 1 = 1 beep, .. 3 = 3 beeps)
 * `delayPrec` precision of delay up/down (1 or 10)
 * `delayUp` (number) delay up (time in 1/10 s)
 * `delayDown` (number) delay down
 * `speedPrec` precision of speed up/down (1 or 10)
 * `speedUp` (number) speed up
 * `speedDown` (number) speed down

@status current Introduced in 2.0.0, parameters below `multiplex` added in 2.0.13, `speedPrec` added in 2.10, `delayPrec` added in 2.11
*/
static int luaModelGetMix(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  unsigned int idx = luaL_checkinteger(L, 2);
  unsigned int first = getFirstMix(chn);
  unsigned int count = getMixesCountFromFirst(chn, first);
  if (idx < count) {
    MixData * mix = mixAddress(first+idx);
    lua_newtable(L);
    lua_pushtablenstring(L, "name", mix->name);
    lua_pushtableinteger(L, "source", mix->srcRaw.toUint32());
    lua_pushtableinteger(L, "weight", valueOrSourceToLuaInt(mix->weight));
    lua_pushtableinteger(L, "offset", valueOrSourceToLuaInt(mix->offset));
    lua_pushtableinteger(L, "switch", mix->swtch.toUint32());
    lua_pushtableinteger(L, "curveType", mix->curve.type);
    lua_pushtableinteger(L, "curveValue", valueOrSourceToLuaInt(mix->curve.value));
    lua_pushtableinteger(L, "multiplex", mix->mltpx);
    lua_pushtableinteger(L, "flightModes", mix->flightModes);
    lua_pushtableboolean(L, "carryTrim", mix->carryTrim);
    lua_pushtableinteger(L, "mixWarn", mix->mixWarn);
    lua_pushtableinteger(L, "delayPrec", mix->delayPrec);
    lua_pushtableinteger(L, "delayUp", mix->delayUp);
    lua_pushtableinteger(L, "delayDown", mix->delayDown);
    lua_pushtableinteger(L, "speedPrec", mix->speedPrec);
    lua_pushtableinteger(L, "speedUp", mix->speedUp);
    lua_pushtableinteger(L, "speedDown", mix->speedDown);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.insertMix(channel, line, value)

Insert a mixer line into Channel

@param channel (unsigned number) channel number (use 0 for CH1)

@param line (unsigned number) mix number (use 0 for first line(mix))

@param value (table) see model.getMix() for table format

@status current Introduced in 2.0.0, parameters below `multiplex` added in 2.0.13
*/
static int luaModelInsertMix(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  unsigned int idx = luaL_checkinteger(L, 2);

  unsigned int first = getFirstMix(chn);
  unsigned int count = getMixesCountFromFirst(chn, first);

  if (chn<MAX_OUTPUT_CHANNELS && getMixCount()<MAX_MIXERS && idx<=count) {
    idx += first;
    insertMix(idx, chn);
    MixData *mix = mixAddress(idx);
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "name")) {
        const char * name = luaL_checkstring(L, -1);
        strncpy(mix->name, name, sizeof(mix->name));
      }
      else if (!strcmp(key, "source")) {
        mix->srcRaw = SourceRef::fromUint32(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "weight")) {
        mix->weight = luaIntToValueOrSource(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "offset")) {
        mix->offset = luaIntToValueOrSource(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "switch")) {
        mix->swtch = luaCheckSwitch(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "curveType")) {
        mix->curve.type = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "curveValue")) {
        mix->curve.value = luaIntToValueOrSource(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "multiplex")) {
        // Out of range values are treated as ADD (same as mixer and YAML load)
        lua_Integer mltpx = luaL_checkinteger(L, -1);
        mix->mltpx = (mltpx >= MLTPX_ADD && mltpx <= MLTPX_REPL) ? mltpx : MLTPX_ADD;
      }
      else if (!strcmp(key, "flightModes")) {
        mix->flightModes = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "carryTrim")) {
        mix->carryTrim = lua_toboolean(L, -1);
      }
      else if (!strcmp(key, "mixWarn")) {
        mix->mixWarn = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "delayPrec")) {
        mix->delayPrec = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "delayUp")) {
        mix->delayUp = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "delayDown")) {
        mix->delayDown = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "speedPrec")) {
        mix->speedPrec = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "speedUp")) {
        mix->speedUp = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "speedDown")) {
        mix->speedDown = luaL_checkinteger(L, -1);
      }
    }
    luaCheckCurveRef(mix->curve);
  }

  return 0;
}

/*luadoc
@function model.deleteMix(channel, line)

Delete mixer line from specified Channel

@param channel (unsigned number) channel number (use 0 for CH1)

@param line (unsigned number) mix number (use 0 for first line(mix))

@status current Introduced in 2.0.0
*/
static int luaModelDeleteMix(lua_State *L)
{
  unsigned int chn = luaL_checkinteger(L, 1);
  unsigned int idx = luaL_checkinteger(L, 2);

  unsigned int first = getFirstMix(chn);
  unsigned int count = getMixesCountFromFirst(chn, first);

  if (idx < count) {
    deleteMix(first+idx);
  }

  return 0;
}

/*luadoc
@function model.deleteMixes()

Remove all mixers

@status current Introduced in 2.0.0
*/
static int luaModelDeleteMixes(lua_State *L)
{
  memset(g_model.mixData, 0, sizeof(g_model.mixData));
  storageDirty(EE_MODEL);
  return 0;
}

/*luadoc
@function model.getSwitchWarning(switch)

Get warning state for a switch

@param switch (unsigned number) switch number (use 0 for SA)
@param switch (string) switch name

@retval nil when switch is a toggle or does not exist
@retval number
0 = no warning
1 = switch up
2 = switch middle
3 = switch down

@status current Introduced in 3.0.0
*/

static int luaModelGetSwitchWarning(lua_State *L)
{
  unsigned int sw = UINT_MAX;  // not a valid switch index (0 is the first switch)
  if (lua_isnumber(L, 1)) {
    sw = luaL_checkinteger(L, 1);
  }
  else {
    // convert from field name to its number
    const char *name = luaL_checkstring(L, 1);
    LuaField field;
    bool found = luaFindFieldByName(name, field);
    SourceRef ref = SourceRef::fromUint32(field.id);
    if (found && ref.type == SOURCE_TYPE_SWITCH) {
      sw = ref.index;
    }
  }

  if (sw < switchGetMaxAllSwitches() && SWITCH_WARNING_ALLOWED(sw)) {
    lua_pushinteger(L, g_model.getSwitchWarning(sw));
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setSwitchWarning(switch, state)

Set warning state for a switch

@param switch (unsigned number) switch number (use 0 for SA)
@param switch (string) switch name

@param state (number) state
0 = no warning
1 = switch up
2 = switch middle
3 = switch down

@retval boolean true when the warning state was set

@retval nil when switch is a toggle or does not exist, or state is out of range

@status current Introduced in 3.0.0
*/

static int luaModelSetSwitchWarning(lua_State *L)
{
  unsigned int sw = UINT_MAX;  // not a valid switch index (0 is the first switch)
  if (lua_isnumber(L, 1)) {
    sw = luaL_checkinteger(L, 1);
  }
  else {
    // convert from field name to its number
    const char *name = luaL_checkstring(L, 1);
    LuaField field;
    bool found = luaFindFieldByName(name, field);
    SourceRef ref = SourceRef::fromUint32(field.id);
    if (found && ref.type == SOURCE_TYPE_SWITCH) {
      sw = ref.index;
    }
  }
  unsigned int newstate = luaL_checkinteger(L, 2);

  if (sw < switchGetMaxAllSwitches() && SWITCH_WARNING_ALLOWED(sw) && newstate < 4) {
    g_model.setSwitchWarning(sw, newstate);
    storageDirty(EE_MODEL);
    lua_pushboolean(L, true);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.getLogicalSwitch(switch)

Get Logical Switch parameters

@param switch (unsigned number) logical switch number (use 0 for LS1)

@retval nil requested logical switch does not exist

@retval table logical switch data:
 * `func` (number) function index
 * `v1` (number) V1 value (index)
 * `v2` (number) V2 value (index or value)
 * `v3` (number) V3 value (index or value)
 * `and` (number) AND switch index
 * `delay` (number) delay (time in 1/10 s)
 * `duration` (number) duration (time in 1/10 s)
 * `state` (boolean) current state of the logical switch
 * `persistent` (boolean) if true then the state is persistent across reboot of the radio

@status current Introduced in 2.0.0, state and persistent added in 2.11.2
*/
static int luaModelGetLogicalSwitch(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_LOGICAL_SWITCHES) {
    LogicalSwitchData * sw = lswAddress(idx);
    lua_newtable(L);
    lua_pushtableinteger(L, "func", sw->func);
    lua_pushtableinteger(L, "v1", lswParamToLuaInt(sw->v1, luaLswV1Type(sw->func)));
    lua_pushtableinteger(L, "v2", lswParamToLuaInt(sw->v2, luaLswV2Type(sw->func)));
    lua_pushtableinteger(L, "v3", sw->v3);
    lua_pushtableinteger(L, "and", sw->andsw.toUint32());
    lua_pushtableinteger(L, "delay", sw->delay);
    lua_pushtableinteger(L, "duration", sw->duration); 
    lua_pushtableboolean(L, "state", sw->lsState);
    lua_pushtableboolean(L, "persistent", sw->lsPersist);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setLogicalSwitch(switch, value)

Set Logical Switch parameters

@param switch (unsigned number) logical switch number (use 0 for LS1)

@param value (table) see model.getLogicalSwitch() for table format

@notice If a parameter is missing from the value, then
that parameter remains unchanged.

@notice To set the `and` member (which is Lua keyword)
use the following syntax: `model.setLogicalSwitch(30, {func=4,v1=1,v2=-99, ["and"]=24})`

@status current Introduced in 2.0.0, state and persistent added in 2.11.2
*/
static int luaModelSetLogicalSwitch(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_LOGICAL_SWITCHES) {
    LogicalSwitchData * sw = lswAddress(idx);
    memclear(sw, sizeof(LogicalSwitchData));
    int32_t v1 = 0, v2 = 0;  // their type depends on func, which may come later
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "func")) {
        sw->func = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "v1")) {
        v1 = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "v2")) {
        v2 = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "v3")) {
        sw->v3 = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "and")) {
        sw->andsw = SwitchRef::fromUint32(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "delay")) {
        sw->delay = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "duration")) {
        sw->duration = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "state")) {
        sw->lsState = lua_toboolean(L, -1);
      }
      else if (!strcmp(key, "persistent")) {
        sw->lsPersist = lua_toboolean(L, -1);
      }
    }
    sw->v1 = luaIntToLswParam(v1, luaLswV1Type(sw->func));
    sw->v2 = luaIntToLswParam(v2, luaLswV2Type(sw->func));
    storageDirty(EE_MODEL);
  }

  return 0;
}

/*luadoc
@function model.getCurve(curve)

Get Curve parameters

@param curve (unsigned number) curve number (use 0 for Curve1)

@retval nil requested curve does not exist

@retval table curve data:
 * `name` (string) name
 * `type` (number) type
 * `smooth` (boolean) smooth
 * `points` (number) number of points
 * `y` (table) table of Y values:
   * `key` is point number (zero based)
   * `value` is y value
 * `x` (table) **only included for custom curve type**:
   * `key` is point number (zero based)
   * `value` is x value

 Note that functions returns the tables starting with index 0 contrary to LUA's
 usual index starting with 1

@status current Introduced in 2.0.12
*/
static int luaModelGetCurve(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_CURVES) {
    CurveHeader & CurveHeader = g_model.curves[idx];
    lua_newtable(L);
    lua_pushtablenstring(L, "name", CurveHeader.name);
    lua_pushtableinteger(L, "type", CurveHeader.type);
    lua_pushtableboolean(L, "smooth", CurveHeader.smooth);
    lua_pushtableinteger(L, "points", CurveHeader.points + 5);
    lua_pushstring(L, "y");
    lua_newtable(L);
    int8_t * point = curveAddress(idx);
    for (int i=0; i < CurveHeader.points + 5; i++) {
      lua_pushinteger(L, i + 1);
      lua_pushinteger(L, *point++);
      lua_settable(L, -3);
    }
    lua_settable(L, -3);
    if (CurveHeader.type == CURVE_TYPE_CUSTOM) {
      lua_pushstring(L, "x");
      lua_newtable(L);
      lua_pushinteger(L, 1);
      lua_pushinteger(L, -100);
      lua_settable(L, -3);
      for (int i=0; i < CurveHeader.points + 3; i++) {
        lua_pushinteger(L, i + 2);
        lua_pushinteger(L, *point++);
        lua_settable(L, -3);
      }
      lua_pushinteger(L, CurveHeader.points + 5);
      lua_pushinteger(L, 100);
      lua_settable(L, -3);
      lua_settable(L, -3);
    }
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setCurve(curve, params)

Set Curve parameters

@param curve (unsigned number) curve number (use 0 for Curve1)

@param params see model.getCurve return format for table format. setCurve uses standard
 lua array indexing and arrays start at index 1

The first and last x value must -100 and 100 and x values must be monotonically increasing

@retval  0 - Everything okay
         1 - Wrong number of points
         2 - Invalid Curve number
         3 - Cuve does not fit anymore
         4 - point of out of index
         5 - x value not monotonically increasing
         6 - y value not in range [-100;100]
         7 - extra values for y are set
         8 - extra values for x are set

@status current Introduced in 2.2.0

Example setting a 4-point custom curve:
```lua
  params = {}
  params["x"] =  {-100, -34, 77, 100}
  params["y"] = {-70, 20, -89, -100}
  params["smooth"] = true
  params["type"] = 1
  val =  model.setCurve(2, params)
 ```
setting a 6-point standard smoothed curve
 ```lua
 val = model.setCurve(3, {smooth=true, y={-100, -50, 0, 50, 100, 80}})
 ```

*/
static int luaModelSetCurve(lua_State *L)
{
  unsigned int curveIdx = luaL_checkinteger(L, 1);

  if (curveIdx >= MAX_CURVES) {
    lua_pushinteger(L, 2);
    return 1;
  }
  int8_t xPoints[MAX_POINTS_PER_CURVE];
  int8_t yPoints[MAX_POINTS_PER_CURVE];

  // Init to invalid values
  memset(xPoints, -127, sizeof(xPoints));
  memset(yPoints, -127, sizeof(yPoints));


  CurveHeader &destCurveHeader = g_model.curves[curveIdx];
  CurveHeader newCurveHeader;
  memclear(&newCurveHeader, sizeof(CurveHeader));

  luaL_checktype(L, -1, LUA_TTABLE);
  for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
    luaL_checktype(L, -2, LUA_TSTRING); // key is string
    const char *key = luaL_checkstring(L, -2);
    if (!strcmp(key, "name")) {
      const char *name = luaL_checkstring(L, -1);
      strncpy(newCurveHeader.name, name, sizeof(newCurveHeader.name));
    }
    else if (!strcmp(key, "type")) {
      newCurveHeader.type = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "smooth")) {
      // Earlier version of this api expected a 0/1 integer instead of a boolean
      // Still accept a 0/1 here
      if (lua_isboolean(L,-1))
        newCurveHeader.smooth = lua_toboolean(L, -1);
      else
        newCurveHeader.smooth = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "x") || !strcmp(key, "y")) {
      luaL_checktype(L, -1, LUA_TTABLE);
      bool isX = !strcmp(key, "x");

      for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
        int idx = luaL_checkinteger(L, -2) - 1; // key is integer
        if (idx < 0 || idx > MAX_POINTS_PER_CURVE) {
          lua_pushinteger(L, 4);
          return 1;
        }
        int8_t val = luaL_checkinteger(L, -1);
        if (val < -100 || val > 100) {
          lua_pushinteger(L, 6);
          return 1;
        }
        if (isX)
          xPoints[idx] = val;
        else
          yPoints[idx] = val;
      }
    }
  }
  // Check how many points are set
  int numPoints = 0;
  for (numPoints = 0; numPoints < MAX_POINTS_PER_CURVE; numPoints += 1) {
    if (yPoints[numPoints] == -127)
      break;
  }
  newCurveHeader.points = numPoints - 5;

  if (numPoints < MIN_POINTS_PER_CURVE || numPoints > MAX_POINTS_PER_CURVE) {
    lua_pushinteger(L, 1);
    return 1;
  }

  if (newCurveHeader.type == CURVE_TYPE_CUSTOM) {

    // The rest of the points are checked by the monotonic condition
    for (unsigned int i=numPoints; i < sizeof(xPoints);i++)
    {
      if (xPoints[i] != -127)
      {
        lua_pushinteger(L, 8);
        return 1;
      }
    }

    // Check first and last point
    if (xPoints[0] != -100 || xPoints[newCurveHeader.points + 4] != 100) {
      lua_pushinteger(L, 5);
      return 1;
    }

    // Check that x values are increasing
    for (int i = 1; i < numPoints; i++) {
      if (xPoints[i - 1] > xPoints[i]) {
        lua_pushinteger(L, 5);
        return 1;
      }
    }
  }

  // Check that ypoints have the right number of points set
  for (int i=0; i <  5 + newCurveHeader.points;i++)
  {
    if (yPoints[i] == -127)
    {
      lua_pushinteger(L, 7);
      return 1;
    }
  }

  // Calculate size of curve we replace
  int oldCurveMemSize;
  if (destCurveHeader.type == CURVE_TYPE_STANDARD) {
    oldCurveMemSize = 5 + destCurveHeader.points;
  }
  else {
    oldCurveMemSize = 8 + 2 * destCurveHeader.points;
  }

  // Calculate own size
  int newCurveMemSize;
  if (newCurveHeader.type == CURVE_TYPE_STANDARD)
    newCurveMemSize = 5 + newCurveHeader.points;
  else
    newCurveMemSize = 8 + 2 * newCurveHeader.points;

  int shift = newCurveMemSize - oldCurveMemSize;

  // Also checks if new curve size would fit
  if (!moveCurve(curveIdx, shift)) {
    lua_pushinteger(L, 3);
    TRACE("curve shift is  %d", shift);
    return 1;
  }

  // Curve fits into mem, fill new curve
  destCurveHeader = newCurveHeader;

  int8_t *point = curveAddress(curveIdx);
  for (int i = 0; i < destCurveHeader.points + 5; i++) {
    *point++ = yPoints[i];
  }

  if (destCurveHeader.type == CURVE_TYPE_CUSTOM) {
    for (int i = 1; i < destCurveHeader.points + 4; i++) {
      *point++ = xPoints[i];
    }
  }
  storageDirty(EE_MODEL);

  lua_pushinteger(L, 0);
  return 1;
}

/*luadoc
@function model.getCustomFunction(function)

Get Custom Function parameters

@param function (unsigned number) custom function number (use 0 for CF1)

@retval nil requested custom function does not exist

@retval table custom function data:
 * `switch` (number) switch index
 * `func` (number) function index
 * `name` (string)  Name of track to play (only returned only returned if action is play track, sound or script)
 * `value` (number) value (only returned only returned if action is **not** play track, sound or script)
 * `mode` (number) mode (only returned only returned if action is **not** play track, sound or script)
 * `param` (number) parameter (only returned only returned if action is **not** play track, sound or script)
 * `active` (number) 0 = disabled, 1 = enabled
 * `repetition` (number) -1 to 60, range and meaning depend on function

@status current Introduced in 2.0.0, TODO rename function
*/
static int luaModelGetCustomFunction(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_SPECIAL_FUNCTIONS) {
    CustomFunctionData * cfn = &g_model.customFn[idx];
    lua_newtable(L);
    lua_pushtableinteger(L, "switch", CFN_SWITCH(cfn).toUint32());
    lua_pushtableinteger(L, "func", CFN_FUNC(cfn));
    if (CFN_FUNC(cfn) == FUNC_PLAY_TRACK || CFN_FUNC(cfn) == FUNC_BACKGND_MUSIC || CFN_FUNC(cfn) == FUNC_PLAY_SCRIPT || CFN_FUNC(cfn) == FUNC_RGB_LED) {
      lua_pushtablenstring(L, "name", cfn->play.name);
    }
    else {
      lua_pushtableinteger(L, "value", luaCfnValueIsSource(cfn)
                                           ? (int32_t)CFN_PARAM_SRC(cfn).toUint32()
                                           : CFN_PARAM(cfn));
      lua_pushtableinteger(L, "mode", cfn->all.mode);
      lua_pushtableinteger(L, "param", cfn->all.param);
    }
    lua_pushtableinteger(L, "active", CFN_ACTIVE(cfn));
    lua_pushtableinteger(L, "repetition", cfn->repeat);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setCustomFunction(function, value)

Set Custom Function parameters

@param function (unsigned number) custom function number (use 0 for CF1)

@param value (table) custom function parameters, see model.getCustomFunction() for table format

@notice If a parameter is missing from the value, then
that parameter remains unchanged.

@status current Introduced in 2.0.0, TODO rename function
*/
static int luaModelSetCustomFunction(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_SPECIAL_FUNCTIONS) {
    CustomFunctionData * cfn = &g_model.customFn[idx];
    memclear(cfn, sizeof(CustomFunctionData));
    int32_t value = 0;  // its type depends on func and mode, which may come later
    bool hasValue = false;
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "switch")) {
        CFN_SWITCH(cfn) = SwitchRef::fromUint32(luaL_checkinteger(L, -1));
      }
      else if (!strcmp(key, "func")) {
        CFN_FUNC(cfn) = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "name")) {
        const char * name = luaL_checkstring(L, -1);
        strncpy(cfn->play.name, name, sizeof(cfn->play.name));
      }
      else if (!strcmp(key, "value")) {
        value = luaL_checkinteger(L, -1);
        hasValue = true;
      }
      else if (!strcmp(key, "mode")) {
        cfn->all.mode = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "param")) {
        cfn->all.param = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "active")) {
        CFN_ACTIVE(cfn) = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "repetition")) {
        cfn->repeat = luaL_checkinteger(L, -1);
      }
    }
    if (hasValue) {
      if (luaCfnValueIsSource(cfn))
        CFN_PARAM_SRC(cfn) = SourceRef::fromUint32((uint32_t)value);
      else
        CFN_PARAM(cfn) = value;
    }
    storageDirty(EE_MODEL);
  }

  return 0;
}

/*luadoc
@function model.getOutput(index)

Get servo parameters

@param index (unsigned number) output number (use 0 for CH1)

@retval nil requested output does not exist

@retval table output parameters:
 * `name` (string) name
 * `min` (number) Minimum % * 10, or source (>= 2048 or <= -2048)
 * `max` (number) Maximum % * 10, or source (>= 2048 or <= -2048)
 * `offset` (number) Subtrim * 10, or source (>= 2048 or <= -2048)
 * `ppmCenter` (number) offset from PPM Center. 0 = 1500
 * `symetrical` (number) linear Subtrim 0 = Off, 1 = On
 * `revert` (number) irection 0 = ­­­---, 1 = INV
 * `curve`
   * (number) Curve number (0 for Curve1)
   * or `nil` if no curve set

@status current Introduced in 2.0.0
*/
static int luaModelGetOutput(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_OUTPUT_CHANNELS) {
    LimitData * limit = limitAddress(idx);
    lua_newtable(L);
    lua_pushtablenstring(L, "name", limit->name);
    lua_pushtableinteger(L, "min", limitToLuaInt(limit->min, -1000));
    lua_pushtableinteger(L, "max", limitToLuaInt(limit->max, 1000));
    lua_pushtableinteger(L, "offset", limitToLuaInt(limit->offset, 0));
    lua_pushtableinteger(L, "ppmCenter", limit->ppmCenter);
    lua_pushtableinteger(L, "symetrical", limit->symetrical);
    lua_pushtableinteger(L, "revert", limit->revert);
    if (limit->curve)
      lua_pushtableinteger(L, "curve", limit->curve-1);
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setOutput(index, value)

Set servo parameters

@param index (unsigned number) channel number (use 0 for CH1)

@param value (table) servo parameters, see model.getOutput() for table format

@notice If a parameter is missing from the value, then
that parameter remains unchanged.

@status current Introduced in 2.0.0
*/
static int luaModelSetOutput(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_OUTPUT_CHANNELS) {
    LimitData * limit = limitAddress(idx);
    memclear(limit, sizeof(LimitData));
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "name")) {
        const char * name = luaL_checkstring(L, -1);
        strncpy(limit->name, name, sizeof(limit->name));
      }
      else if (!strcmp(key, "min")) {
        limit->min = luaIntToLimit(luaL_checkinteger(L, -1), -1000);
      }
      else if (!strcmp(key, "max")) {
        limit->max = luaIntToLimit(luaL_checkinteger(L, -1), 1000);
      }
      else if (!strcmp(key, "offset")) {
        limit->offset = luaIntToLimit(luaL_checkinteger(L, -1), 0);
      }
      else if (!strcmp(key, "ppmCenter")) {
        limit->ppmCenter = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "symetrical")) {
        limit->symetrical = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "revert")) {
        limit->revert = luaL_checkinteger(L, -1);
      }
      else if (!strcmp(key, "curve")) {
        limit->curve = luaL_checkinteger(L, -1) + 1;
      }
    }
    storageDirty(EE_MODEL);
  }

  return 0;
}

#if defined(GVARS)
/*luadoc
@function model.getGlobalVariable(index, flight_mode)

Return current global variable value

@notice a simple warning or notice

@param index  zero based global variable index, use 0 for GV1, 8 for GV9

@param flight_mode  Flight mode number (0 = FM0, 8 = FM8)

@retval nil   requested global variable does not exist

@retval number current value of global variable

Example:

```lua
  -- get GV3 (index = 2) from Flight mode 0 (FM0)
  val = model.getGlobalVariable(2, 0)
```
*/
static int luaModelGetGlobalVariable(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  unsigned int phase = luaL_checkinteger(L, 2);
  if (phase < MAX_FLIGHT_MODES && idx < MAX_GVARS)
    lua_pushinteger(L, getGVarValue(idx, phase));
  else
    lua_pushnil(L);
  return 1;
}

/*luadoc
@function model.setGlobalVariable(index, flight_mode, value)

Sets current global variable value. See also model.getGlobalVariable()

@param index  zero based global variable index, use 0 for GV1, 8 for GV9

@param flight_mode  Flight mode number (0 = FM0, 8 = FM8)

@param value  new value for global variable. Permitted range is
from -1024 to 1024.

@notice Global variable can only store integer values,
any floating point value is converted into integer value
by truncating everything behind a floating point.
*/
static int luaModelSetGlobalVariable(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  unsigned int phase = luaL_checkinteger(L, 2);
  int value = luaL_checkinteger(L, 3);
  if (phase < MAX_FLIGHT_MODES && idx < MAX_GVARS && value >= -GVAR_MAX && value <= GVAR_MAX) {
    SET_GVAR(idx, value, phase);
    storageDirty(EE_MODEL);
  }
  return 0;
}

/*luadoc
@function model.getGlobalVariableDetails(index)

Returns details about a Global Variable, but not values

@param index (number) zero based global variable index, use 0 for GV1, 8 for GV9

@retval table details of the global variable:
 * `name` (string) global variable name
 * `min` (number) minimum value
 * `max` (number) maximum value
 * `prec` (number) precision
 * `unit` (number) unit
 * `popup` (boolean) show popup - if exists

@status current Introduced in 2.11.0
*/
static int luaModelGetGlobalVariableDetails(lua_State *L)
{
  unsigned int idx = luaL_checkunsigned(L, 1);
  if (idx < MAX_GVARS) {
    lua_newtable(L);
    lua_pushtablenstring(L, "name", g_model.gvars[idx].name);
    lua_pushtableinteger(L, "min", GVAR_MIN + g_model.gvars[idx].min);
    lua_pushtableinteger(L, "max", GVAR_MAX - g_model.gvars[idx].max);
    lua_pushtableinteger(L, "prec", g_model.gvars[idx].prec);
    lua_pushtableinteger(L, "unit", g_model.gvars[idx].unit);
    lua_pushtableboolean(L, "popup", g_model.gvars[idx].popup);
  }
  else
    lua_pushnil(L);
  return 1;
}

/*luadoc
@function model.setGlobalVariableDetails(index, params)

Sets details about a Global Variable, but not values

@param index (number) zero based global variable index, use 0 for GV1, 8 for GV9

@param params (table) see model.getGlobalVariableDetails(index) return format for table format

@retval none

@status current Introduced in 2.11.0
*/
static int luaModelSetGlobalVariableDetails(lua_State *L)
{
  unsigned int idx = luaL_checkunsigned(L, 1);
  if (idx < MAX_GVARS) {
    luaL_checktype(L, -1, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
      luaL_checktype(L, -2, LUA_TSTRING); // key is string
      const char * key = luaL_checkstring(L, -2);
      if (!strcmp(key, "name")) {
        const char * name = luaL_checkstring(L, -1);
        strncpy(g_model.gvars[idx].name, name, sizeof(g_model.gvars[idx].name));
      }
      if (!strcmp(key, "min")) {
        g_model.gvars[idx].min = luaL_checkinteger(L, -1) - GVAR_MIN;
      }
      if (!strcmp(key, "max")) {
        g_model.gvars[idx].max = GVAR_MAX - luaL_checkinteger(L, -1);
      }
      if (!strcmp(key, "unit")) {
        g_model.gvars[idx].unit = luaL_checkinteger(L, -1);
      }
      if (!strcmp(key, "prec")) {
        g_model.gvars[idx].prec = luaL_checkinteger(L, -1);
      }
      if (!strcmp(key, "popup")) {
        g_model.gvars[idx].popup = lua_toboolean(L, -1);
      }
    }
    storageDirty(EE_MODEL);
  }
  return 0;
}
#endif

/*luadoc
@function model.getSensor(sensor)

Get Telemetry Sensor parameters

@param sensor (unsigned number) sensor number (use 0 for sensor 1)

@retval nil requested sensor does not exist

@retval table with sensor data:
 * `type` (number) 0 = custom, 1 = calculated
 * `name` (string) Name
 * `unit` (number) See list of units in the appendix of the OpenTX Lua Reference Guide
 * `prec` (number) Number of decimals
 * `id`   (number) Only custom sensors
 * `subId` (number) Only custom sensors
 * `instance` (number) Only custom sensors
 * `formula` (number) Only calculated sensors. 0 = Add etc. see list of formula choices in Companion popup

@status current Introduced in 2.3.0
*/
static int luaModelGetSensor(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_TELEMETRY_SENSORS) {
    TelemetrySensor & sensor = g_model.telemetrySensors[idx];
    lua_newtable(L);
    lua_pushtableinteger(L, "type", sensor.type);
    lua_pushtablenstring(L, "name", sensor.label);
    lua_pushtableinteger(L, "unit", sensor.unit);
    lua_pushtableinteger(L, "prec", sensor.prec);
    if (sensor.type == TELEM_TYPE_CUSTOM) {
      lua_pushtableinteger(L, "id", sensor.id);
      lua_pushtableinteger(L, "subId", sensor.subId);
      lua_pushtableinteger(L, "instance", sensor.instance);
    }
    else {
      lua_pushtableinteger(L, "formula", sensor.formula);
    }
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.setSensor(sensor, value)

Set Telemetry Sensor parameters: edit a custom sensor, or create one in an
empty sensor slot (its `name` empty in model.getSensor()), whether "Discover
new sensors" is on or not. Tools use it to set up sensors whose identity the
telemetry protocol can't give, e.g. Futaba S.BUS2 slots.

@param sensor (unsigned number) sensor number (use 0 for sensor 1)

@param value (table) sensor parameters:
 * `name` (string) Name (up to 4 characters; a new sensor without one is
   named after its `id`)
 * `unit` (number) See list of units in the appendix of the OpenTX Lua
   Reference Guide
 * `prec` (number) Number of decimals, 0 to 2
 * `id` (number), `subId` (number), `instance` (number) Identity, as the
   telemetry protocol reports it

@retval boolean true if the sensor was set, false if not (sensor number out
of range, or a calculated sensor)

@notice If a parameter is missing from the value, then that parameter remains
unchanged. The sensor's last value is cleared.

@status current Introduced in 3.0.0
*/
static int luaModelSetSensor(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  luaL_checktype(L, 2, LUA_TTABLE);
  if (idx >= MAX_TELEMETRY_SENSORS) {
    lua_pushboolean(L, false);
    return 1;
  }

  TelemetrySensor & sensor = g_model.telemetrySensors[idx];
  bool isNew = !sensor.isAvailable();
  if (!isNew && sensor.type != TELEM_TYPE_CUSTOM) {
    lua_pushboolean(L, false);
    return 1;
  }

  TelemetrySensor value = sensor;
  if (isNew) {
    memclear(&value, sizeof(value));
    value.type = TELEM_TYPE_CUSTOM;
  }
  for (lua_pushnil(L); lua_next(L, 2); lua_pop(L, 1)) {
    luaL_checktype(L, -2, LUA_TSTRING); // key is string
    const char * key = luaL_checkstring(L, -2);
    if (!strcmp(key, "name")) {
      const char * name = luaL_checkstring(L, -1);
      memclear(value.label, TELEM_LABEL_LEN);
      strncpy(value.label, name, TELEM_LABEL_LEN);
    }
    else if (!strcmp(key, "unit")) {
      value.unit = limit<int>(0, luaL_checkinteger(L, -1), UNIT_MAX);
    }
    else if (!strcmp(key, "prec")) {
      value.prec = limit<int>(0, luaL_checkinteger(L, -1), 2);
    }
    else if (!strcmp(key, "id")) {
      value.id = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "subId")) {
      value.subId = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "instance")) {
      value.instance = luaL_checkinteger(L, -1);
    }
  }

  // A sensor needs a name (an empty one frees its slot): a new one without
  // is named after its ID (as a discovered one), an existing one keeps its
  if (!ZLEN(value.label)) {
    if (isNew) {
      TelemetrySensor named;
      named.init(value.id);
      memcpy(value.label, named.label, TELEM_LABEL_LEN);
    }
    else {
      memcpy(value.label, sensor.label, TELEM_LABEL_LEN);
    }
  }
  if (isNew) value.logs = true;  // as a discovered one

  sensor = value;
  telemetryItems[idx].clear();
  storageDirty(EE_MODEL);
  lua_pushboolean(L, true);
  return 1;
}

/*luadoc
@function model.deleteSensor(sensor)

Delete a Telemetry Sensor, as on the model's telemetry page

@param sensor (unsigned number) sensor number (use 0 for sensor 1)

@status current Introduced in 3.0.0
*/
static int luaModelDeleteSensor(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_TELEMETRY_SENSORS) {
    delTelemetryIndex(idx);
  }
  return 0;
}

/*luadoc
@function model.resetSensor(sensor)

Reset Telemetry Sensor parameters

@param sensor (unsigned number) sensor number (use 0 for sensor 1)

@retval nil

@status current Introduced in 2.3.11
*/
static int luaModelResetSensor(lua_State *L)
{
  unsigned int idx = luaL_checkinteger(L, 1);
  if (idx < MAX_TELEMETRY_SENSORS) {
    telemetryItems[idx].clear();
  }

  lua_pushnil(L);
  return 1;
}

#if defined(HELI)
/*luadoc
@function model.getSwashRing()

Get heli swash parameters

@retval table with heli swash parameters:
* `type` (number) 0=---, 1=120, 2=120X, 3=140, 4=90
* `value` (number) swash ring value (normally 0)
* `collectiveSource` (number) source index
* `aileronSource` (number) source index
* `elevatorSource` (number) source index
* `collectiveWeight`(value) -100 to 100
* `aileronWeight` (value) -100 to 100
* `elevatorWeight` (value) -100 to 100

 @status current Introduced in 2.8.0
*/
static int luaModelGetSwashRing(lua_State *L)
{
  lua_newtable(L);
  lua_pushtableinteger(L, "type", g_model.swashR.type);
  lua_pushtableinteger(L, "value", g_model.swashR.value);
  lua_pushtableinteger(L, "collectiveSource", g_model.swashR.collectiveSource.toUint32());
  lua_pushtableinteger(L, "aileronSource", g_model.swashR.aileronSource.toUint32());
  lua_pushtableinteger(L, "elevatorSource", g_model.swashR.elevatorSource.toUint32());
  lua_pushtableinteger(L, "collectiveWeight", g_model.swashR.collectiveWeight);
  lua_pushtableinteger(L, "aileronWeight", g_model.swashR.aileronWeight);
  lua_pushtableinteger(L, "elevatorWeight", g_model.swashR.elevatorWeight);

  return 1;
}

/*luadoc
@function model.setSwashRing(params)

Set heli swash parameters

@param value (table) swash ring parameters, see model.getSwashRing() for table format

@notice If a parameter is missing, then that parameter remains unchanged.

@status current Introduced in 2.8.0
*/
static int luaModelSetSwashRing(lua_State *L)
{
  luaL_checktype(L, -1, LUA_TTABLE);
  for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
    luaL_checktype(L, -2, LUA_TSTRING); // key is string
    const char * key = luaL_checkstring(L, -2);
    if (!strcmp(key, "type")) {
      g_model.swashR.type = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "value")) {
      g_model.swashR.value = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "collectiveSource")) {
      g_model.swashR.collectiveSource = SourceRef::fromUint32(luaL_checkinteger(L, -1));
    }
    else if (!strcmp(key, "aileronSource")) {
      g_model.swashR.aileronSource = SourceRef::fromUint32(luaL_checkinteger(L, -1));
    }
    else if (!strcmp(key, "elevatorSource")) {
      g_model.swashR.elevatorSource = SourceRef::fromUint32(luaL_checkinteger(L, -1));
    }
    else if (!strcmp(key, "collectiveWeight")) {
      g_model.swashR.collectiveWeight = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "aileronWeight")) {
      g_model.swashR.aileronWeight = luaL_checkinteger(L, -1);
    }
    else if (!strcmp(key, "elevatorWeight")) {
      g_model.swashR.elevatorWeight = luaL_checkinteger(L, -1);
    }
  }

  storageDirty(EE_MODEL);
  return 0;
}
#endif // HELI

static std::string getUDKey(lua_State *L)
{
  // generate user data key from supplied 'app' and 'key' values
  // UD key = "app|key"

  const char* a = luaL_checkstring(L, 1);
  const char* k = luaL_checkstring(L, 2);

  // App name and key are mandatory, and app name cannot contain '|'
  // (used internally as the app/key separator)
  if (a[0] == 0 || k[0] == 0 || strchr(a, '|') != nullptr) {
    return "";
  }

  std::string s(a);
  s += "|";
  s += k;

  return s;
}

/*luadoc
@function model.getUserData(app, key)

Get User Data value for given app + key

@param app (string) name of Lua app / widget / script. App name cannot contain the '|' character.

@param key (string) name of User Data entry

@retval nil no User Data value defined

@retval User Data value (string or number)

@status current Introduced in 3.0.0
*/
static int luaGetUserData(lua_State *L)
{
  std::string s = getUDKey(L);

  auto ud = g_model.getUserData(s.c_str());
  if (ud) {
    if (ud->type == UD_INT) {
      lua_pushinteger(L, strtol(ud->value.c_str(), nullptr, 10));
    } else if (ud->type == UD_FLOAT) {
      lua_pushnumber(L, strtof(ud->value.c_str(), nullptr));
    } else {
      lua_pushlstring(L, ud->value.data(), ud->value.size());
    }
  }
  else {
    lua_pushnil(L);
  }
  return 1;
}

/*luadoc
@function model.getAllUserData([app])

Get a table of all User Data entries

@param app (string) (optional) name of Lua app / widget / script. App name cannot contain the '|' character.

@retval table of all User Data entries for the named app. If the app name is not supplied returns all entries.

@status current Introduced in 3.0.0
*/
static int luaGetAllUserData(lua_State *L)
{
  // Increases stack by pushing an empty table so lua_gettop(L) checks below must check for >= 2 (not 1).
  lua_newtable(L);

  if (g_model.getUserDataCount() == 0) return 1;
  if (lua_gettop(L) >= 2 && lua_type(L, 1) != LUA_TSTRING) return 1;

  bool matchApp = false;
  std::string s;
  if (lua_gettop(L) >= 2) {
    s = luaL_checkstring(L, 1);
    // App name cannot contain '|' - no entry can match, since no app
    // name stored via setUserData()/getUDKey() ever contains one either.
    if (s.find('|') != std::string::npos) return 1;
    s += "|";
    matchApp = true;
  }

  for (int i = 0; i < g_model.getUserDataCount(); i += 1) {
    auto ud = g_model.getUserData(i);
    if (ud && !ud->key.empty()) {
      std::string k = ud->key;
      if (matchApp) {
        if (k.rfind(s, 0) != 0)
          continue;
        k = k.substr(s.size(), k.size()-s.size());
      }
      if (ud->type == UD_INT) {
        lua_pushtableinteger(L, k.c_str(), strtol(ud->value.c_str(), nullptr, 10));
      } else if (ud->type == UD_FLOAT) {
        lua_pushtablenumber(L, k.c_str(), strtof(ud->value.c_str(), nullptr));
      } else {
        // lua_pushtablestring() would truncate an embedded NUL byte.
        lua_pushstring(L, k.c_str());
        lua_pushlstring(L, ud->value.data(), ud->value.size());
        lua_settable(L, -3);
      }
    }
  }

  return 1;
}

/*luadoc
@function model.setUserData(app, key, value)

Update User Data string for given app and key with new value.
A new User Data entry will be created if the app + key is not found.

@param app (string) name of Lua app / widget / script. App name cannot contain the '|' character.
App and key names are stored as NUL-terminated C strings, so any embedded
'\0' character - and everything after it - will be silently truncated.
String values may contain embedded '\0' characters, except when the value
is both longer than 255 bytes and contains one - such a value is
truncated at the first '\0'.

@param key (string) name of User Data entry

@param value (string or number) value to save to User Data entry

@retval boolean - true if user data was saved, false if save failed

@status current Introduced in 3.0.0
*/
static int luaSetUserData(lua_State *L)
{
  if (lua_type(L, 3) != LUA_TSTRING && !lua_isnumber(L, 3)) {
    // Fallback to trigger the standard Lua type error before allocating std::string
    luaL_checkstring(L, 3);
    return 0;
  }

  std::string s = getUDKey(L);

  // App name and key are mandatory
  if (s.empty()) {
    lua_pushboolean(L, false);
    return 1;
  }

  if (lua_type(L, 3) == LUA_TSTRING) {
    size_t len;
    const char* v = lua_tolstring(L, 3, &len);
    lua_pushboolean(L, g_model.setUserData(s.c_str(), v, len));
  } else if (lua_isinteger(L, 3)) {
    int32_t n = luaL_checkinteger(L, 3);
    lua_pushboolean(L, g_model.setUserData(s.c_str(), n));
  } else {
    float f = luaL_checknumber(L, 3);
    lua_pushboolean(L, g_model.setUserData(s.c_str(), f));
  }
  return 1;
}

/*luadoc
@function model.deleteUserData(app, key)

Delete User Data entry for given app + key

@param app (string) name of Lua app / widget / script. App name cannot contain the '|' character.

@param key (string) name of User Data entry

@retval none

@status current Introduced in 3.0.0
*/
static int luaDeleteUserData(lua_State *L)
{
  std::string s = getUDKey(L);
  if (!s.empty())
    g_model.deleteUserData(s.c_str());
  return 0;
}

extern "C" {
LROT_BEGIN(modellib, NULL, 0)
  LROT_FUNCENTRY( getInfo, luaModelGetInfo )
  LROT_FUNCENTRY( setInfo, luaModelSetInfo )
  LROT_FUNCENTRY( getModule, luaModelGetModule )
  LROT_FUNCENTRY( setModule, luaModelSetModule )
  LROT_FUNCENTRY( getTimer, luaModelGetTimer )
  LROT_FUNCENTRY( setTimer, luaModelSetTimer )
  LROT_FUNCENTRY( resetTimer, luaModelResetTimer )
  LROT_FUNCENTRY( deleteFlightModes, luaModelDeleteFlightModes )
  LROT_FUNCENTRY( getFlightMode, luaModelGetFlightMode )
  LROT_FUNCENTRY( setFlightMode, luaModelSetFlightMode )
  LROT_FUNCENTRY( getInputsCount, luaModelGetInputsCount )
  LROT_FUNCENTRY( getInput, luaModelGetInput )
  LROT_FUNCENTRY( insertInput, luaModelInsertInput )
  LROT_FUNCENTRY( deleteInput, luaModelDeleteInput )
  LROT_FUNCENTRY( deleteInputs, luaModelDeleteInputs )
  LROT_FUNCENTRY( defaultInputs, luaModelDefaultInputs )
  LROT_FUNCENTRY( getMixesCount, luaModelGetMixesCount )
  LROT_FUNCENTRY( getMix, luaModelGetMix )
  LROT_FUNCENTRY( insertMix, luaModelInsertMix )
  LROT_FUNCENTRY( deleteMix, luaModelDeleteMix )
  LROT_FUNCENTRY( deleteMixes, luaModelDeleteMixes )
  LROT_FUNCENTRY( getSwitchWarning, luaModelGetSwitchWarning )
  LROT_FUNCENTRY( setSwitchWarning, luaModelSetSwitchWarning )
  LROT_FUNCENTRY( getLogicalSwitch, luaModelGetLogicalSwitch )
  LROT_FUNCENTRY( setLogicalSwitch, luaModelSetLogicalSwitch )
  LROT_FUNCENTRY( getCustomFunction, luaModelGetCustomFunction )
  LROT_FUNCENTRY( setCustomFunction, luaModelSetCustomFunction )
  LROT_FUNCENTRY( getCurve, luaModelGetCurve )
  LROT_FUNCENTRY( setCurve, luaModelSetCurve )
  LROT_FUNCENTRY( getOutput, luaModelGetOutput )
  LROT_FUNCENTRY( setOutput, luaModelSetOutput )
#if defined (GVARS)
  LROT_FUNCENTRY( getGlobalVariable, luaModelGetGlobalVariable )
  LROT_FUNCENTRY( setGlobalVariable, luaModelSetGlobalVariable )
  LROT_FUNCENTRY( getGlobalVariableDetails, luaModelGetGlobalVariableDetails )
  LROT_FUNCENTRY( setGlobalVariableDetails, luaModelSetGlobalVariableDetails )
#endif
  LROT_FUNCENTRY( getSensor, luaModelGetSensor )
  LROT_FUNCENTRY( setSensor, luaModelSetSensor )
  LROT_FUNCENTRY( deleteSensor, luaModelDeleteSensor )
  LROT_FUNCENTRY( resetSensor, luaModelResetSensor )
#if defined(HELI)
  LROT_FUNCENTRY( getSwashRing, luaModelGetSwashRing )
  LROT_FUNCENTRY( setSwashRing, luaModelSetSwashRing )
#endif
  LROT_FUNCENTRY( getUserData, luaGetUserData )
  LROT_FUNCENTRY( getAllUserData, luaGetAllUserData )
  LROT_FUNCENTRY( setUserData, luaSetUserData )
  LROT_FUNCENTRY( deleteUserData, luaDeleteUserData )
LROT_END(modellib, NULL, 0)
}
