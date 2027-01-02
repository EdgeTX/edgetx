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

#include "edgetx.h"
#include "edgetx_constants.h"
#include "yaml_bits.h"
#include "yaml_node.h"
#include "yaml_tree_walker.h"

#include "pulses/multi.h"
#include "switches.h"
#include "analogs.h"
#include "stamp.h"

#include "hal/switch_driver.h"
#include "hal/adc_driver.h"
#include "hal/audio_driver.h"

#if defined(VOICE_CONTROL_SENSOR)
#include "drivers/CI1302_voice_integration.h"
#endif

#if defined(COLORLCD)
#include "radio_tools.h"
#endif

//
// WARNING:
// ========
//
//  If any of these static_assert() fails, you need to check that
//  the functions below are still applicable.
//
//  Please note that the sizes used here are those from the v220 format
//  (see storage/conversions/yaml/datastructs_220.h)
//
static inline void check_yaml_funcs()
{
  static_assert(offsetof(ModuleData, ppm) == 4,"");
  check_size<ModuleData, 29>();
#if defined(STM32H7) || defined(STM32H7RS) || defined(STM32H5)
  static_assert(MAX_GVARS == 15,"");
#else
  static_assert(MAX_GVARS == 9,"");
#endif
}

static bool w_semver(void* user, uint8_t* data, uint32_t bitoffs,
                    yaml_writer_func wf, void* opaque)
{
  return wf(opaque, VERSION, sizeof(VERSION)-1);
}

static bool w_board(void* user, uint8_t* data, uint32_t bitoffs,
                    yaml_writer_func wf, void* opaque)
{
  return wf(opaque, FLAVOUR, sizeof(FLAVOUR)-1);
}

// Calculated sensor source: sensor as signed number, GVar as GVn / -GVn
static uint32_t r_calcSource(const YamlNode* node, const char* val,
                             uint8_t val_len)
{
  bool neg = (val_len > 0 && val[0] == '-');
  const char* p = val + (neg ? 1 : 0);
  uint8_t len = val_len - (neg ? 1 : 0);

  if (len > 2 && p[0] == 'G' && p[1] == 'V') {
    for (uint8_t i = 2; i < len; i++) {
      if (p[i] < '0' || p[i] > '9') return 0;
    }
    int32_t n = yaml_str2uint(p + 2, len - 2);
    if (n < 1 || n > MAX_GVARS) return 0;
    return (uint32_t)calcSourceFromGVar(n - 1, neg);
  }

  int32_t v = yaml_str2int(val, val_len);
  if (v < -MAX_TELEMETRY_SENSORS || v > MAX_TELEMETRY_SENSORS) return 0;
  return (uint32_t)v;
}

static bool w_calcSource(const YamlNode* node, uint32_t val,
                         yaml_writer_func wf, void* opaque)
{
  int8_t source = (int8_t)yaml_to_signed(val, node->size);

  if (calcSourceIsGVar(source)) {
    char s[8] = "";
    int ofst = 0;
    if (source < 0) {
      s[0] = '-';
      ofst = 1;
    }
    strAppendStringWithIndex(s + ofst, "GV", calcSourceGVarIndex(source) + 1);
    return wf(opaque, s, strlen(s));
  }

  char* s = yaml_signed2str(source);
  return wf(opaque, s, strlen(s));
}

static int _legacy_input_idx(const char* val, uint8_t val_len)
{
  for (uint8_t i = 0; i < DIM(_legacy_inputs); i++){
    if (!strncmp(_legacy_inputs[i].legacy, val, val_len))
      return i;
  }

  return -1;
}

static SourceRef _legacy_mix_src(const char* val, uint8_t val_len)
{
  auto idx = _legacy_input_idx(val, val_len);
  if (idx >= 0)
    return _legacy_inputs[idx].ref;

  return {};
}

// Sources without a number in their name
static const struct {
  const char* name;
  uint8_t type;
  uint8_t index;
} sourceEnumTable[] = {
  { "NONE",           SOURCE_TYPE_NONE,     0 },
  { "MIN",            SOURCE_TYPE_CONSTANT, CONSTANT_MIN },
  { "MAX",            SOURCE_TYPE_CONSTANT, CONSTANT_MAX },
  { "TX_VOLTAGE",     SOURCE_TYPE_RADIO,    RADIO_VOLTAGE },
  { "TX_TIME",        SOURCE_TYPE_RADIO,    RADIO_TIME },
  { "TX_GPS",         SOURCE_TYPE_RADIO,    RADIO_GPS },
  { "LIGHT",          SOURCE_TYPE_ONBOARD,  ONBOARD_LIGHT },
  { "TILT_X",         SOURCE_TYPE_MOTION,   MOTION_TILT_X },
  { "TILT_Y",         SOURCE_TYPE_MOTION,   MOTION_TILT_Y },
  { "G_FORCE",        SOURCE_TYPE_MOTION,   MOTION_G_FORCE },
  { "SPACEMOUSE_A",   SOURCE_TYPE_MOTION,   MOTION_SPACEMOUSE_A },
  { "SPACEMOUSE_B",   SOURCE_TYPE_MOTION,   MOTION_SPACEMOUSE_B },
  { "SPACEMOUSE_C",   SOURCE_TYPE_MOTION,   MOTION_SPACEMOUSE_C },
  { "SPACEMOUSE_D",   SOURCE_TYPE_MOTION,   MOTION_SPACEMOUSE_D },
  { "SPACEMOUSE_E",   SOURCE_TYPE_MOTION,   MOTION_SPACEMOUSE_E },
  { "SPACEMOUSE_F",   SOURCE_TYPE_MOTION,   MOTION_SPACEMOUSE_F },
  { "TX_BAT_CURRENT", SOURCE_TYPE_RADIO,    RADIO_CURRENT },
  { "TX_BAT_POWER",   SOURCE_TYPE_RADIO,    RADIO_POWER },
  { "VGR",            SOURCE_TYPE_ONBOARD,  ONBOARD_VOICE_VGR },
  { "VFL",            SOURCE_TYPE_ONBOARD,  ONBOARD_VOICE_VFL },
};

static const char* sourceEnumName(const SourceRef& ref)
{
  for (const auto& e : sourceEnumTable) {
    if (e.type == ref.type && e.index == ref.index) return e.name;
  }
  return nullptr;
}

// Find next ',' separator, return length up to; but not inclding separator.
uint8_t find_sep(const char* val, uint8_t val_len)
{
  // find ","
  const char* sep = (const char *)memchr(val, ',', val_len);
  if (sep) {
    // Special case - check for '(x,y)' in string. If found skip past closing bracket
    const char* bkt = (const char *)memchr(val, '(', val_len);
    if (bkt && bkt < sep) {
      // Found '(' before ','
      bkt = (const char *)memchr(val, ')', val_len);
      if (bkt && bkt > sep) {
        // Found ')' after ','
        sep = (const char *)memchr(bkt, ',', val_len-(bkt-val));
      }
    }
  }
  // Return length up to ',' (or full length if not found)
  return sep ? sep - val : val_len;
}

// sources: parse/output
//  - lua(script#,n): LUA mix outputs
//  - ls(n): logical switches
//  - tr(n): trainer input
//  - ch(n): channels
//  - gv(n): gvars
//  - tele(n): telemetry
//
static SourceRef yaml_parse_source(const char* val, uint8_t val_len)
{
    if (val_len > 0 && val[0] == '!') {
        SourceRef ref = yaml_parse_source(val + 1, val_len - 1);
        if (!ref.isNone()) ref.flags ^= SOURCE_FLAG_INVERTED;
        return ref;
    }

    // TODO: parse switch name as well
    if (val_len > 0 && val[0] == 'I') {
        return SourceRef_(SOURCE_TYPE_INPUT, yaml_str2uint(val+1, val_len-1));
    } else if (val_len > 4 &&
               val[0] == 'l' &&
               val[1] == 'u' &&
               val[2] == 'a' &&
               val[3] == '(') {

      // parse int and ignore ','
      val += 4; val_len -= 4;
      uint8_t script = yaml_str2uint_ref(val, val_len);

      if (!val_len) return {};
      val++; val_len--;
      
      // parse int and ignore closing ')'
      return SourceRef_(SOURCE_TYPE_LUA, yaml_str2uint(val, val_len) +
                                         script * MAX_SCRIPT_OUTPUTS);

    } else if (val_len > 3 &&
               val[0] == 'l' &&
               val[1] == 's' &&
               val[2] == '(') {

      val += 3; val_len -= 3;
      // parse int and ignore closing ')'
      return SourceRef_(SOURCE_TYPE_LOGICAL_SWITCH, yaml_str2uint(val, val_len) - 1);

    } else if (val_len > 3 &&
               val[0] == 't' &&
               val[1] == 'r' &&
               val[2] == '(') {

      val += 3; val_len -= 3;
      // parse int and ignore closing ')'
      return SourceRef_(SOURCE_TYPE_TRAINER, yaml_str2uint(val, val_len));
      
    } else if (val_len > 3 &&
               val[0] == 'c' &&
               val[1] == 'h' &&
               val[2] == '(') {

      val += 3; val_len -= 3;
      // parse int and ignore closing ')'
      return SourceRef_(SOURCE_TYPE_CHANNEL, yaml_str2uint(val, val_len));
      
    } else if (val_len > 3 &&
               val[0] == 'g' &&
               val[1] == 'v' &&
               val[2] == '(') {

      val += 3; val_len -= 3;
      // parse int and ignore closing ')'
      return SourceRef_(SOURCE_TYPE_GVAR, yaml_str2uint(val, val_len));
#if defined(FUNCTION_SWITCHES)
    } else if (val_len > 2 &&
               val[0] == 'G' &&
               val[1] == 'R' &&
               val[2] >= '1' &&
               val[2] <= '0' + NUM_FUNCTIONS_GROUPS) {

      return SourceRef_(SOURCE_TYPE_CUSTOM_SWITCH_GROUP, val[2] - '1');
#endif
    } else if (val_len > 5 &&
               val[0] == 't' &&
               val[1] == 'e' &&
               val[2] == 'l' &&
               val[3] == 'e' &&
               val[4] == '(') {

      val += 5; val_len -= 5;

      // parse sign
      uint8_t modifier = TELEM_VALUE;
      if (*val == '-') {
        modifier = TELEM_MIN;
        val++; val_len--;
      } else if (*val == '+') {
        modifier = TELEM_MAX;
        val++; val_len--;
      }

      // parse int and ignore closing ')'
      return TelemetryRef_(yaml_str2uint(val, val_len), modifier);

    } else if (val_len > 3 &&
               val[0] == 'C' &&
               val[1] == 'Y' &&
               val[2] == 'C' &&
               val[3] >= '1' &&
               val[3] <= '3') {

      return SourceRef_(SOURCE_TYPE_HELI, val[3] - '1');

    } else if (val_len > 3 &&
               val[0] == 'T' &&
               val[1] == 'm' &&
               val[2] == 'r' &&
               val[3] >= '1' &&
               val[3] <= ('0' + MAX_TIMERS)) {

      return SourceRef_(SOURCE_TYPE_TIMER, val[3] - '1');

    } else if (val_len > 5 &&    // Old form, removed in 2.10
               val[0] == 'T' &&
               val[1] == 'I' &&
               val[2] == 'M' &&
               val[3] == 'E' &&
               val[4] == 'R' &&
               val[5] >= '1' &&
               val[5] <= ('0' + MAX_TIMERS)) {

      return SourceRef_(SOURCE_TYPE_TIMER, val[5] - '1');

    } else if (val_len > 1 &&
               val[0] == 'T' &&
               val[1] >= '1' &&
               val[1] <= ('0' + MAX_TRIMS)) {

      return SourceRef_(SOURCE_TYPE_TRIM, val[1] - '1');
    }

    // Before the switches: VGR and VFL are also the names of switches
    for (const auto& e : sourceEnumTable) {
      if (val_len == strlen(e.name) && !strncmp(val, e.name, val_len))
        return SourceRef_(e.type, e.index);
    }

    auto idx = analogLookupCanonicalIdx(ADC_INPUT_MAIN, val, val_len);
    if (idx >= 0) return SourceRef_(SOURCE_TYPE_STICK, idx);

    idx = analogLookupCanonicalIdx(ADC_INPUT_FLEX, val, val_len);
    if (idx >= 0) return SourceRef_(SOURCE_TYPE_POT, idx);

    idx = switchLookupIdx(val, val_len);
    if (idx >= 0) return SourceRef_(SOURCE_TYPE_SWITCH, idx);
    
    auto legacy = _legacy_mix_src(val, val_len);
    if (!legacy.isNone()) return legacy;
    
    return {};
}

static constexpr char closing_parenthesis[] = ")";

