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

#include "edgetx.h"
#include "pulses/afhds3.h"
#include "pulses/modules_helpers.h"
#include "telemetry/crossfire.h"

#define RT_IMAGE_LAYOUT_ERROR \
  "RT image layout changed: run tools/generate-rt-image.sh"

#define RT_IMAGE_FIELD(type, field, offset, size)                        \
  static_assert(offsetof(type, field) == offset, RT_IMAGE_LAYOUT_ERROR); \
  static_assert(sizeof(type::field) == size, RT_IMAGE_LAYOUT_ERROR)

// The first power of 2 that does not fit into the field is stored as 0
#define RT_IMAGE_BITS(type, field, width)               \
  static_assert(                                        \
      [] {                                              \
        type d{};                                       \
        int n = 0;                                      \
        do d.field = 1u << n;                           \
        while (d.field && ++n < 32);                    \
        return n;                                       \
      }() == width,                                     \
      RT_IMAGE_LAYOUT_ERROR)

namespace rtif
{

// Functions for the rules in rt_image_rules.txt. A constant that is used here
// needs a const line there.

static bool absMax(int v, int max) { return v >= -max && v <= max; }

static bool functionParamsOk(const CustomFunctionData& d)
{
  switch (d.func) {
    case FUNC_OVERRIDE_CHANNEL:
      return d.all.param < MAX_OUTPUT_CHANNELS;
    case FUNC_SET_TIMER:
      return d.all.param < MAX_TIMERS;
    case FUNC_ADJUST_GVAR:
      if (d.all.param >= MAX_GVARS) return false;
      // stored without a limit, a larger value would select a flight mode
      if (d.all.mode == FUNC_ADJUST_GVAR_CONSTANT)
        return absMax(d.all.val, GVAR_MAX);
      if (d.all.mode == FUNC_ADJUST_GVAR_GVAR)
        return d.all.val >= 0 && d.all.val < MAX_GVARS;
      return true;
    case FUNC_PUSH_CUST_SWITCH:
      return d.all.param < DATA_FUNCTION_SWITCHES;
    default:
      return true;
  }
}

// Only for modules whose driver uses the number of channels as a length. The
// range may go beyond the last channel: Companion can store such a model.
static bool moduleChannelsOk(const ModuleData& d)
{
  int max;
  switch (d.type) {
    case MODULE_TYPE_PPM:
    case MODULE_TYPE_FLYSKY_AFHDS2A:
    case MODULE_TYPE_FLYSKY_AFHDS3:
      max = maxChannelsModules_M8[d.type];
      break;
    case MODULE_TYPE_ISRM_PXX2:
    case MODULE_TYPE_R9M_PXX2:
    case MODULE_TYPE_R9M_LITE_PXX2:
    case MODULE_TYPE_R9M_LITE_PRO_PXX2:
    case MODULE_TYPE_XJT_LITE_PXX2:
      max = maxChannelsModules_M8[MODULE_TYPE_ISRM_PXX2];
      break;
    default:
      return true;
  }
  return d.channelsCount >= -8 && d.channelsCount <= max;
}

static bool crsfBaudrateOk(unsigned v) { return v < DIM(CROSSFIRE_BAUDRATES); }

static bool phyModeOk(unsigned v) { return v <= afhds3::PHYMODE_MAX; }

static bool serialPortsOk(uint32_t v)
{
  for (; v; v >>= SERIAL_CONF_BITS_PER_PORT) {
    if ((v & SERIAL_CONF_MODE_MASK) >= UART_MODE_COUNT) return false;
  }
  return true;
}

static bool isFormula(const TelemetrySensor& d, int formula)
{
  return d.type == TELEM_TYPE_CALCULATED && d.formula == formula;
}

static uint32_t crc32AddByte(uint32_t crc, uint8_t byte)
{
  // 4 bits at a time: a small table
  static const uint32_t table[16] = {
      0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4,
      0x4DB26158, 0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C,
      0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C,
  };
  crc ^= byte;
  crc = (crc >> 4) ^ table[crc & 15];
  return (crc >> 4) ^ table[crc & 15];
}

uint32_t crc32Add(uint32_t crc, const void* data, size_t size)
{
  auto p = (const uint8_t*)data;
  while (size--) crc = crc32AddByte(crc, *p++);
  return crc;
}

static uint32_t crc32AddZeros(uint32_t crc, size_t size)
{
  while (size--) crc = crc32AddByte(crc, 0);
  return crc;
}

#include "rtif/rt_image_gen.inc"

int rtImageValidate(const ModelCoreData& image)
{
  int offset = checkModelCoreData(image);
  if (offset >= 0) return offset;

  // the points of all curves share one array
  int points = 0;
  for (int i = 0; i < MAX_CURVES; i++) {
    const CurveHeader& curve = image.curves[i];
    int count = 5 + curve.points;
    points += count;
    // the x values of all points between the first and the last one
    if (curve.type == CURVE_TYPE_CUSTOM) points += count - 2;
    if (points > MAX_CURVE_POINTS)
      return offsetof(ModelCoreData, curves) + i * sizeof(CurveHeader);
  }
  return -1;
}

int rtImageValidate(const RadioCoreData& image)
{
  return checkRadioCoreData(image);
}

uint32_t rtImageCrc(const ModelCoreData& image)
{
  return ~crcModelCoreData(0xFFFFFFFF, image);
}

uint32_t rtImageCrc(const RadioCoreData& image)
{
  return ~crcRadioCoreData(0xFFFFFFFF, image);
}

#if defined(RTIF_ROLE_RT)
bool isSameSensor(TelemetrySensor a, TelemetrySensor b)
{
  maskTelemetrySensor(a);
  maskTelemetrySensor(b);
  memcpy(a.label, b.label, sizeof(a.label));
  return !memcmp(&a, &b, sizeof(a));
}
#else
// Bits for the sources up to the last channel
class SourceSet {
 public:
  bool has(int source) const
  {
    source = abs(source);
    return source < COUNT && sources[source];
  }
  void add(int source)
  {
    source = abs(source);
    if (source == MIXSRC_NONE || source >= COUNT || sources[source]) return;
    sources[source] = true;
    changed = true;
  }
  void addValue(uint16_t raw)
  {
    SourceNumVal v;
    v.rawValue = raw;
    if (v.isSource) add(v.value);
  }
  bool grown()
  {
    const bool result = changed;
    changed = false;
    return result;
  }