bool output_source_1_param(const char* src_prefix, size_t src_len, uint32_t n,
                           yaml_writer_func wf, void* opaque)
{
  if (!wf(opaque, src_prefix, src_len)) return false;
  const char* str = yaml_unsigned2str(n);
  if (!wf(opaque, str, strlen(str))) return false;
  return true;
}

static bool yaml_write_source(const SourceRef& ref, yaml_writer_func wf, void* opaque)
{
    const char* str = nullptr;

    if (ref.isInverted() && !wf(opaque, "!", 1)) return false;

    switch (ref.type) {
      case SOURCE_TYPE_NONE:
        return wf(opaque, "NONE", 4);
      case SOURCE_TYPE_INPUT:
        if (!wf(opaque, "I", 1)) return false;
        str = yaml_unsigned2str(ref.index);
        break;
#if defined(LUA_INPUTS)
      case SOURCE_TYPE_LUA:
      {
        uint32_t script = ref.index / MAX_SCRIPT_OUTPUTS;
        if (!output_source_1_param("lua(", 4, script, wf, opaque)) return false;
        if (!wf(opaque, ",", 1)) return false;
        uint32_t output = ref.index % MAX_SCRIPT_OUTPUTS;
        str = yaml_unsigned2str(output);
        if (!wf(opaque, str, strlen(str))) return false;
        str = closing_parenthesis;
        break;
      }
#endif
      case SOURCE_TYPE_STICK:
        str = analogGetCanonicalName(ADC_INPUT_MAIN, ref.index);
        break;
      case SOURCE_TYPE_POT:
        str = analogGetCanonicalName(ADC_INPUT_FLEX, ref.index);
        break;
      case SOURCE_TYPE_HELI:
        if (!wf(opaque, "CYC", 3)) return false;
        str = yaml_unsigned2str(ref.index + 1);
        break;
      case SOURCE_TYPE_TRIM:
        if (!wf(opaque, "T", 1)) return false;
        str = yaml_unsigned2str(ref.index + 1);
        break;
      case SOURCE_TYPE_SWITCH:
        str = switchGetDefaultName(ref.index);
        break;
#if defined(FUNCTION_SWITCHES)
      case SOURCE_TYPE_CUSTOM_SWITCH_GROUP:
        str = fsSwitchGroupGetCanonicalName(ref.index);
        break;
#endif
      case SOURCE_TYPE_LOGICAL_SWITCH:
        if (!output_source_1_param("ls(", 3, ref.index + 1, wf, opaque)) return false;
        str = closing_parenthesis;
        break;
      case SOURCE_TYPE_TRAINER:
        if (!output_source_1_param("tr(", 3, ref.index, wf, opaque)) return false;
        str = closing_parenthesis;
        break;
      case SOURCE_TYPE_CHANNEL:
        if (!output_source_1_param("ch(", 3, ref.index, wf, opaque)) return false;
        str = closing_parenthesis;
        break;
      case SOURCE_TYPE_GVAR:
        if (!output_source_1_param("gv(", 3, ref.index, wf, opaque)) return false;
        str = closing_parenthesis;
        break;
      case SOURCE_TYPE_TIMER:
        if (!wf(opaque, "Tmr", 3)) return false;
        str = yaml_unsigned2str(ref.index + 1);
        break;
      case SOURCE_TYPE_TELEMETRY:
      {
        if (!wf(opaque, "tele(", 5)) return false;
        if (ref.modifier == TELEM_MIN) { if (!wf(opaque, "-", 1)) return false; }
        else if (ref.modifier == TELEM_MAX) { if (!wf(opaque, "+", 1)) return false; }
        str = yaml_unsigned2str(ref.index);
        if (!wf(opaque, str, strlen(str))) return false;
        str = closing_parenthesis;
        break;
      }
      default:
        // Singleton / fixed sources (MIN, MAX, TX_VOLTAGE, TILT_X, ...)
        str = sourceEnumName(ref);
        if (!str) str = "NONE";
        break;
    }

    if (str) return wf(opaque, str, strlen(str));
    return true;
}

// The YAML parser handles packed values as uint32_t
template <class T>
static uint32_t packRef(const T& ref)
{
  uint32_t val = 0;
  memcpy(&val, &ref, sizeof(ref));
  return val;
}

template <class T>
static T unpackRef(uint32_t val)
{
  T ref;
  memcpy(&ref, &val, sizeof(ref));
  return ref;
}

static uint32_t r_sourceRef(const YamlNode* node, const char* val, uint8_t val_len)
{
  return packRef(yaml_parse_source(val, val_len));
}

static bool w_sourceRef(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  return yaml_write_source(unpackRef<SourceRef>(val), wf, opaque);
}

static uint32_t r_sourceRefEx(const YamlNode* node, const char* val, uint8_t val_len)
{
  return r_sourceRef(node, val, val_len);
}

// Quoted, for fields that can be inverted
static bool w_sourceRefEx(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  if (!wf(opaque, "\"", 1)) return false;
  if (!w_sourceRef(node, val, wf, opaque)) return false;
  return wf(opaque, "\"", 1);
}

// Legacy 1-based "GVn" / "-GVn" form
static bool r_legacyGVarSrc(const char* val, uint8_t val_len, SourceRef& src)
{
  bool neg = val_len > 0 && val[0] == '-';
  if (neg) {
    val++;
    val_len--;
  }
  if (val_len < 3 || val[0] != 'G' || val[1] != 'V') return false;

  src = SourceRef_(SOURCE_TYPE_GVAR, yaml_str2int(val + 2, val_len - 2) - 1,
                   neg ? SOURCE_FLAG_INVERTED : SOURCE_FLAG_NONE);
  return true;
}

static bool isYamlNumber(const char* val, uint8_t val_len)
{
  if (val_len > 1 && val[0] == '-') val++;
  return val[0] >= '0' && val[0] <= '9';
}

static uint32_t r_valOrSrc(const YamlNode* node, const char* val, uint8_t val_len)
{
  ValueOrSource v = {};
  SourceRef src;

  if (isYamlNumber(val, val_len)) {
    v.setNumeric(yaml_str2int(val, val_len));
  } else if (r_legacyGVarSrc(val, val_len, src)) {
    v.setSource(src);
  } else {
    v.setSource(yaml_parse_source(val, val_len));
  }

  return packRef(v);
}

static bool w_valOrSrc(const YamlNode* node, uint32_t val, yaml_writer_func wf,
                       void* opaque)
{
  auto v = unpackRef<ValueOrSource>(val);

  if (v.isSource)
    return w_sourceRefEx(node, packRef(v.toSourceRef()), wf, opaque);

  char* s = yaml_signed2str(v.value);
  return wf(opaque, s, strlen(s));
}

static void r_rssiDisabled(void* user, uint8_t* data, uint32_t bitoffs,
                           const char* val, uint8_t val_len)
{
  data += bitoffs >> 3UL;
  data -= offsetof(ModelData, rfAlarms);
  auto md = reinterpret_cast<ModelData*>(data);
  md->disableTelemetryWarning = yaml_str2int(val, val_len);
}

static void r_rssiWarning(void* user, uint8_t* data, uint32_t bitoffs,
                          const char* val, uint8_t val_len)
{
  data += bitoffs >> 3UL;
  auto rf_alarm = reinterpret_cast<RFAlarmData*>(data);
  rf_alarm->warning = yaml_str2int(val, val_len) + 45;
}

static void r_rssiCritical(void* user, uint8_t* data, uint32_t bitoffs,
                           const char* val, uint8_t val_len)
{
  data += bitoffs >> 3UL;
  auto rf_alarm = reinterpret_cast<RFAlarmData*>(data);
  rf_alarm->critical = yaml_str2int(val, val_len) + 42;
}

static uint32_t r_vbat_min(const YamlNode* node, const char* val, uint8_t val_len)
{
    int32_t v = yaml_str2int(val, val_len);
    return (uint32_t)(v - 90);
}

static bool w_vbat_min(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  char* s = yaml_signed2str(yaml_to_signed(val,node->size) + 90);
  return wf(opaque, s, strlen(s));
}

static uint32_t r_vbat_max(const YamlNode* node, const char* val, uint8_t val_len)
{
  int32_t v = yaml_str2int(val, val_len);
  return (uint32_t)(v - 120);
}

static bool w_vbat_max(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  char* s = yaml_signed2str(yaml_to_signed(val,node->size) + 120);
  return wf(opaque, s, strlen(s));
}

#if defined(COLORLCD)
bool screen_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto screenData = g_model.getScreenData(tw->getElmts());

  return !screenData->LayoutId.empty();
}

void r_screen_id(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto screenData = g_model.getScreenData(tw->getElmts(1));

  // Convert renamed layout (TODO: remove in the future)
  if (strncmp(val, "Layout6x1", 9) == 0)
    screenData->LayoutId ="Layout1x6";
  else
    screenData->LayoutId = val;
}

bool w_screen_id(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto screenData = g_model.getScreenData(tw->getElmts(1));

  return wf(opaque, screenData->LayoutId.c_str(), screenData->LayoutId.size());
}

static ZonePersistentData* get_zoneData(void* user)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);

  int lvl = tw->getLevel();
  bool topBar = (lvl == 3) || (lvl == 4);
  int o = (lvl == 3) || (lvl == 5) ? 0 : 1;

  uint16_t zone = tw->getElmts(o);
  if (topBar) {
    // Top Bar
    return &g_model.getTopbarData()->zones[zone];
  } else {
    // Screen
    uint16_t screen = tw->getElmts(o + 3);
    return &g_model.getScreenLayoutData(screen)->zones[zone];
  }
}

bool widget_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto zoneData = get_zoneData(user);

  return zoneData->widgetName[0] != 0;
}

void r_widget_name(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  auto zoneData = get_zoneData(user);

  zoneData->widgetName = val;
}

bool w_widget_name(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  auto zoneData = get_zoneData(user);

  return yaml_output_string(zoneData->widgetName.c_str(),
                            zoneData->widgetName.size(), wf, opaque);
}

static WidgetPersistentData* get_widgetData(void* user, uint16_t& option)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);

  int lvl = tw->getLevel();
  bool topBar = (lvl == 7) || (lvl == 8);
  int o = ((lvl == 7) || (lvl == 9)) ? 1 : 2;

  option = tw->getElmts(o);
  uint16_t zone = tw->getElmts(o + 3);
  if (topBar) {
    // Top Bar
    return g_model.getTopbarData()->getWidgetData(zone);
  } else {
    // Screen
    uint16_t screen = tw->getElmts(o + 6);
    return g_model.getScreenLayoutData(screen)->getWidgetData(zone);
  }
}

bool widget_option_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);

  int lvl = tw->getLevel();
  bool topBar = (lvl == 6);
  int o = 0;

  WidgetPersistentData* widgetData;

  uint16_t option = tw->getElmts(o);
  uint16_t zone = tw->getElmts(o + 3);
  if (topBar) {
    // Top Bar
    widgetData = g_model.getTopbarData()->getWidgetData(zone);
  } else {
    // Screen
    uint16_t screen = tw->getElmts(o + 6);
    widgetData = g_model.getScreenLayoutData(screen)->getWidgetData(zone);
  }

  return widgetData->hasOption(option);
}

static uint32_t get_color(const char* val, uint8_t val_len)
{
  if (strncmp(val, "COLIDX", 6) == 0) {
    val += 6; val_len -= 6;
    return COLOR2FLAGS(yaml_str2uint(val, val_len));
  } else {
    if (val_len < sizeof("0xFFFFFF")-1
        || val[0] != '0'
        || val[1] != 'x')
      return 0;

    val += 2; val_len -= 2;

    auto rgb24 = yaml_hex2uint(val, val_len);
    return RGB2FLAGS((rgb24 & 0xFF0000) >> 16, (rgb24 & 0xFF00) >> 8, rgb24 & 0xFF);
  }
}

static bool set_color(uint32_t val, yaml_writer_func wf, void* opaque)
{
  if (val & RGB_FLAG) {
    val = COLOR_VAL(val);
    uint32_t color = (uint32_t)GET_RED(val) << 16 |
                     (uint32_t)GET_GREEN(val) << 8 | (uint32_t)GET_BLUE(val);

    if (!wf(opaque, "0x", 2)) return false;
    return wf(opaque, yaml_rgb2hex(color), 3 * 2);
  } else {
    if (!wf(opaque, "COLIDX", 6)) return false;
    const char* str = yaml_unsigned2str(COLOR_VAL(val));
    return wf(opaque, str, strlen(str));
  }
}

static uint8_t select_wov(void* user, uint8_t* data, uint32_t bitoffs)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  return widgetData->getType(option);
}

const struct YamlIdStr enum_WidgetOptionValueEnum[] = {
  {  WOV_Unsigned, "Unsigned"  },
  {  WOV_Signed, "Signed"  },
  {  WOV_Bool, "Bool"  },
  {  WOV_String, "String"  },
  {  WOV_Source, "Source"  },
  {  WOV_Color, "Color"  },
  {  WOV_Switch, "Switch"  },
  {  0, NULL  }
};

void r_wov_type(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  widgetData->setType(option, (WidgetOptionValueEnum)yaml_parse_enum(enum_WidgetOptionValueEnum, val, val_len));
}

bool w_wov_type(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  const char* str = yaml_output_enum(widgetData->getType(option), enum_WidgetOptionValueEnum);
  return wf(opaque, str, strlen(str));
}

void r_wov_source(void* user, uint8_t* data, uint32_t bitoffs,
                  const char* val, uint8_t val_len)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  widgetData->setUnsignedValue(option, yaml_parse_source(val, val_len).toUint32());
}

bool w_wov_source(void* user, uint8_t* data, uint32_t bitoffs,
                  yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  auto ref = SourceRef::fromUint32(widgetData->getUnsignedValue(option));
  return yaml_write_source(ref, wf, opaque);
}

static uint32_t r_switchRef(const YamlNode* node, const char* val, uint8_t val_len);
static bool w_switchRef(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque);

void r_wov_switch(void* user, uint8_t* data, uint32_t bitoffs,
                  const char* val, uint8_t val_len)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  auto ref = unpackRef<SwitchRef>(r_switchRef(nullptr, val, val_len));
  widgetData->setUnsignedValue(option, ref.toUint32());
}

bool w_wov_switch(void* user, uint8_t* data, uint32_t bitoffs,
                  yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  auto ref = SwitchRef::fromUint32(widgetData->getUnsignedValue(option));
  return w_switchRef(nullptr, packRef(ref), wf, opaque);
}

void r_wov_color(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  widgetData->setUnsignedValue(option, get_color(val, val_len));
}

bool w_wov_color(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  return set_color(widgetData->getUnsignedValue(option), wf, opaque);
}

void r_wov_string(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  widgetData->setString(option, val);
}

bool w_wov_string(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  return yaml_output_string(widgetData->getString(option).c_str(),
                            widgetData->getString(option).size(), wf, opaque, true);
}

void r_wov_unsigned(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  widgetData->setUnsignedValue(option, yaml_str2uint(val, val_len));
}

bool w_wov_unsigned(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  const char* str = yaml_unsigned2str(widgetData->getUnsignedValue(option));
  return wf(opaque, str, strlen(str));
}

void r_wov_signed(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  widgetData->setSignedValue(option, yaml_str2int(val, val_len));
}

bool w_wov_signed(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto widgetData = get_widgetData(user, option);

  const char* str = yaml_signed2str(widgetData->getSignedValue(option));
  return wf(opaque, str, strlen(str));
}

static LayoutPersistentData* get_LayoutData(void* user, uint16_t& option)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);

  int lvl = tw->getLevel();
  int o = (lvl == 6) ? 1 : 2;

  option = tw->getElmts(o);
  // Screen
  uint16_t screen = tw->getElmts(o + 3);
  return g_model.getScreenLayoutData(screen);
}

bool layout_option_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);

  int o = 0;

  uint16_t option = tw->getElmts(o);
  uint16_t screen = tw->getElmts(o + 3);
  auto layoutData = g_model.getScreenLayoutData(screen);

  return layoutData->options[option].type != LOV_None || layoutData->options[option].value.unsignedValue != 0;
}

static uint8_t select_lov(void* user, uint8_t* data, uint32_t bitoffs)
{
  uint16_t option;
  auto layoutData = get_LayoutData(user, option);

  return layoutData->options[option].type;
}

const struct YamlIdStr enum_LayoutOptionValueEnum[] = {
  {  LOV_None, "None"  },
  {  LOV_Bool, "Bool"  },
  {  LOV_Color, "Color"  },
  {  0, NULL  }
};

void r_lov_type(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto layoutData = get_LayoutData(user, option);

  layoutData->options[option].type = (LayoutOptionValueEnum)yaml_parse_enum(enum_LayoutOptionValueEnum, val, val_len);
}

bool w_lov_type(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto layoutData = get_LayoutData(user, option);

  const char* str = yaml_output_enum(layoutData->options[option].type, enum_LayoutOptionValueEnum);
  return wf(opaque, str, strlen(str));
}

void r_lov_unsigned(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto layoutData = get_LayoutData(user, option);

  layoutData->options[option].value.unsignedValue = yaml_str2uint(val, val_len);
}

bool w_lov_unsigned(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto layoutData = get_LayoutData(user, option);

  const char* str = yaml_unsigned2str(layoutData->options[option].value.unsignedValue);
  return wf(opaque, str, strlen(str));
}

void r_lov_color(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  uint16_t option;
  auto layoutData = get_LayoutData(user, option);

  layoutData->options[option].value.unsignedValue = get_color(val, val_len);
}

bool w_lov_color(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  uint16_t option;
  auto layoutData = get_LayoutData(user, option);

  return set_color(layoutData->options[option].value.unsignedValue, wf, opaque);
}

extern const struct YamlIdStr enum_QMPage[];

void r_keyShortcut(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  event_t ev = g_eeGeneral.getKeyShortcutEvent(tw->getElmts(1));
  bool isApp = (strncmp(val, "APP,", 4) == 0);
  QMPage pg = isApp ? QM_APP : (QMPage)yaml_parse_enum(enum_QMPage, val, val_len);
  g_eeGeneral.setKeyShortcut(ev, pg);
  if (isApp)
    g_eeGeneral.setKeyToolName(ev, val+4);
}

bool w_keyShortcut(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  event_t ev = g_eeGeneral.getKeyShortcutEvent(tw->getElmts(1));
  QMPage pg = g_eeGeneral.getKeyShortcut(ev);

  const char* str = yaml_output_enum(pg, enum_QMPage);

  if (pg == QM_APP) {
    auto s = std::string(str) + "," + g_eeGeneral.getKeyToolName(ev);
    return yaml_output_string(s.c_str(), s.size(), wf, opaque);
  }

  return wf(opaque, str, strlen(str));
}

void r_qmFavorite(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  int idx = tw->getElmts(1);
  bool isApp = (strncmp(val, "APP,", 4) == 0);
  QMPage pg = isApp ? QM_APP : (QMPage)yaml_parse_enum(enum_QMPage, val, val_len);
  g_eeGeneral.qmFavorites[idx].shortcut = pg;
  if (isApp)
    g_eeGeneral.setFavoriteToolName(idx, val+4);
}

bool w_qmFavorite(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  int idx = tw->getElmts(1);
  QMPage pg = (QMPage)g_eeGeneral.qmFavorites[idx].shortcut;

  const char* str = yaml_output_enum(pg, enum_QMPage);

  if (pg == QM_APP) {
    auto s = std::string(str) + "," + g_eeGeneral.getFavoriteToolName(idx);
    return yaml_output_string(s.c_str(), s.size(), wf, opaque);
  }

  return wf(opaque, str, strlen(str));
}
#endif

static uint8_t select_mod_type(void* user, uint8_t* data, uint32_t bitoffs)
{
  data += bitoffs >> 3UL;
  data -= offsetof(ModuleData, ppm);

  ModuleData* mod_data = reinterpret_cast<ModuleData*>(data);
  switch (mod_data->type) {
    case MODULE_TYPE_NONE:
    case MODULE_TYPE_PPM:
    case MODULE_TYPE_DSM2:
      return 1;
    case MODULE_TYPE_MULTIMODULE:
      return 2;
    case MODULE_TYPE_XJT_PXX1:
    case MODULE_TYPE_R9M_PXX1:
    case MODULE_TYPE_R9M_LITE_PXX1:
      return 3;
    case MODULE_TYPE_SBUS:
      return 4;
    case MODULE_TYPE_ISRM_PXX2:
    case MODULE_TYPE_R9M_PXX2:
    case MODULE_TYPE_R9M_LITE_PXX2:
    case MODULE_TYPE_R9M_LITE_PRO_PXX2:
    case MODULE_TYPE_XJT_LITE_PXX2:
      return 5;
    case MODULE_TYPE_FLYSKY_AFHDS2A:
      return 6;
    case MODULE_TYPE_FLYSKY_AFHDS3:
      return 7;
      break;
    case MODULE_TYPE_GHOST:
      return 8;
    case MODULE_TYPE_CROSSFIRE:
      return 9;
    case MODULE_TYPE_LEMON_DSMP:
      return 10;
  }
  return 0;
}

static uint8_t select_script_input(void* user, uint8_t* data, uint32_t bitoffs)
{
  // always use 'value'
  return 0;
}

static uint8_t select_id1(void* user, uint8_t* data, uint32_t bitoffs)
{
  data += bitoffs >> 3UL;
  const TelemetrySensor* sensor = (const TelemetrySensor*)data;

  if (sensor->type == TELEM_TYPE_CALCULATED
      && sensor->persistent)
    return 1;

  return 0;
}

static uint8_t select_id2(void* user, uint8_t* data, uint32_t bitoffs)
{
  data += bitoffs >> 3UL;
  data -= 2 /* size of id1 union */;
  const TelemetrySensor* sensor = (const TelemetrySensor*)data;

  if (sensor->type == TELEM_TYPE_CALCULATED)
    return 2; // formula
  
  return 1; // instance
}

static uint8_t select_sensor_cfg(void* user, uint8_t* data, uint32_t bitoffs)
{
  data += bitoffs >> 3UL;
  data -= offsetof(TelemetrySensor, param);
  const TelemetrySensor* sensor = (const TelemetrySensor*)data;

  if (sensor->unit < UNIT_FIRST_VIRTUAL) {
    if (sensor->type == TELEM_TYPE_CALCULATED) {
      switch(sensor->formula) {
      case TELEM_FORMULA_CELL: return 1; // cell
      case TELEM_FORMULA_DIST: return 4; // dist
      case TELEM_FORMULA_CONSUMPTION: return 3; // consumption
      case TELEM_FORMULA_TOTALIZE: return 3; // consumption
      default: return 2; // calc
      }
    } else {
      return 0; // custom
    }
  }
  
  return 5;
}

static uint32_t r_calib(void* user, const char* val, uint8_t val_len)
{
  (void)user;

  int idx = adcGetInputIdx(val, val_len);
  if (idx >= 0) return idx;

  idx = _legacy_input_idx(val, val_len);
  if (idx >= 0) return idx;

  // detect invalid values
  if (val_len == 0 || (val[0] < '0') || (val[0] > '9')) {
    return -1;
  }
  
  return (uint32_t)yaml_str2int(val, val_len);
}

static bool w_calib(void* user, yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();

  const char* str = adcGetInputName(idx);
  return str ? wf(opaque, str, strlen(str)) : true;
}

static void _read_analog_name(uint8_t type, void* user, uint8_t* data,
                              uint32_t bitoffs, const char* val,
                              uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);
  analogSetCustomLabel(type, idx, val, val_len);
}

static bool _write_analog_name(uint8_t type, void* user, uint8_t* data,
                               uint32_t bitoffs, yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);

  const char* name = analogGetCustomLabel(type, idx);
  return yaml_output_string(name, strlen(name), wf, opaque);
}

static void r_stick_name(void* user, uint8_t* data, uint32_t bitoffs,
                         const char* val, uint8_t val_len)
{
  _read_analog_name(ADC_INPUT_MAIN, user, data, bitoffs, val, val_len);
}

static bool w_stick_name(void* user, uint8_t* data, uint32_t bitoffs,
                         yaml_writer_func wf, void* opaque)
{
  return _write_analog_name(ADC_INPUT_MAIN, user, data, bitoffs, wf, opaque);
}

static void r_stick_inv(void* user, uint8_t* data, uint32_t bitoffs,
                         const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);
  setStickInversion(idx, val[0] != '0');
}

static bool w_stick_inv(void* user, uint8_t* data, uint32_t bitoffs,
                         yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);
  return wf(opaque, getStickInversion(idx) ? "1" : "0", 1);
}

static bool stick_name_valid(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();
  if (getStickInversion(idx)) return true;
  return analogHasCustomLabel(ADC_INPUT_MAIN, idx);
}

static const struct YamlNode struct_stickConfig[] = {
    YAML_IDX,
    YAML_CUSTOM( "name", r_stick_name, w_stick_name),
    YAML_CUSTOM("inv", r_stick_inv, w_stick_inv),
    YAML_END
};

static uint32_t slider_read(void* user, const char* val, uint8_t val_len)
{
  (void)user;
  auto ref = _legacy_mix_src(val, val_len);
  if (ref.type == SOURCE_TYPE_POT) return ref.index;

  return -1;
}

static const struct YamlIdStr enum_SliderConfig[] = {
    {  FLEX_NONE, "none" },
    {  FLEX_SLIDER, "with_detent" },
    {  0, NULL }
};