 private:
  static constexpr int COUNT = MIXSRC_LAST_CH + 1;
  bool sources[COUNT] = {};
  bool changed = false;
};

// Another stick is the source, directly or through an input. An input that also
// has the source of the throttle does not count.
static bool isOtherStick(const ModelData& data, int source, int throttle)
{
  source = abs(source);
  if (source >= MIXSRC_FIRST_STICK && source <= MIXSRC_LAST_STICK)
    return source != throttle;
  if (source < MIXSRC_FIRST_INPUT || source > MIXSRC_LAST_INPUT) return false;
  bool other = false;
  for (const auto& line : data.expoData) {
    if (!EXPO_VALID(&line) || line.chn != source - MIXSRC_FIRST_INPUT) continue;
    const int stick = abs(line.srcRaw);
    if (stick == throttle) return false;
    if (stick >= MIXSRC_FIRST_STICK && stick <= MIXSRC_LAST_STICK) other = true;
  }
  return other;
}

// Adds the channels that a stick or pot controls
static void addThrottleChannels(const ModelData& data, int throttle,
                                SourceSet& channels)
{
  // The first line of a channel tells what it is for: an elevator with a
  // compensation of the throttle is not a throttle channel
  bool seen[MAX_OUTPUT_CHANNELS] = {};
  bool other[MAX_OUTPUT_CHANNELS] = {};
  for (const auto& line : data.mixData) {
    if (!line.srcRaw || seen[line.destCh]) continue;
    seen[line.destCh] = true;
    other[line.destCh] = isOtherStick(data, line.srcRaw, throttle);
  }

  SourceSet carriers;  // of the position of the stick or pot
  carriers.add(throttle);
  while (carriers.grown()) {
    for (const auto& line : data.expoData)
      if (EXPO_VALID(&line) && carriers.has(line.srcRaw))
        carriers.add(MIXSRC_FIRST_INPUT + line.chn);
    for (const auto& line : data.mixData)
      if (!other[line.destCh] && carriers.has(line.srcRaw))
        carriers.add(MIXSRC_FIRST_CH + line.destCh);
    // Only a loaded script knows which of its inputs are numbers
    for (int i = 0; i < MAX_SCRIPTS; i++)
      for (const auto& input : data.scriptsData[i].inputs)
        if (carriers.has(input.value))
          for (int j = 0; j < MAX_SCRIPT_OUTPUTS; j++)
            carriers.add(MIXSRC_FIRST_LUA + i * MAX_SCRIPT_OUTPUTS + j);
  }
  for (int i = MIXSRC_FIRST_CH; i <= MIXSRC_LAST_CH; i++)
    if (carriers.has(i)) channels.add(i);
}

uint64_t luaThrottleOutputs(const ModelData& data)
{
  const int throttle = throttleSource2Source(data.thrTraceSrc);
  SourceSet chain;
  if (throttle >= MIXSRC_FIRST_CH)
    chain.add(throttle);
  else
    addThrottleChannels(data, throttle, chain);

  while (chain.grown()) {
    for (const auto& line : data.mixData) {
      if (!line.srcRaw || !chain.has(MIXSRC_FIRST_CH + line.destCh)) continue;
      chain.add(line.srcRaw);
      chain.addValue(line.weight);
      chain.addValue(line.offset);
    }
    for (const auto& line : data.expoData) {
      if (!EXPO_VALID(&line) || !chain.has(MIXSRC_FIRST_INPUT + line.chn))
        continue;
      chain.add(line.srcRaw);
      chain.addValue(line.weight);
      chain.addValue(line.offset);
    }
  }

  uint64_t outputs = 0;
  for (int i = 0; i < MAX_SCRIPTS * MAX_SCRIPT_OUTPUTS; i++)
    if (chain.has(MIXSRC_FIRST_LUA + i)) outputs |= 1ull << i;
  return outputs;
}

void rtImageSetFlexSwitches(RadioCoreData& image)
{
  for (int i = 0; i < DATA_FLEX_SWITCHES; i++)
    image.flexSwitchInputs[i] =
        i < MAX_FLEX_SWITCHES ? switchGetFlexConfig_raw(i) : 0xFF;
}
#endif

#if defined(RTIF_ROLE_UI)
void rtImageFieldName(char (&name)[FIELD_NAME_SIZE], bool isModel,
                      uint16_t offset)
{
  const FieldName* f = isModel ? namesModelCoreData : namesRadioCoreData;
  const FieldName* end =
      isModel ? std::end(namesModelCoreData) : std::end(namesRadioCoreData);
  while (f + 1 < end && f[1].offset <= offset) f++;
  if (f->elementSize)
    snprintf(name, sizeof(name), "%s[%d]", f->name,
             (offset - f->offset) / f->elementSize);
  else
    snprintf(name, sizeof(name), "%s", f->name);
}
#endif

}  // namespace rtif