static void sl_type_read(void* user, uint8_t* data, uint32_t bitoffs,
                         const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);

  bitoffs += POT_CFG_BITS * idx;
  data += bitoffs >> 3UL;
  bitoffs &= 7;

  auto cfg = yaml_parse_enum(enum_SliderConfig, val, val_len);
  yaml_put_bits(data, cfg, bitoffs, POT_CFG_BITS);
}

static void sl_name_read(void* user, uint8_t* data, uint32_t bitoffs,
                         const char* val, uint8_t val_len)
{
  _read_analog_name(ADC_INPUT_FLEX, user, data, bitoffs, val, val_len);
}

static const struct YamlNode struct_sliderConfig[] = {
    YAML_IDX_CUST( "sl", slider_read, nullptr ),
    YAML_CUSTOM( "type", sl_type_read, nullptr ),
    YAML_CUSTOM( "name", sl_name_read, nullptr ),
    YAML_END
};

static uint32_t sw_idx_read(void* user, const char* val, uint8_t val_len)
{
  (void)user;
  return switchLookupIdx(val, val_len);
}

static bool currentSwitchIsCFS = false;

bool sw_idx_write(void* user, yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();

  currentSwitchIsCFS = switchIsCustomSwitch(idx);

  const char* str = switchGetDefaultName(idx);
  return str ? wf(opaque, str, strlen(str)) : true;
}

bool switch_is_cfs(void* user, uint8_t* data, uint32_t bitoffs)
{
  return currentSwitchIsCFS;
}

static bool flex_sw_valid(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();
  return switchIsFlexValid_raw(idx);
}

static uint32_t flex_sw_read(void* user, const char* val, uint8_t val_len)
{
  (void)user;
  auto idx = switchLookupIdx(val, val_len);
  return idx - switchGetMaxSwitches();
}

bool flex_sw_write(void* user, yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();

  auto sw_offset = switchGetMaxSwitches();
  const char* str = switchGetDefaultName(idx + sw_offset);
  return str ? wf(opaque, str, strlen(str)) : true;
}

static void r_flex_sw_channel(void* user, uint8_t* data, uint32_t bitoffs,
			      const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);

  auto channel = analogLookupPhysicalIdx(ADC_INPUT_FLEX, val, val_len);
  switchConfigFlex_raw(idx, channel);
}

static bool w_flex_sw_channel(void* user, uint8_t* data, uint32_t bitoffs,
			      yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);

  auto channel = switchGetFlexConfig_raw(idx);
  const char* s = analogGetPhysicalName(ADC_INPUT_FLEX, channel);
  return s ? wf(opaque, s, strlen(s)) : true;
}

static const struct YamlNode struct_flexSwitch[] = {
    YAML_IDX_CUST( "sw", flex_sw_read, flex_sw_write),
    YAML_CUSTOM( "channel", r_flex_sw_channel, w_flex_sw_channel),
    YAML_END
};

static uint32_t pot_read(void* user, const char* val, uint8_t val_len)
{
  (void)user;
  auto idx = analogLookupPhysicalIdx(ADC_INPUT_FLEX, val, val_len);
  if (idx >= 0) return idx;

  auto ref = _legacy_mix_src(val, val_len);
  if (ref.type == SOURCE_TYPE_POT) return ref.index;

  return -1;
}

static bool pot_write(void* user, yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();

  const char* str = analogGetPhysicalName(ADC_INPUT_FLEX, idx);
  return str ? wf(opaque, str, strlen(str)) : true;
}

static void pot_name_read(void* user, uint8_t* data, uint32_t bitoffs,
                          const char* val, uint8_t val_len)
{
  _read_analog_name(ADC_INPUT_FLEX, user, data, bitoffs, val, val_len);
}

static bool pot_name_write(void* user, uint8_t* data, uint32_t bitoffs,
                           yaml_writer_func wf, void* opaque)
{
  return _write_analog_name(ADC_INPUT_FLEX, user, data, bitoffs, wf, opaque);
}

static const struct YamlIdStr enum_PotConfig[] = {
    {  FLEX_NONE, "none" },
    {  FLEX_POT, "without_detent" },
    {  FLEX_POT_CENTER, "with_detent" },
    {  FLEX_SLIDER, "slider" },
    {  FLEX_MULTIPOS, "multipos_switch" },
    {  FLEX_AXIS_X, "axis_x" },
    {  FLEX_AXIS_Y, "axis_y" },
    {  FLEX_SWITCH, "switch" },
    {  0, NULL }
};

static const struct YamlNode struct_potConfig[] = {
    YAML_IDX_CUST("pot", pot_read, pot_write ),
    YAML_ENUM("type", POT_CFG_TYPE_BITS, enum_PotConfig, NULL),
    YAML_UNSIGNED("inv", POT_CFG_INV_BITS),
    YAML_CUSTOM("name", pot_name_read, pot_name_write),
    YAML_END
};

// Switches without a number in their name
static const struct {
  const char* name;
  uint8_t type;
  uint8_t index;
  uint8_t flags;
} switchEnumTable[] = {
  { "NONE",                 SWITCH_TYPE_NONE },
  { "ON",                   SWITCH_TYPE_STATE, STATE_ON },
  { "ONE",                  SWITCH_TYPE_STATE, STATE_ONE },
  { "TELEMETRY_STREAMING",  SWITCH_TYPE_STATE, STATE_TELEMETRY },
  { "RADIO_ACTIVITY",       SWITCH_TYPE_STATE, STATE_RADIO_ACTIVITY },
  { "TRAINER_CONNECTED",    SWITCH_TYPE_STATE, STATE_TRAINER },
  { "OFF",                  SWITCH_TYPE_STATE, STATE_ON, SWITCH_FLAG_INVERTED },  // never on, not NONE
};

// Trim switch names
static const char* const trimSwitchNames[][SWITCH_MODIFIERS_TRIM] = {
  {"TrimRudLeft", "TrimRudRight"},
  {"TrimEleDown", "TrimEleUp"},
  {"TrimThrDown", "TrimThrUp"},
  {"TrimAilLeft", "TrimAilRight"},
  {"TrimT5Down", "TrimT5Up"},
  {"TrimT6Down", "TrimT6Up"},
  {"TrimT7Down", "TrimT7Up"},
  {"TrimT8Down", "TrimT8Up"},
};

static SwitchRef yaml_parse_switch(const char* val, uint8_t val_len)
{
    SwitchRef ref = {};
    bool neg =  false;
    if (val_len > 0 && val[0] == '!') {
        neg = true;
        val++;
        val_len--;
    }

    if (val_len > 3 && ((val[0] == 'S' && val[1] >= 'W')
	    || (val[0] == 'F' && val[1] >= 'L'))
        && val[2] >= '0' && val[2] <= '9'
        && val[3] >= '0' && val[3] <= '2') {

      auto idx = switchLookupIdx(val, val_len - 1);
      if (idx < 0) return {};
      ref = SwitchPosRef_(idx, yaml_str2int(val + 3, val_len - 3));
      
    } else if (val_len > 2 && val[0] == 'S'
        && val[1] >= 'A' && val[1] <= 'Z'
        && val[2] >= '0' && val[2] <= '2') {

      auto idx = switchLookupIdx(val, val_len - 1);
      if (idx < 0) return {};
      ref = SwitchPosRef_(idx, yaml_str2int(val + 2, val_len - 2));
      
    }
#if defined(VOICE_CONTROL_SENSOR)
    else if (CI1302_voiceIntegrationSwitchSrcParseYaml(val, val_len, &ref)) {
    }
#endif
    else if (val_len > 3
        && val[0] == '6'
        && val[1] == 'P'
        && (val[2] >= '0' && val[2] <= '9')
        && (val[3] >= '0' && val[3] < (XPOTS_MULTIPOS_COUNT + '0'))) {

      ref = MultiposRef_(val[2] - '0', val[3] - '0');
    }
    else if (val_len > 3
             && val[0] == 'T' && val[1] == 'R'
             && val[2] >= '1' && val[2] <= '9') {

      auto idx = yaml_str2int(val + 2, val_len - 3) - 1;
      ref = TrimRef_(idx, val[val_len - 1] == '+');
    }
    else if (val_len > 4 && (strncmp(val, "Trim", 4) == 0)) {

      for (size_t i = 0; i < DIM(trimSwitchNames) && ref.isNone(); i += 1) {
        for (uint8_t dir = 0; dir < SWITCH_MODIFIERS_TRIM; dir += 1) {
          if (strncmp(val, trimSwitchNames[i][dir], val_len) == 0) {
            ref = TrimRef_(i, dir);
            break;
          }
        }
      }
    }
    else if (val_len >= 2
             && val[0] == 'L'
             && (val[1] >= '0' && val[1] <= '9')) {

      ref = SwitchRef_(SWITCH_TYPE_LOGICAL, yaml_str2int(val+1, val_len-1) - 1);
    }
    else if (val_len == 3
             && val[0] == 'F'
             && val[1] == 'M'
             && (val[2] >= '0' && val[2] <= '9')) {
        
        ref = SwitchRef_(SWITCH_TYPE_FLIGHT_MODE, val[2] - '0');
    }
    else if (val_len >= 2
             && val[0] == 'T'
             && (val[1] >= '0' && val[1] <= '9')) {

        ref = SwitchRef_(SWITCH_TYPE_SENSOR, yaml_str2int(val+1, val_len-1) - 1);
    }
    else {
        for (const auto& e : switchEnumTable) {
          if (val_len == strlen(e.name) && !strncmp(val, e.name, val_len)) {
            ref = SwitchRef_(e.type, e.index, e.flags);
            break;
          }
        }
    }

    if (neg && !ref.isNone()) ref.flags ^= SWITCH_FLAG_INVERTED;
    return ref;
}

static bool yaml_write_switch(const SwitchRef& ref, yaml_writer_func wf, void* opaque)
{
    const char* str = nullptr;

    if (ref.isInverted() && !wf(opaque, "!", 1)) return false;

    switch (ref.type) {
      case SWITCH_TYPE_NONE:
        return wf(opaque, "NONE", 4);
      case SWITCH_TYPE_SWITCH:
      {
        str = switchGetDefaultName(ref.index);
        if (!str) return true;
        if (!wf(opaque, str, strlen(str))) return false;
        str = yaml_unsigned2str(ref.modifier);
        break;
      }
      case SWITCH_TYPE_MULTIPOS:
      {
        if (!wf(opaque, "6P", 2)) return false;
        str = yaml_unsigned2str(ref.index);
        if (!wf(opaque, str, strlen(str))) return false;
        str = yaml_unsigned2str(ref.modifier);
        break;
      }
      case SWITCH_TYPE_TRIM:
        if (ref.index < DIM(trimSwitchNames)) {
          str = trimSwitchNames[ref.index][ref.modifier];
        }
        break;
      case SWITCH_TYPE_LOGICAL:
        if (!wf(opaque, "L", 1)) return false;
        str = yaml_unsigned2str(ref.index + 1);
        break;
      case SWITCH_TYPE_FLIGHT_MODE:
        if (!wf(opaque, "FM", 2)) return false;
        str = yaml_unsigned2str(ref.index);
        break;
      case SWITCH_TYPE_SENSOR:
        if (!wf(opaque, "T", 1)) return false;
        str = yaml_unsigned2str(ref.index + 1);
        break;
      default:
        str = "NONE";
        for (const auto& e : switchEnumTable) {
          if (ref.is(e.type, e.index)) {
            str = e.name;
            break;
          }
        }
        break;
    }

    if (str) return wf(opaque, str, strlen(str));
    return true;
}

static uint32_t r_switchRef(const YamlNode* node, const char* val, uint8_t val_len)
{
  return packRef(yaml_parse_switch(val, val_len));
}

static bool w_switchRef(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  if (!wf(opaque,"\"",1)
      || !yaml_write_switch(unpackRef<SwitchRef>(val), wf, opaque)
      || !wf(opaque,"\"",1))
    return false;

  return true;
}

bool cfn_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  data += bitoffs >> 3UL;
  return !((CustomFunctionData*)data)->swtch.isNone();
}

static bool gvar_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  // TODO: no need to output 0 values for FM0
  gvar_t* gvar = (gvar_t*)(data + (bitoffs>>3UL));
  return *gvar != GVAR_MAX+1;
}

static bool fmd_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();

  // FM0 defaults to all 0
  if (idx == 0) {
    return !yaml_is_zero(data, bitoffs, sizeof(FlightModeData) << 3UL);
  }

  // assumes gvars array is last
  bool is_active = !yaml_is_zero(data, bitoffs, offsetof(FlightModeData, gvars) << 3UL);

  data += bitoffs >> 3UL;
  FlightModeData* fmd = (FlightModeData*)(data);
  for (uint8_t i = 0; i < MAX_GVARS; i++) {
    is_active |= fmd->gvars[i] != GVAR_MAX + 1; // FM0 -> default
  }

  return is_active;
}

static bool swash_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto swashR = reinterpret_cast<SwashRingData*>(data + (bitoffs >> 3UL));
  return swashR->type | swashR->value;
}

static void r_swtchWarn(void* user, uint8_t* data, uint32_t bitoffs,
                        const char* val, uint8_t val_len)
{
  data += (bitoffs >> 3UL);

  // Read from string like 'AdBuC-':
  //
  // -> reads:
  //    - Switch A: must be DOWN
  //    - Switch B: must be UP
  //    - Switch C: must be MIDDLE
  //
  // -> switches not in the list shall not be checked
  //
  swarnstate_t swtchWarn = 0;

  // each entry is a pair: switch letter + state
  for (; val_len >= 2; val_len -= 2) {
    signed swtch = switchLookupIdx(*(val++));
    char c = *(val++);

    // skip switches unknown on this radio (same as Companion)
    if (swtch < 0) continue;

    swarnstate_t state = 0;
    switch (c) {
      case 'u':
        state = 1;
        break;
      case '-':
        state = 2;
        break;
      case 'd':
        state = 3;
        break;
      default:
        // no check
        break;
    }

    // 2 bits per switch, same layout as ModelData::switchWarning
    swtchWarn = bfSet<swarnstate_t>(swtchWarn, state, swtch * 2, 2);
  }
  memcpy(data, &swtchWarn, sizeof(swtchWarn));

}

static const struct YamlIdStr enum_SwitchWarnPos[] = {
  {  0, "none"  },
  {  1, "up"  },
  {  2, "mid" },
  {  3, "down"  },
  {  0, nullptr },
};

static const struct YamlNode struct_swtchWarn[] {
  YAML_IDX_CUST( "sw", sw_idx_read, sw_idx_write ),
  YAML_ENUM( "pos", 2, enum_SwitchWarnPos, NULL ),
  YAML_END,
};

extern const struct YamlIdStr enum_BeeperMode[];

static uint32_t r_beeperMode(const YamlNode* node, const char* val, uint8_t val_len)
{
    return yaml_parse_enum(enum_BeeperMode, val, val_len);
}

static bool w_beeperMode(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  int32_t sval = yaml_to_signed(val,node->size);
  const char* str = yaml_output_enum(sval, enum_BeeperMode);
  return wf(opaque, str, strlen(str));
}

static uint32_t r_5pos(const YamlNode* node, const char* val, uint8_t val_len)
{
  return (uint32_t)(yaml_str2int(val, val_len) - 2);
}

static bool w_5pos(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  int32_t sval = yaml_to_signed(val,node->size);
  char* s = yaml_signed2str(sval + 2);
  return wf(opaque, s, strlen(s));
}

static uint32_t r_vol(const YamlNode* node, const char* val, uint8_t val_len)
{
  return (uint32_t)(yaml_str2int(val, val_len) - VOLUME_LEVEL_DEF);
}

static bool w_vol(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  int32_t sval = yaml_to_signed(val,node->size);
  char* s = yaml_signed2str(sval + VOLUME_LEVEL_DEF);
  return wf(opaque, s, strlen(s));
}

static uint32_t r_spPitch(const YamlNode* node, const char* val, uint8_t val_len)
{
  return (uint32_t)(yaml_str2int(val, val_len) / 15);
}

static bool w_spPitch(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  char* s = yaml_signed2str(val * 15);
  return wf(opaque, s, strlen(s));
}

static uint32_t r_vPitch(const YamlNode* node, const char* val, uint8_t val_len)
{
  return (uint32_t)(yaml_str2int(val, val_len) / 10);
}

static bool w_vPitch(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  int32_t sval = yaml_to_signed(val,node->size);
  char* s = yaml_signed2str(sval * 10);
  return wf(opaque, s, strlen(s));
}

static const struct YamlIdStr enum_TrainerMode[] = {
  {  TRAINER_MODE_OFF, "OFF"  },
  {  TRAINER_MODE_MASTER_TRAINER_JACK, "MASTER_TRAINER_JACK"  },
  {  TRAINER_MODE_SLAVE, "SLAVE"  },
  {  TRAINER_MODE_MASTER_SBUS_EXTERNAL_MODULE, "MASTER_SBUS_EXT"  },
  {  TRAINER_MODE_MASTER_CPPM_EXTERNAL_MODULE, "MASTER_CPPM_EXT"  },
  {  TRAINER_MODE_MASTER_SERIAL, "MASTER_SERIAL"  },
  {  TRAINER_MODE_MASTER_SERIAL, "MASTER_BATT_COMP"  },
  {  TRAINER_MODE_MASTER_BLUETOOTH, "MASTER_BT"  },
  {  TRAINER_MODE_SLAVE_BLUETOOTH, "SLAVE_BT"  },
  {  TRAINER_MODE_MULTI, "MASTER_MULTI"  },
  {  TRAINER_MODE_CRSF, "MASTER_CRSF"  },
  {  0, NULL  }
};

static uint32_t r_trainerMode(const YamlNode* node, const char* val, uint8_t val_len)
{
  return yaml_parse_enum(enum_TrainerMode, val, val_len);
}

static bool w_trainerMode(const YamlNode* node, uint32_t val,
                          yaml_writer_func wf, void* opaque)
{
  const char* str = nullptr;
  str = yaml_output_enum(val, enum_TrainerMode);

  if (str) {
    return wf(opaque, str, strlen(str));
  }

  return true;
}

#if !defined(COLORLCD)

const char* const _tele_screen_type_lookup[] = {
  "NONE",
  "VALUES",
  "BARS",
  "SCRIPT",
};

static void r_tele_screen_type(void* user, uint8_t* data, uint32_t bitoffs,
                               const char* val, uint8_t val_len)
{
  uint8_t type = 0;
  for (uint8_t i = 0; i < 4; i++) {
    if (!strncmp(val, _tele_screen_type_lookup[i], val_len)) {
      type = i;
      break;
    }
  }

  if (!type) return;
  
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);
  
  data -= sizeof(TelemetryScreenData) * idx + 1;
  *data = (*data & ~(0x03 << (2 * idx))) | (type << (2 * idx));
}

static bool w_tele_screen_type(void* user, uint8_t* data, uint32_t bitoffs,
                               yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(1);

  data -= sizeof(TelemetryScreenData) * idx + 1;
  uint8_t type = ((*data) >> (2 * idx)) & 0x03;

  const char* str = _tele_screen_type_lookup[type];
  return wf(opaque, str, strlen(str));
}

static uint8_t select_tele_screen_data(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts(2);

  auto md = reinterpret_cast<ModelData*>(data);
  uint8_t st = (md->screensType >> (2 * idx)) & 0x03;
  switch(st){
  case TELEMETRY_SCREEN_TYPE_NONE:
      break;
  case TELEMETRY_SCREEN_TYPE_VALUES:
      return 1; // lines
  case TELEMETRY_SCREEN_TYPE_BARS:
      return 0; // bars
  case TELEMETRY_SCREEN_TYPE_SCRIPT:
      return 2;
  }

  TRACE("select_tele_screen_data(idx=%d)", idx);
  return 0;
}
#endif

static uint32_t r_tele_sensor(const YamlNode* node, const char* val, uint8_t val_len)
{
  if (val_len == 0 || val[0] < '0' || val[0] > '9') return 0;
  return yaml_str2uint(val, val_len) + 1;
}

static bool w_tele_sensor(const YamlNode* node, uint32_t val,
                          yaml_writer_func wf, void* opaque)
{
  if (!val) {
    return wf(opaque, "none", 4);
  }
  
  const char* str = yaml_unsigned2str(val-1);  
  return wf(opaque, str, strlen(str));
}

static uint32_t r_flightModes(const YamlNode* node, const char* val, uint8_t val_len)
{
  uint32_t bits = 0;
  uint32_t mask = 1;

  for (uint32_t i = 0; i < val_len; i++) {
    if (val[i] == '1') bits |= mask;
    mask <<= 1;
  }

  return bits;
}

static bool w_flightModes(const YamlNode* node, uint32_t val,
                          yaml_writer_func wf, void* opaque)
{
  for (uint32_t i = 0; i < node->size; i++) {
    uint32_t bit = (val >> i) & 1;
    if (!wf(opaque, bit ? "1" : "0", 1)) return false;
  }
  return true;
}

static const char* const _func_reset_param_lookup[] = {
  "Tmr1","Tmr2","Tmr3","All","Tele","Trims"
};

static const char* const _func_failsafe_lookup[] = {
  "Int","Ext"
};

static const char* const _func_sound_lookup[] = {
  "Bp1","Bp2","Bp3","Wrn1","Wrn2",
  "Chee","Rata","Tick","Sirn","Ring",
  "SciF","Robt","Chrp","Tada","Crck","Alrm"
};

static const char* const _adjust_gvar_mode_lookup[] = {
  "Cst", "Src", "SrcRaw", "GVar", "IncDec"
};

static void r_customFn(void* user, uint8_t* data, uint32_t bitoffs,
                       const char* val, uint8_t val_len)
{
  data += bitoffs >> 3UL;
  data -= offsetof(CustomFunctionData, all);

  auto cfn = reinterpret_cast<CustomFunctionData*>(data);
  uint8_t func = CFN_FUNC(cfn);

  if (func == FUNC_OVERRIDE_CHANNEL) {
    // CH index
    CFN_CH_INDEX(cfn) = yaml_str2uint_ref(val, val_len);
    // ","
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    // value
    CFN_PARAM(cfn) = yaml_str2int_ref(val, val_len);
  }
  
  // find "," and cut val_len
  uint8_t l_sep = find_sep(val, val_len);

  bool eat_comma = true;
  // read values...
  switch (func) {

  case FUNC_OVERRIDE_CHANNEL:
    break;

  case FUNC_TRAINER:
    if (l_sep == 6
        && val[0] == 's'
        && val[1] == 't'
        && val[2] == 'i'
        && val[3] == 'c'
        && val[4] == 'k'
        && val[5] == 's') {
      CFN_CH_INDEX(cfn) = 0;
    } else if (l_sep == 5
               && val[0] == 'c'
               && val[1] == 'h'
               && val[2] == 'a'
               && val[3] == 'n'
               && val[4] == 's') {
      CFN_CH_INDEX(cfn) = MAX_STICKS + 1;
    } else {
      auto stick = analogLookupCanonicalIdx(ADC_INPUT_MAIN, val, l_sep);
      if (stick >= 0) {
        CFN_CH_INDEX(cfn) = stick + 1;
      }
    }
    break;

  case FUNC_RESET:
    if (l_sep == 4
        && val[0] == 'T'
        && val[1] == 'm'
        && val[2] == 'r'
        && val[3] >= '1'
        && val[3] <= '3') {
      CFN_PARAM(cfn) = val[3] - '1';
    } else if (l_sep == 3
               && val[0] == 'A'
               && val[1] == 'l'
               && val[2] == 'l') {
      CFN_PARAM(cfn) = FUNC_RESET_FLIGHT;
    } else if (l_sep == 4
               && val[0] == 'T'
               && val[1] == 'e'
               && val[2] == 'l'
               && val[3] == 'e') {
      CFN_PARAM(cfn) = FUNC_RESET_TELEMETRY;
    } else if (l_sep == 5
             && val[0] == 'T'
             && val[1] == 'r'
             && val[2] == 'i'
             && val[3] == 'm'
             && val[4] == 's') {
      CFN_PARAM(cfn) = FUNC_RESET_TRIMS;
    } else {
      uint32_t sensor = yaml_str2uint(val, l_sep);
      CFN_PARAM(cfn) = sensor + FUNC_RESET_PARAM_FIRST_TELEM;
    }
    break;
      
  case FUNC_VOLUME:
  case FUNC_BACKLIGHT:
  case FUNC_PLAY_VALUE:
    // find "," and cut val_len
    CFN_PARAM_SRC(cfn) = yaml_parse_source(val, l_sep);
    break;

  case FUNC_PLAY_SOUND:
    // find "," and cut val_len
    for (unsigned i=0; i < DIM(_func_sound_lookup); i++) {
      if (!strncmp(_func_sound_lookup[i],val,l_sep)) {
        CFN_PARAM(cfn) = i;
        break;
      }
    }
    break;

  case FUNC_PLAY_TRACK:
  case FUNC_BACKGND_MUSIC:
  case FUNC_PLAY_SCRIPT:
  case FUNC_RGB_LED:
    strncpy(cfn->play.name, val, std::min<uint8_t>(l_sep, LEN_FUNCTION_NAME));
    break;

  case FUNC_SET_TIMER:
    // Tmr1,Tmr2,Tmr3
    if (l_sep >= 4
        && val[0] == 'T'
        && val[1] == 'm'
        && val[2] == 'r'
        && val[3] >= '1'
        && val[3] <= ('1' + MAX_TIMERS)) {

      CFN_TIMER_INDEX(cfn) = val[3] - '1';

      val += 4; val_len -= 4;
      if (val_len == 0 || val[0] != ',') return;
      val++; val_len--;

      CFN_PARAM(cfn) = yaml_str2uint_ref(val, val_len);
      l_sep = 0;
    } else {
      return;
    }
    break;

  case FUNC_SET_FAILSAFE:
    // Int,Ext
    if (l_sep == 3) {
      if (val[0] == 'I'
          && val[1] == 'n'
          && val[2] == 't') {
        CFN_PARAM(cfn) = 0;
      } else if (val[0] == 'E'
                 && val[1] == 'x'
                 && val[2] == 't') {
        CFN_PARAM(cfn) = 1;
      }
    }
    break;

  case FUNC_SET_SCREEN:
  case FUNC_HAPTIC:
  case FUNC_LOGS: // 10th of seconds
    CFN_PARAM(cfn) = yaml_str2uint(val, l_sep);
    break;
#if defined(FUNCTION_SWITCHES)
  case FUNC_PUSH_CUST_SWITCH:
    CFN_CS_INDEX(cfn) = yaml_str2uint_ref(val, val_len); // SW index

    // ","
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    l_sep = find_sep(val, val_len);

    CFN_PARAM(cfn) = yaml_str2int(val, l_sep); // Duration, 10th of seconds
    break;
#endif
  case FUNC_ADJUST_GVAR: {

    CFN_GVAR_INDEX(cfn) = yaml_str2int_ref(val, l_sep);
    if (val_len == 0 || val[0] != ',') return;
    val++; val_len--;

    // find "," and cut val_len
    l_sep = find_sep(val, val_len);

    // parse CFN_GVAR_MODE
    for (unsigned i=0; i < DIM(_adjust_gvar_mode_lookup); i++) {
      if (!strncmp(_adjust_gvar_mode_lookup[i],val,l_sep)) {
        CFN_GVAR_MODE(cfn) = i;
        break;
      }
    }

    val += l_sep; val_len -= l_sep;
    if (val_len == 0 || val[0] != ',') return;
    val++; val_len--;
    // find "," and cut val_len
    l_sep = find_sep(val, val_len);

    // output param
    switch(CFN_GVAR_MODE(cfn)) {
    case FUNC_ADJUST_GVAR_CONSTANT:
    case FUNC_ADJUST_GVAR_INCDEC:
      CFN_PARAM(cfn) = yaml_str2int(val, l_sep);
      break;
    case FUNC_ADJUST_GVAR_SOURCE:
    case FUNC_ADJUST_GVAR_SOURCERAW:
      CFN_PARAM_SRC(cfn) = yaml_parse_source(val, l_sep);
      break;
    case FUNC_ADJUST_GVAR_GVAR: {
      auto gvar = yaml_parse_source(val, l_sep);
      if (gvar.type == SOURCE_TYPE_GVAR) {
        CFN_PARAM(cfn) = gvar.index;
      }
    } break;
    }

  } break;

  default:
    eat_comma = false;
    break;
  }

  // Set 'enabled' to handle old format YAML files
  // Will be updated if enabled flag is actually present
  CFN_ACTIVE(cfn) = 1;

  if (eat_comma) {
    val += l_sep;
    val_len -= l_sep;

    if (val_len == 0 || val[0] != ',')
      return;

    val++; val_len--;
  }

  // Handle old YAML files where only one of active/repeat was present
  bool read_enable_flag = true;
  if (HAS_REPEAT_PARAM(func)) {
    // Check for 2 values to be parsed
    uint8_t l_sep = find_sep(val, val_len);
    if (l_sep == val_len) {
      // only one more value - assume it is repeat
      read_enable_flag = false;
    }
  }

  // Enable param
  // "0/1"
  if (val_len > 0 && read_enable_flag) {
    CFN_ACTIVE(cfn) = (val[0] == '1') ? 1 : 0;
    uint8_t l_sep = find_sep(val, val_len);

    // Skip comma before optional repeat
    val += l_sep;
    val_len -= l_sep;
    if (val_len == 0 || val[0] != ',')
      return;
    val++; val_len--;
  }

  if (HAS_REPEAT_PARAM(func)) {
    if (func == FUNC_PLAY_SCRIPT || func == FUNC_RGB_LED) {
      if (val_len == 2 && val[0] == '1' && val[1] == 'x')
        CFN_PLAY_REPEAT(cfn) = 1;
      else
        CFN_PLAY_REPEAT(cfn) = 0;
    } else if (val_len == 2 && val[0] == '1' && val[1] == 'x') {
      CFN_PLAY_REPEAT(cfn) = 0;
    } else if (val_len == 3 && val[0] == '!' && val[1] == '1' && val[2] == 'x') {
      CFN_PLAY_REPEAT(cfn) = CFN_PLAY_REPEAT_NOSTART;
    } else {
      // repeat time in seconds
      CFN_PLAY_REPEAT(cfn) = yaml_str2uint(val,val_len) / CFN_PLAY_REPEAT_MUL;
    }
  }
}

static bool w_customFn(void* user, uint8_t* data, uint32_t bitoffs,
                       yaml_writer_func wf, void* opaque)
{
  data += bitoffs >> 3UL;
  data -= offsetof(CustomFunctionData, all);

  auto cfn = reinterpret_cast<CustomFunctionData*>(data);
  uint8_t func = CFN_FUNC(cfn);

  const char* str = nullptr;
  bool add_comma = true;
  if (!wf(opaque, "\"", 1)) return false;

  switch (func) {
  case FUNC_OVERRIDE_CHANNEL:
    str = yaml_unsigned2str(CFN_CH_INDEX(cfn)); // CH index
    if (!wf(opaque, str, strlen(str))) return false;
    if (!wf(opaque, ",", 1)) return false;
    str = yaml_signed2str(CFN_PARAM(cfn));    // value
    if (!wf(opaque, str, strlen(str))) return false;
    break;

  case FUNC_TRAINER: {
    int16_t value = CFN_CH_INDEX(cfn);
    switch(value) {
    case 0:
      if (!wf(opaque, "sticks", 6)) return false;
      break;
    case MAX_STICKS + 1:
      if (!wf(opaque, "chans", 5)) return false;
      break;
    default:
      if (value > 0 && value <= MAX_STICKS) {
        str = analogGetCanonicalName(ADC_INPUT_MAIN, value - 1);
        if (str && !wf(opaque, str, strlen(str))) return false;
      }
    }
  } break;

  case FUNC_RESET:
    if (CFN_PARAM(cfn) < FUNC_RESET_PARAM_FIRST_TELEM) {
      // Tmr1,Tmr2,Tmr3,All,Tele, Trims
      str = _func_reset_param_lookup[CFN_PARAM(cfn)];
    } else {
      // sensor index
      str = yaml_unsigned2str(CFN_PARAM(cfn) - FUNC_RESET_PARAM_FIRST_TELEM);
    }
    if (!wf(opaque, str, strlen(str))) return false;
    break;
      
  case FUNC_VOLUME:
  case FUNC_BACKLIGHT:
  case FUNC_PLAY_VALUE:
    if (!yaml_write_source(CFN_PARAM_SRC(cfn), wf, opaque)) return false;
    break;

  case FUNC_PLAY_SOUND:
    // Bp1,Bp2,Bp3,Wrn1,Wrn2,Chee,Rata,Tick,Sirn,Ring,SciF,Robt,Chrp,Tada,Crck,Alrm
    str = _func_sound_lookup[CFN_PARAM(cfn)];
    if (!wf(opaque, str, strlen(str))) return false;
    break;

  case FUNC_PLAY_TRACK:
  case FUNC_BACKGND_MUSIC:
  case FUNC_PLAY_SCRIPT:
  case FUNC_RGB_LED:
    if (!wf(opaque, cfn->play.name, strnlen(cfn->play.name, LEN_FUNCTION_NAME)))
      return false;
    break;

  case FUNC_SET_TIMER:
    // Tmr1,Tmr2,Tmr3
    str = _func_reset_param_lookup[CFN_TIMER_INDEX(cfn)];
    if (!wf(opaque, str, strlen(str))) return false;
    if (!wf(opaque,",",1)) return false;
    str = yaml_unsigned2str(CFN_PARAM(cfn));
    if (!wf(opaque, str, strlen(str))) return false;
    break;

  case FUNC_SET_FAILSAFE:
    // Int,Ext
    str = _func_failsafe_lookup[CFN_PARAM(cfn)];
    if (!wf(opaque, str, strlen(str))) return false;
    break;

#if defined(FUNCTION_SWITCHES)
  case FUNC_PUSH_CUST_SWITCH:
    str = yaml_unsigned2str(CFN_CS_INDEX(cfn)); // SW index
    if (!wf(opaque, str, strlen(str))) return false;
    if (!wf(opaque,",",1)) return false;
    str = yaml_signed2str(CFN_PARAM(cfn)); // Duration
    if (!wf(opaque, str, strlen(str))) return false;
    break;
#endif

  case FUNC_SET_SCREEN:
  case FUNC_HAPTIC:
  case FUNC_LOGS: // 10th of seconds
    str = yaml_unsigned2str(CFN_PARAM(cfn));
    if (!wf(opaque, str, strlen(str))) return false;
    break;

  case FUNC_ADJUST_GVAR:
    str = yaml_unsigned2str(CFN_GVAR_INDEX(cfn)); // GVAR index
    if (!wf(opaque, str, strlen(str))) return false;
    if (!wf(opaque,",",1)) return false;

    // output CFN_GVAR_MODE
    str = _adjust_gvar_mode_lookup[CFN_GVAR_MODE(cfn)];
    if (!wf(opaque, str, strlen(str))) return false;
    if (!wf(opaque,",",1)) return false;    

    // output param
    switch(CFN_GVAR_MODE(cfn)) {
    case FUNC_ADJUST_GVAR_CONSTANT:
    case FUNC_ADJUST_GVAR_INCDEC:
      str = yaml_signed2str(CFN_PARAM(cfn));
      if (!wf(opaque, str, strlen(str))) return false;
      break;
    case FUNC_ADJUST_GVAR_SOURCE:
    case FUNC_ADJUST_GVAR_SOURCERAW:
      if (!yaml_write_source(CFN_PARAM_SRC(cfn), wf, opaque)) return false;
      break;
    case FUNC_ADJUST_GVAR_GVAR:
      if (!yaml_write_source(SourceRef_(SOURCE_TYPE_GVAR, CFN_PARAM(cfn)), wf, opaque)) return false;
      break;
    }
    break;

  default:
    add_comma = false;
    break;
  }

  if (add_comma) {
    // ","
    if (!wf(opaque,",",1)) return false;
  }

  // Enable param
  // "0/1"
  if (!wf(opaque,CFN_ACTIVE(cfn) ? "1":"0",1)) return false;

  if (HAS_REPEAT_PARAM(func)) {
    // ","
    if (!wf(opaque,",",1)) return false;

    if (func == FUNC_PLAY_SCRIPT || func == FUNC_RGB_LED) {
      if (!wf(opaque,(CFN_PLAY_REPEAT(cfn) == 0) ? "On" : "1x",2)) return false;
    } else if (CFN_PLAY_REPEAT(cfn) == 0) {
      // "1x"
      if (!wf(opaque,"1x",2)) return false;
    } else if (CFN_PLAY_REPEAT(cfn) == (int8_t)CFN_PLAY_REPEAT_NOSTART) {
      // "!1x"
      if (!wf(opaque,"!1x",3)) return false;
    } else {
      // repeat time in seconds
      str = yaml_unsigned2str(CFN_PLAY_REPEAT(cfn) * CFN_PLAY_REPEAT_MUL);
      if (!wf(opaque, str, strlen(str))) return false;
    }
  }

  if (!wf(opaque, "\"", 1)) return false;
  return true;
}

#include "switches.h"

static delayval_t timerValue2lsw(uint32_t t)
{
  if (t < 20) {
    return t - 129;
  } else if (t < 600) {
    return t / 5 - 113;
  } else {
    return t / 10 - 53;
  }
}

static void r_logicSw(void* user, uint8_t* data, uint32_t bitoffs,
                      const char* val, uint8_t val_len)
{
  data += bitoffs >> 3UL;
  data -= sizeof(LogicalSwitchData::func);

  // find "," and cut val_len
  uint8_t l_sep = find_sep(val, val_len);

  auto ls = reinterpret_cast<LogicalSwitchData*>(data);
  switch(lswFamily(ls->func)) {
  
  case LS_FAMILY_BOOL:
  case LS_FAMILY_STICKY:
    ls->v1.swtch = yaml_parse_switch(val, l_sep);
    val += l_sep; val_len -= l_sep;
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    ls->v2.swtch = yaml_parse_switch(val, val_len);
    break;

  case LS_FAMILY_EDGE:
    ls->v1.swtch = yaml_parse_switch(val, l_sep);
    val += l_sep; val_len -= l_sep;
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    ls->v2.value = timerValue2lsw(yaml_str2uint_ref(val, val_len));
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    if (val_len == 1 && val[0] == '<') {
      ls->v3 = -1;
    } else if (val_len == 1 && val[0] == '-') {
        ls->v3 = 0;
    } else {
      int16_t t = (int16_t)timerValue2lsw(yaml_str2uint_ref(val, val_len));
      ls->v3 = t - ls->v2.value;
    }
    break;
    
  case LS_FAMILY_COMP:
    ls->v1.source = yaml_parse_source(val, l_sep);
    val += l_sep; val_len -= l_sep;
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    ls->v2.source = yaml_parse_source(val, val_len);
    break;
    
  case LS_FAMILY_TIMER:
    ls->v1.value = timerValue2lsw(yaml_str2uint(val, l_sep));
    val += l_sep; val_len -= l_sep;
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    ls->v2.value = timerValue2lsw(yaml_str2uint(val, val_len));
    break;
    
  default:
    ls->v1.source = yaml_parse_source(val, l_sep);
    val += l_sep; val_len -= l_sep;
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    // TODO?: ls->v1 <= MIXSRC_LAST_CH ? calc100toRESX(ls->v2) : ls->v2
    ls->v2.value = yaml_str2int_ref(val, val_len);
    break;
  }

}


static bool w_logicSw(void* user, uint8_t* data, uint32_t bitoffs,
                      yaml_writer_func wf, void* opaque)
{
  data += bitoffs >> 3UL;
  data -= sizeof(LogicalSwitchData::func);
  if (!wf(opaque,"\"",1)) return false;

  const char* str = nullptr;
  auto ls = reinterpret_cast<LogicalSwitchData*>(data);
  switch(lswFamily(ls->func)) {
  
  case LS_FAMILY_BOOL:
  case LS_FAMILY_STICKY:
    if (!yaml_write_switch(ls->v1.swtch, wf, opaque)) return false;
    if (!wf(opaque,",",1)) return false;
    if (!yaml_write_switch(ls->v2.swtch, wf, opaque)) return false;
    break;

  case LS_FAMILY_EDGE:
    if (!yaml_write_switch(ls->v1.swtch, wf, opaque)) return false;
    if (!wf(opaque,",",1)) return false;
    str = yaml_unsigned2str(lswTimerValue(ls->v2.value));
    if (!wf(opaque,str,strlen(str))) return false;
    if (!wf(opaque,",",1)) return false;
    if (ls->v3 < 0) {
      if (!wf(opaque,"<",1)) return false;
    } else if(ls->v3 == 0) {
      if (!wf(opaque,"-",1)) return false;
    } else {
      str = yaml_unsigned2str(lswTimerValue(ls->v2.value + ls->v3));
      if (!wf(opaque, str, strlen(str))) return false;
    }
    break;
    
  case LS_FAMILY_COMP:
    if (!yaml_write_source(ls->v1.source, wf, opaque)) return false;
    if (!wf(opaque,",",1)) return false;
    if (!yaml_write_source(ls->v2.source, wf, opaque)) return false;
    break;
    
  case LS_FAMILY_TIMER:
    str = yaml_unsigned2str(lswTimerValue(ls->v1.value));
    if (!wf(opaque,str,strlen(str))) return false;
    if (!wf(opaque,",",1)) return false;
    str = yaml_unsigned2str(lswTimerValue(ls->v2.value));
    if (!wf(opaque,str,strlen(str))) return false;
    break;
    
  default:
    if (!yaml_write_source(ls->v1.source, wf, opaque)) return false;
    if (!wf(opaque,",",1)) return false;
    // TODO?: ls->v1 <= MIXSRC_LAST_CH ? calc100toRESX(ls->v2) : ls->v2
    str = yaml_signed2str(ls->v2.value);
    if (!wf(opaque,str,strlen(str))) return false;
    break;
  }

  if (!wf(opaque,"\"",1)) return false;
  return true;
}

static uint32_t r_thrSrc(const YamlNode* node, const char* val, uint8_t val_len)
{
  auto src = yaml_parse_source(val, val_len);

  // Anything but a pot or a channel is the throttle stick, stored as NONE
  if (src.type != SOURCE_TYPE_POT && src.type != SOURCE_TYPE_CHANNEL)
    return 0;

  return packRef(src);
}

static bool w_thrSrc(const YamlNode* node, uint32_t val, yaml_writer_func wf,
                     void* opaque)
{
  return yaml_write_source(throttleSource(unpackRef<SourceRef>(val)), wf, opaque);
}

extern const struct YamlIdStr enum_ModuleType[];

static const struct YamlIdStr enum_old_ModuleType[] = {
  { MODULE_TYPE_FLYSKY_AFHDS2A, "TYPE_FLYSKY" },
  { 0, NULL  }
};

static uint32_t r_moduleType(const YamlNode* node, const char* val, uint8_t val_len)
{
  uint32_t type = yaml_parse_enum(enum_ModuleType, val, val_len);
  if (!type && val_len > 0) {
    type = yaml_parse_enum(enum_old_ModuleType, val, val_len);
  }
  return type;
}

bool w_moduleType(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  const char* str = yaml_output_enum(val, enum_ModuleType);
  return str ? wf(opaque, str, strlen(str)) : true;
}

static const struct YamlIdStr enum_XJT_Subtypes[] = {
  { MODULE_SUBTYPE_PXX1_ACCST_D16, "D16" },
  { MODULE_SUBTYPE_PXX1_ACCST_D8, "D8" },
  { MODULE_SUBTYPE_PXX1_ACCST_LR12, "LR12" },
  { 0, NULL  }
};

static const struct YamlIdStr enum_ISRM_Subtypes[] = {
  { MODULE_SUBTYPE_ISRM_PXX2_ACCESS, "ACCESS" },
  { MODULE_SUBTYPE_ISRM_PXX2_ACCST_D16, "D16" },
  // unused !!!
  // { MODULE_SUBTYPE_ISRM_PXX2_ACCST_LR12, "LR12" },
  // { MODULE_SUBTYPE_ISRM_PXX2_ACCST_D8, "D8" },
  { 0, NULL  }
};

static const struct YamlIdStr enum_R9M_Subtypes[] = {
  { MODULE_SUBTYPE_R9M_FCC, "FCC" },
  { MODULE_SUBTYPE_R9M_EU, "EU" },
  { MODULE_SUBTYPE_R9M_EUPLUS, "EUPLUS" },
  { MODULE_SUBTYPE_R9M_AUPLUS, "AUPLUS" },
  { 0, NULL  }
};

enum ModuleSubtypeFlysky { FLYSKY_SUBTYPE_AFHDS3 = 0, FLYSKY_SUBTYPE_AFHDS2A };

static const struct YamlIdStr enum_FLYSKY_Subtypes[] = {
  { FLYSKY_SUBTYPE_AFHDS2A, "AFHDS2A" },
  { FLYSKY_SUBTYPE_AFHDS3, "AFHDS3" },
  { 0, NULL  }
};

static const struct YamlIdStr enum_PPM_Subtypes[] = {
  { 0, "NOTLM" },
  { 1, "MLINK" },
  { 0, NULL  }
};

static const struct YamlIdStr enum_DSM2_Subtypes[] = {
  { 0, "LP45" },
  { 1, "DSM2" },
  { 2, "DSMX" },
  { 0, NULL  }
};

static void r_modSubtype(void* user, uint8_t* data, uint32_t bitoffs,
                         const char* val, uint8_t val_len)
{
  data += bitoffs >> 3UL;
  data -= offsetof(ModuleData, channelsStart);

  auto md = reinterpret_cast<ModuleData*>(data);
  if (isModuleTypeXJT(md->type)) {
    md->subType = yaml_parse_enum(enum_XJT_Subtypes, val, val_len);
  } else if (isModuleTypeISRM(md->type)) {
    md->subType = yaml_parse_enum(enum_ISRM_Subtypes, val, val_len);
  } else if (isModuleTypeR9MNonAccess(md->type)) {
    md->subType = yaml_parse_enum(enum_R9M_Subtypes, val, val_len);
#if defined(AFHDS3)
  } else if (md->type == MODULE_TYPE_FLYSKY_AFHDS2A) {
    // Flysky sub-types have been converted into separate module types
    auto sub_type = yaml_parse_enum(enum_FLYSKY_Subtypes, val, val_len);
    if (sub_type == FLYSKY_SUBTYPE_AFHDS3)
      md->type = MODULE_TYPE_FLYSKY_AFHDS3;
#endif
  } else if (md->type == MODULE_TYPE_MULTIMODULE) {
#if defined(MULTIMODULE)
    // Read type/subType by the book (see MPM documentation)
    // read "[type],[subtype]"
    uint8_t l_sep = find_sep(val, val_len);

    int type = yaml_str2uint(val, l_sep);
    val += l_sep; val_len -= l_sep;
    if (!val_len || val[0] != ',') return;
    val++; val_len--;
    int subtype = yaml_str2uint(val, val_len);

    // convert to ETX format and write to vars
    if (type > 0) {
      type -= 1; // change to internal 0 based representation
      md->multi.rfProtocol = type;
      md->subType = subtype;
    }
#endif
  } else if (md->type == MODULE_TYPE_DSM2) {
    md->subType = yaml_parse_enum(enum_DSM2_Subtypes, val, val_len);
  } else if (md->type == MODULE_TYPE_PPM) {
    md->subType = yaml_parse_enum(enum_PPM_Subtypes, val, val_len);
  } else {
    md->subType = yaml_str2uint(val, val_len);
  }  
}

static bool w_modSubtype(void* user, uint8_t* data, uint32_t bitoffs,
                         yaml_writer_func wf, void* opaque)
{
  // rfProtocol + subType, depending on the module
  data += bitoffs >> 3UL;
  data -= offsetof(ModuleData, channelsStart);

  const char* str = nullptr;
  auto md = reinterpret_cast<ModuleData*>(data);
  int32_t val = md->subType;
  if (md->type == MODULE_TYPE_XJT_PXX1 || md->type == MODULE_TYPE_XJT_LITE_PXX2) {
    str = yaml_output_enum(val, enum_XJT_Subtypes);
  } else if (md->type == MODULE_TYPE_ISRM_PXX2) {
    str = yaml_output_enum(val, enum_ISRM_Subtypes);
  } else if (md->type == MODULE_TYPE_R9M_PXX1 || md->type == MODULE_TYPE_R9M_LITE_PXX1) {
    str = yaml_output_enum(val, enum_R9M_Subtypes);
  } else if (md->type == MODULE_TYPE_MULTIMODULE) {
#if defined(MULTIMODULE)
    // Use type/subType by the book (see MPM documentation)
    int type = md->multi.rfProtocol + 1;
    int subtype = val;

    // output "[type],[subtype]"
    str = yaml_unsigned2str(type);
    if (!wf(opaque, str, strlen(str))) return false;
    if (!wf(opaque, ",", 1)) return false;
    str = yaml_unsigned2str(subtype);
#endif
  } else if (md->type == MODULE_TYPE_DSM2) {
    str = yaml_output_enum(md->subType, enum_DSM2_Subtypes);
  } else if (md->type == MODULE_TYPE_PPM) {
    str = yaml_output_enum(md->subType, enum_PPM_Subtypes);
  } else if (md->type == MODULE_TYPE_FLYSKY_AFHDS2A) {
    str = yaml_output_enum(FLYSKY_SUBTYPE_AFHDS2A, enum_FLYSKY_Subtypes);
  } else if (md->type == MODULE_TYPE_FLYSKY_AFHDS3) {
    str = yaml_output_enum(FLYSKY_SUBTYPE_AFHDS3, enum_FLYSKY_Subtypes);
  } else {
    str = yaml_unsigned2str(val);
  }

  if (str && !wf(opaque, str, strlen(str)))
    return false;

  return true;
}

static uint32_t r_channelsCount(const YamlNode* node, const char* val, uint8_t val_len)
{
  return yaml_str2int(val,val_len) - 8;
}

bool w_channelsCount(const YamlNode* node, uint32_t val, yaml_writer_func wf, void* opaque)
{
  // offset 8
  int32_t sval = yaml_to_signed(val, node->size) + 8;  
  const char* str = yaml_signed2str(sval);
  return wf(opaque,str,strlen(str));
}

static void r_jitterFilter(void* user, uint8_t* data, uint32_t bitoffs,
                           const char* val, uint8_t val_len)
{
  uint32_t i = yaml_str2uint(val, val_len);
  yaml_put_bits(data, i, bitoffs, 1);
}

static void r_carryTrim(void* user, uint8_t* data, uint32_t bitoffs,
                           const char* val, uint8_t val_len)
{
  int32_t i = yaml_str2int(val, val_len);
  yaml_put_bits(data, i, bitoffs, 8);
}

static void r_rotEncDirection(void* user, uint8_t* data, uint32_t bitoffs,
                           const char* val, uint8_t val_len)
{
  uint32_t i = yaml_str2uint(val, val_len);
  yaml_put_bits(data, i, bitoffs, 2);
}

static void r_telemetryBaudrate(void* user, uint8_t* data, uint32_t bitoffs,
                                const char* val, uint8_t val_len)
{
  uint32_t i = yaml_str2uint(val, val_len);
  yaml_put_bits(data, i, bitoffs, 3);
}

//struct_serialConfig
static const struct YamlIdStr enum_SerialPort[] = {
  {  SP_AUX1, "AUX1"  },
  {  SP_AUX2, "AUX2"  },
  {  SP_VCP, "VCP"  },
  {  0, NULL  }
};

const struct YamlIdStr _old_enum_UartModes[] = {
  {  UART_MODE_NONE, "MODE_NONE"  },
  {  UART_MODE_TELEMETRY_MIRROR, "MODE_TELEMETRY_MIRROR"  },
  {  UART_MODE_TELEMETRY, "MODE_TELEMETRY"  },
  {  UART_MODE_SBUS_TRAINER, "MODE_SBUS_TRAINER"  },
  {  UART_MODE_LUA, "MODE_LUA"  },
  {  0, NULL  }
};

static const struct YamlIdStr enum_UartModes[] = {
  {  UART_MODE_NONE, "NONE"  },
  {  UART_MODE_TELEMETRY_MIRROR, "TELEMETRY_MIRROR"  },
  {  UART_MODE_TELEMETRY, "TELEMETRY_IN"  },
  {  UART_MODE_SBUS_TRAINER, "SBUS_TRAINER"  },
  {  UART_MODE_SBUS_TRAINER_INV, "SBUS_TRAINER_INV"  },
  {  UART_MODE_LUA, "LUA"  },
  {  UART_MODE_CLI, "CLI"  },
  {  UART_MODE_GPS, "GPS"  },
  {  UART_MODE_DEBUG, "DEBUG"  },
  {  UART_MODE_SPACEMOUSE, "SPACEMOUSE"  },
  {  UART_MODE_EXT_MODULE, "EXT_MODULE"  },
  {  0, NULL  }
};

static uint32_t port_read(void* user, const char* val, uint8_t val_len)
{
  (void)user;
  uint32_t port = yaml_parse_enum(enum_SerialPort, val, val_len);
  if (port < MAX_SERIAL_PORTS) return port;

  return -1;
}

static bool port_write(void* user, yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();

  const char* str = yaml_output_enum(idx, enum_SerialPort);
  return str ? wf(opaque, str, strlen(str)) : true;
}

static const struct YamlNode struct_serialConfig[] = {
    YAML_IDX_CUST( "port", port_read, port_write),
    YAML_ENUM( "mode", 4, enum_UartModes, NULL),
    YAML_PADDING( 3 ),
    YAML_UNSIGNED( "power", 1 ),
    YAML_END
};

static void r_serialMode(void* user, uint8_t* data, uint32_t bitoffs,
                         const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);

  auto node = tw->getAttr();
  if (!node || node->tag_len() < 4) return;

  uint8_t port_nr;
  if (node->tag[3] == 'S')
    port_nr = SP_AUX1;
  else if (node->tag[3] == '2')
    port_nr = SP_AUX2;
  else
    return;

  auto m = yaml_parse_enum(_old_enum_UartModes, val, val_len);
  if (!m) return;
  
  auto serialPort = reinterpret_cast<uint32_t*>(data);
  *serialPort = (*serialPort & ~(0xF << port_nr * SERIAL_CONF_BITS_PER_PORT)) |
                (m << port_nr * SERIAL_CONF_BITS_PER_PORT);
}

#if defined(FUNCTION_SWITCHES)

static uint16_t getIdx(void *user)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  return tw->getElmts(1);
}

static void r_cfs_name(void* user, uint8_t* data, uint32_t bitoffs,
                         const char* val, uint8_t val_len)
{
  uint16_t idx = getIdx(user);
  copyToUnTerminated(g_model.customSwitches[idx].name, val);
}

static const struct YamlNode struct_cfsNameConfig[] = {
  YAML_IDX,
  YAML_CUSTOM( "val", r_cfs_name, nullptr),
  YAML_END
};

#if defined(FUNCTION_SWITCHES_RGB_LEDS)
static void r_cfs_on_color_r(void* user, uint8_t* data, uint32_t bitoffs,
                             const char* val, uint8_t val_len)
{
  uint16_t idx = getIdx(user);
  g_model.customSwitches[idx].onColor.r = yaml_str2uint(val, val_len);
}

static void r_cfs_on_color_g(void* user, uint8_t* data, uint32_t bitoffs,
                             const char* val, uint8_t val_len)
{
  uint16_t idx = getIdx(user);
  g_model.customSwitches[idx].onColor.g = yaml_str2uint(val, val_len);
}

static void r_cfs_on_color_b(void* user, uint8_t* data, uint32_t bitoffs,
                             const char* val, uint8_t val_len)
{
  uint16_t idx = getIdx(user);
  g_model.customSwitches[idx].onColor.b = yaml_str2uint(val, val_len);
}

static const struct YamlNode struct_cfsOnColorConfig[] = {
  YAML_IDX,
  YAML_CUSTOM( "r", r_cfs_on_color_r, nullptr),
  YAML_CUSTOM( "g", r_cfs_on_color_g, nullptr),
  YAML_CUSTOM( "b", r_cfs_on_color_b, nullptr),
  YAML_END
};

static void r_cfs_off_color_r(void* user, uint8_t* data, uint32_t bitoffs,
                             const char* val, uint8_t val_len)
{
  uint16_t idx = getIdx(user);
  g_model.customSwitches[idx].offColor.r = yaml_str2uint(val, val_len);
}

static void r_cfs_off_color_g(void* user, uint8_t* data, uint32_t bitoffs,
                             const char* val, uint8_t val_len)
{
  uint16_t idx = getIdx(user);
  g_model.customSwitches[idx].offColor.g = yaml_str2uint(val, val_len);
}

static void r_cfs_off_color_b(void* user, uint8_t* data, uint32_t bitoffs,
                             const char* val, uint8_t val_len)
{
  uint16_t idx = getIdx(user);
  g_model.customSwitches[idx].offColor.b = yaml_str2uint(val, val_len);
}

static const struct YamlNode struct_cfsOffColorConfig[] = {
  YAML_IDX,
  YAML_CUSTOM( "r", r_cfs_off_color_r, nullptr),
  YAML_CUSTOM( "g", r_cfs_off_color_g, nullptr),
  YAML_CUSTOM( "b", r_cfs_off_color_b, nullptr),
  YAML_END
};
#endif

static uint32_t cfs_idx_read(void* user, const char* val, uint8_t val_len)
{
  return switchGetCustomSwitchIdx(switchLookupIdx(val, val_len));
}

static bool cfs_idx_write(void* user, yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();

  const char* str = switchGetDefaultName(switchGetSwitchFromCustomIdx(idx));
  return str ? wf(opaque, str, strlen(str)) : true;
}

static const struct YamlNode struct_cfsGroupOn[] {
  YAML_IDX,
  YAML_UNSIGNED( "v", 1 ),
  YAML_END,
};

#if NUM_FUNCTIONS_SWITCHES > 6
#define NUM_CFS_FOR_CONVERSION  6
#else
#define NUM_CFS_FOR_CONVERSION  NUM_FUNCTIONS_SWITCHES
#endif

static void r_functionSwitchConfig(void* user, uint8_t* data, uint32_t bitoffs,
                        const char* val, uint8_t val_len)
{
  uint32_t v = yaml_str2uint(val, val_len);
  for (int i = 0; i < NUM_CFS_FOR_CONVERSION; i += 1) {
    g_model.customSwitches[i].type = (SwitchConfig)bfGet<uint16_t>(v, 2 * i, 2);
  }
}

static void r_functionSwitchStartConfig(void* user, uint8_t* data, uint32_t bitoffs,
                        const char* val, uint8_t val_len)
{
  uint32_t v = yaml_str2uint(val, val_len);
  for (int i = 0; i < NUM_CFS_FOR_CONVERSION; i += 1) {
    uint8_t b = bfGet<uint16_t>(v, 2 * i, 2);
    if (b < 2) b ^= 1;  // Swap On & Off
    g_model.customSwitches[i].start = (fsStartPositionType)b;
  }
}

static void r_functionSwitchGroup(void* user, uint8_t* data, uint32_t bitoffs,
                        const char* val, uint8_t val_len)
{
  uint32_t v = yaml_str2uint(val, val_len);
  for (int i = 0; i < NUM_CFS_FOR_CONVERSION; i += 1) {
    g_model.customSwitches[i].group = bfGet<uint16_t>(v, 2 * i, 2);
  }
  for (int i = 0; i <= 3; i += 1) {
    g_model.cfsSetGroupAlwaysOn(i, bfGet<uint16_t>(v, 2 * 6 + i, 1));
  }
}

static void r_functionSwitchLogicalState(void* user, uint8_t* data, uint32_t bitoffs,
                        const char* val, uint8_t val_len)
{
  uint32_t v = yaml_str2uint(val, val_len);
  for (int i = 0; i < NUM_CFS_FOR_CONVERSION; i += 1) {
    g_model.customSwitches[i].state = bfGet<uint16_t>(v, 1 * i, 1);
  }
}

bool cfsGroupIsActive(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();
  return idx > 0 && idx <= NUM_FUNCTIONS_GROUPS;
}
#endif

bool switchIsActive(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  uint16_t idx = tw->getElmts();
  return idx < switchGetMaxAllSwitches();
}

bool isAlwaysActive(void* user, uint8_t* data, uint32_t bitoffs)
{
  return true;
}

// Handle User Data save / load

bool userdata_is_active(void* user, uint8_t* data, uint32_t bitoffs)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  return g_model.hasUserData(tw->getElmts());
}

// val_len wraps for a true length > 255, but val is always NUL-terminated
// at its real end, so strlen(val) recovers the true length whenever it's
// >= val_len. Only a true length > 255 with an embedded NUL can still
// truncate - a pre-existing limit of the shared uint8_t val_len param.
static size_t userdata_val_len(const char* val, uint8_t val_len)
{
  size_t real_len = strlen(val);
  return real_len > val_len ? real_len : val_len;
}

void r_userdata_key(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto ud = g_model.getOrCreateUserData(tw->getElmts(1));
  if (ud) ud->key.assign(val, userdata_val_len(val, val_len));
}

bool w_userdata_key(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto ud = g_model.getUserData(tw->getElmts(1));
  if (!ud) return false;
  return yaml_output_string(ud->key.c_str(), ud->key.size(), wf, opaque, true);
}

const struct YamlIdStr enum_UDType[] = {
  { UD_INT, "INT" },
  { UD_FLOAT, "FLOAT" },
  { UD_STRING, "STRING" },
  { 0, NULL  }
};

void r_userdata_type(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto ud = g_model.getUserData(tw->getElmts(1));
  if (ud) {
    ud->type = (UDType)yaml_parse_enum(enum_UDType, val, val_len);
  } else {
    TRACE("Bad model YAML - userData 'type' defined before 'key'");
  }
}

bool w_userdata_type(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto ud = g_model.getUserData(tw->getElmts(1));
  if (!ud) return false;
  const char* s = yaml_output_enum(ud->type, enum_UDType);
  return wf(opaque, s, strlen(s));
}

void r_userdata_value(void* user, uint8_t* data, uint32_t bitoffs,
                 const char* val, uint8_t val_len)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto ud = g_model.getUserData(tw->getElmts(1));
  if (ud) {
    ud->value.assign(val, userdata_val_len(val, val_len));
  } else {
    TRACE("Bad model YAML - userData 'value' defined before 'key'");
  }
}

bool w_userdata_value(void* user, uint8_t* data, uint32_t bitoffs,
                 yaml_writer_func wf, void* opaque)
{
  auto tw = reinterpret_cast<YamlTreeWalker*>(user);
  auto ud = g_model.getUserData(tw->getElmts(1));
  if (!ud) return false;
  return yaml_output_string(ud->value.c_str(), ud->value.size(), wf, opaque, true);
}
