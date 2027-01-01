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

#pragma once

#include <stdint.h>

//
// Structured source reference (replaces MixSources enum in storage)
//
// 16 bits: type(5) + inverted(1) + modifier(2) + index(8)
//
//  - type:     what it is (telemetry sensor, channel, ...)
//  - index:    which one (sensor number, channel number, ...)
//  - flags:    inverted or not, for every type
//  - modifier: how it is read; the meaning depends on the type. Always 0
//              for the types without modifiers.
//
// Outside of the stored data (Lua, widget options, loops over all sources),
// index and modifier are combined into one number, the position. See
// SourceRef_() and position().
//

enum SourceType : uint8_t {
  SOURCE_TYPE_NONE = 0,
  SOURCE_TYPE_INPUT,          // Input lines (0..MAX_INPUTS-1)
  SOURCE_TYPE_LUA,            // Lua script outputs
  SOURCE_TYPE_STICK,          // Semantic sticks (0..MAX_STICKS-1)
  SOURCE_TYPE_POT,            // Pots and sliders (0..MAX_POTS-1)
  SOURCE_TYPE_IMU,            // Tilt X/Y
  SOURCE_TYPE_SPACEMOUSE,     // Spacemouse A-F
  SOURCE_TYPE_MIN,            // MIN constant
  SOURCE_TYPE_MAX,            // MAX constant
  SOURCE_TYPE_HELI,           // CYC1/2/3
  SOURCE_TYPE_TRIM,           // Trim values (0..MAX_TRIMS-1)
  SOURCE_TYPE_SWITCH,         // Physical switches (0..MAX_SWITCHES-1)
  SOURCE_TYPE_CUSTOM_SWITCH_GROUP, // Function switch groups
  SOURCE_TYPE_LOGICAL_SWITCH, // Logical switches (0..MAX_LOGICAL_SWITCHES-1)
  SOURCE_TYPE_TRAINER,        // Trainer channels
  SOURCE_TYPE_CHANNEL,        // Output channels (0..MAX_OUTPUT_CHANNELS-1)
  SOURCE_TYPE_GVAR,           // Global variables (0..MAX_GVARS-1)
  SOURCE_TYPE_TX_VOLTAGE,
  SOURCE_TYPE_TX_TIME,
  SOURCE_TYPE_TX_GPS,
  SOURCE_TYPE_TIMER,          // Timers (0..MAX_TIMERS-1)
  SOURCE_TYPE_TELEMETRY,      // Telemetry sensors, modifier: TelemetryModifier
  SOURCE_TYPE_LIGHT,          // Luminosity sensor
  SOURCE_TYPE_TX_BATTERY,     // TX battery current/power (TxBatterySource)
  SOURCE_TYPE_VOICE,          // Voice control sensor (VoiceSource)
  SOURCE_TYPE_LAST
};

// SOURCE_TYPE_IMU indexes
enum ImuSource : uint8_t {
  IMU_TILT_X = 0,
  IMU_TILT_Y,
  IMU_G_FORCE,
  IMU_SOURCE_COUNT
};

// SOURCE_TYPE_TX_BATTERY indexes
enum TxBatterySource : uint8_t {
  TX_BATTERY_CURRENT = 0,
  TX_BATTERY_POWER,
  TX_BATTERY_SOURCE_COUNT
};

// SOURCE_TYPE_VOICE indexes
enum VoiceSource : uint8_t {
  VOICE_VGR = 0,
  VOICE_VFL,
  VOICE_SOURCE_COUNT
};

// Bitmask for allowed source types
typedef uint32_t SourceTypeMask;
#define SRC_TYPE_BIT(t) (1u << (t))

// Common source type masks
#define SRCMASK_NONE         SRC_TYPE_BIT(SOURCE_TYPE_NONE)
#define SRCMASK_ALL          0xFFFFFFFFu
#define SRCMASK_INPUT        (SRCMASK_ALL & ~(SRC_TYPE_BIT(SOURCE_TYPE_INPUT) | SRC_TYPE_BIT(SOURCE_TYPE_LUA)))
#define SRCMASK_THROUGH_CH   (SRCMASK_ALL & ~(SRC_TYPE_BIT(SOURCE_TYPE_GVAR) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_TX_VOLTAGE) | SRC_TYPE_BIT(SOURCE_TYPE_TX_TIME) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_TX_GPS) | SRC_TYPE_BIT(SOURCE_TYPE_TIMER) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_TELEMETRY) | SRC_TYPE_BIT(SOURCE_TYPE_LIGHT) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_TX_BATTERY)))
#define SRCMASK_THROUGH_SWITCH (SRC_TYPE_BIT(SOURCE_TYPE_NONE) | SRC_TYPE_BIT(SOURCE_TYPE_INPUT) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_LUA) | SRC_TYPE_BIT(SOURCE_TYPE_STICK) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_POT) | SRC_TYPE_BIT(SOURCE_TYPE_IMU) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_SPACEMOUSE) | SRC_TYPE_BIT(SOURCE_TYPE_MIN) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_MAX) | SRC_TYPE_BIT(SOURCE_TYPE_HELI) | \
                              SRC_TYPE_BIT(SOURCE_TYPE_TRIM) | SRC_TYPE_BIT(SOURCE_TYPE_SWITCH))

// Bitmask for allowed switch types
typedef uint32_t SwitchTypeMask;
#define SW_TYPE_BIT(t) (1u << (t))

#define SWMASK_ALL           0xFFFFFFFFu
#define SWMASK_IN_MIXES      SWMASK_ALL  // TODO: restrict if needed
#define SWMASK_LOGICAL_AND   (SW_TYPE_BIT(SWITCH_TYPE_NONE) | SW_TYPE_BIT(SWITCH_TYPE_LOGICAL))

enum SourceFlags : uint8_t {
  SOURCE_FLAG_NONE     = 0,
  SOURCE_FLAG_INVERTED = (1 << 0),  // Negate the source value (replaces negative srcRaw)
};

// Modifiers of SOURCE_TYPE_TELEMETRY
enum TelemetryModifier : uint8_t {
  TELEM_VALUE = 0,
  TELEM_MIN,
  TELEM_MAX,
  TELEM_MODIFIER_COUNT
};

constexpr uint8_t sourceModifierCount(uint8_t type)
{
  return type == SOURCE_TYPE_TELEMETRY ? (uint8_t)TELEM_MODIFIER_COUNT : 1;
}

#define SOURCE_TYPE_BITS        5
#define SOURCE_MODIFIER_BITS    2
#define SOURCE_INDEX_BITS       8

static_assert(SOURCE_TYPE_LAST <= (1 << SOURCE_TYPE_BITS), "too many source types");
static_assert(TELEM_MODIFIER_COUNT <= (1 << SOURCE_MODIFIER_BITS), "too many modifiers");

struct SourceRef {
  uint16_t type : SOURCE_TYPE_BITS;          // SourceType
  uint16_t flags : 1;                        // SourceFlags
  uint16_t modifier : SOURCE_MODIFIER_BITS;  // depends on the type
  uint16_t index : SOURCE_INDEX_BITS;        // Index within the type (0-based)

  bool isNone() const { return type == SOURCE_TYPE_NONE; }
  bool isInverted() const { return flags & SOURCE_FLAG_INVERTED; }

  void clear() { type = SOURCE_TYPE_NONE; flags = 0; modifier = 0; index = 0; }

  // Index and modifier as one number, in the order used by the menus and Lua
  constexpr uint16_t position() const {
    return index * sourceModifierCount(type) + modifier;
  }

  // Number used by Lua and widget options: type in the high byte so any
  // non-NONE source is >= 0x01000000, distinguishable from legacy 10-bit
  // MIXSRC values (0-1023). Not the stored form.
  constexpr uint32_t toUint32() const {
    return (uint32_t)position() | ((uint32_t)flags << 16) | ((uint32_t)type << 24);
  }
  static constexpr SourceRef fromUint32(uint32_t v);

  constexpr bool operator==(const SourceRef& other) const {
    return type == other.type && flags == other.flags &&
           modifier == other.modifier && index == other.index;
  }
  constexpr bool operator!=(const SourceRef& other) const { return !(*this == other); }
  bool operator<(const SourceRef& other) const {
    if (type != other.type) return type < other.type;
    return position() < other.position();
  }
};

static_assert(sizeof(SourceRef) == 2, "SourceRef must be 16 bits");

// Factory function, use instead of constructor to keep SourceRef POD.
// Values that do not fit give a NONE source, never another valid one.
constexpr SourceRef SourceRef_(uint8_t type, uint16_t position, uint8_t flags = 0) {
  uint16_t count = sourceModifierCount(type);
  uint16_t index = position / count;
  if (type >= SOURCE_TYPE_LAST || index >= (1 << SOURCE_INDEX_BITS) ||
      (flags & ~SOURCE_FLAG_INVERTED))
    return SourceRef{};
  SourceRef ref = {};
  ref.type = type;
  ref.flags = flags;
  ref.modifier = position % count;
  ref.index = index;
  return ref;
}

constexpr SourceRef TelemetryRef_(uint8_t sensor, uint8_t modifier = TELEM_VALUE,
                                  uint8_t flags = 0) {
  return SourceRef_(SOURCE_TYPE_TELEMETRY, sensor * TELEM_MODIFIER_COUNT + modifier, flags);
}

constexpr SourceRef SourceRef::fromUint32(uint32_t v) {
  return SourceRef_((v >> 24) & 0xFF, v & 0xFFFF, (v >> 16) & 0xFF);
}

//
// Value-or-source (replaces SourceNumVal 11-bit packed field)
//
// Used for MixData.weight, MixData.offset, ExpoData.weight, ExpoData.offset,
// and CurveRef.value: fields that can hold either a numeric value or a
// source reference.
//
// 16 bits: isSource(1) + value(15), or
//          isSource(1) + type(5) + inverted(1) + index and modifier(9)
//
// The modifier only takes room for the types that have one, so the largest
// index depends on the type: 127 for telemetry, 255 for all others.
//
#define VOS_VALUE_MIN           (-16384)
#define VOS_VALUE_MAX           16383
#define VOS_MODIFIER_BITS(type) (sourceModifierCount(type) > 1 ? SOURCE_MODIFIER_BITS : 0)

struct ValueOrSource {
#if defined(YAML_GENERATOR)
  uint16_t raw;  // read and written by custom functions only
#else
  union {
    struct {
      uint16_t isSource : 1;  // 0 = numeric value, 1 = source reference
      int16_t value : 15;     // numeric value (only valid when isSource=0)
    };
    struct {
      uint16_t : 1;
      uint16_t srcType : SOURCE_TYPE_BITS;  // only valid when isSource=1
      uint16_t srcFlags : 1;
      uint16_t srcIndex : 9;                // modifier in the low bits, if any
    };
    uint16_t raw;
  };

  // Access as numeric value
  int16_t numericValue() const { return value; }

  bool operator==(const ValueOrSource& other) const { return raw == other.raw; }
  bool operator!=(const ValueOrSource& other) const { return raw != other.raw; }
  // Limited to what fits, so that a number from a script does not wrap around
  void setNumeric(int16_t v) {
    isSource = 0;
    value = v < VOS_VALUE_MIN ? VOS_VALUE_MIN : (v > VOS_VALUE_MAX ? VOS_VALUE_MAX : v);
  }

  // Access as source reference
  SourceRef toSourceRef() const {
    SourceRef ref = {};
    if (isSource) {
      const uint8_t bits = VOS_MODIFIER_BITS(srcType);
      const uint8_t modifier = srcIndex & ((1 << bits) - 1);
      if (srcType >= SOURCE_TYPE_LAST || modifier >= sourceModifierCount(srcType))
        return ref;
      ref.type = srcType;
      ref.flags = srcFlags;
      ref.modifier = modifier;
      ref.index = srcIndex >> bits;
    }
    return ref;
  }

  // A source that does not fit gives a NONE source, never another valid one
  void setSource(const SourceRef& ref) {
    const uint8_t bits = VOS_MODIFIER_BITS(ref.type);
    const uint16_t packed = (ref.index << bits) | ref.modifier;
    raw = 0;
    isSource = 1;
    if (packed < (1 << 9)) {
      srcType = ref.type;
      srcFlags = ref.flags;
      srcIndex = packed;
    }
  }

  void clear() { raw = 0; }
#endif
};

static_assert(sizeof(ValueOrSource) == 2, "ValueOrSource must be 16 bits");

//
// Structured switch reference (replaces SwitchSources enum in storage)
//
// 16 bits: type(4) + inverted(1) + modifier(3) + index(8)
//
// Same idea as SourceRef: the index is the switch, trim or pot, the modifier
// is the position of the switch, the direction of the trim, or the position
// of the multipos.
//

enum SwitchRefType : uint8_t {
  SWITCH_TYPE_NONE = 0,
  SWITCH_TYPE_SWITCH,         // Physical switches, modifier: up, middle, down
  SWITCH_TYPE_MULTIPOS,       // Multipos pots, modifier: position
  SWITCH_TYPE_TRIM,           // Trims, modifier: direction
  SWITCH_TYPE_LOGICAL,        // Logical switches (0..MAX_LOGICAL_SWITCHES-1)
  SWITCH_TYPE_ON,             // Always ON
  SWITCH_TYPE_ONE,            // ON for one cycle
  SWITCH_TYPE_FLIGHT_MODE,    // Flight mode active
  SWITCH_TYPE_TELEMETRY,      // Telemetry streaming
  SWITCH_TYPE_SENSOR,         // Sensor active
  SWITCH_TYPE_RADIO_ACTIVITY, // Radio activity
  SWITCH_TYPE_TRAINER,        // Trainer connected
  SWITCH_TYPE_LAST
};

enum SwitchRefFlags : uint8_t {
  SWITCH_FLAG_NONE     = 0,
  SWITCH_FLAG_INVERTED = (1 << 0),  // Invert the switch state (replaces negative swtch)
};

#define SWITCH_MODIFIERS_SWITCH     3  // up, middle, down
#define SWITCH_MODIFIERS_TRIM       2  // down/left, up/right
#define SWITCH_MODIFIERS_MULTIPOS   6  // XPOTS_MULTIPOS_COUNT

constexpr uint8_t switchModifierCount(uint8_t type)
{
  return type == SWITCH_TYPE_SWITCH     ? SWITCH_MODIFIERS_SWITCH
         : type == SWITCH_TYPE_TRIM     ? SWITCH_MODIFIERS_TRIM
         : type == SWITCH_TYPE_MULTIPOS ? SWITCH_MODIFIERS_MULTIPOS
                                        : 1;
}

#define SWITCH_TYPE_BITS        4
#define SWITCH_MODIFIER_BITS    3
#define SWITCH_INDEX_BITS       8

static_assert(SWITCH_TYPE_LAST <= (1 << SWITCH_TYPE_BITS), "too many switch types");
static_assert(SWITCH_MODIFIERS_MULTIPOS <= (1 << SWITCH_MODIFIER_BITS), "too many modifiers");

struct SwitchRef {
  uint16_t type : SWITCH_TYPE_BITS;          // SwitchRefType
  uint16_t flags : 1;                        // SwitchRefFlags
  uint16_t modifier : SWITCH_MODIFIER_BITS;  // depends on the type
  uint16_t index : SWITCH_INDEX_BITS;        // Index within the type (0-based)

  bool isNone() const { return type == SWITCH_TYPE_NONE; }
  bool isInverted() const { return flags & SWITCH_FLAG_INVERTED; }

  void clear() { type = SWITCH_TYPE_NONE; flags = 0; modifier = 0; index = 0; }

  // Index and modifier as one number, in the order used by the menus and Lua
  constexpr uint16_t position() const {
    return index * switchModifierCount(type) + modifier;
  }

  // Number used by Lua and widget options (same layout as SourceRef)
  constexpr uint32_t toUint32() const {
    return (uint32_t)position() | ((uint32_t)flags << 16) | ((uint32_t)type << 24);
  }
  static constexpr SwitchRef fromUint32(uint32_t v);

  constexpr bool operator==(const SwitchRef& other) const {
    return type == other.type && flags == other.flags &&
           modifier == other.modifier && index == other.index;
  }
  constexpr bool operator!=(const SwitchRef& other) const { return !(*this == other); }
};

static_assert(sizeof(SwitchRef) == 2, "SwitchRef must be 16 bits");

// The last index is never used: it stands for a switch that does not exist
#define SWITCH_INDEX_INVALID    ((1 << SWITCH_INDEX_BITS) - 1)
#define SWITCH_TYPE_INVALID     ((1 << SWITCH_TYPE_BITS) - 1)

static_assert(SWITCH_TYPE_LAST <= SWITCH_TYPE_INVALID, "no room for the invalid type");

// Factory function, use instead of constructor to keep SwitchRef POD.
// Values that do not fit give a switch that does not exist, which is never on.
// It must not be NONE: a mix without a switch is always active.
constexpr SwitchRef SwitchRef_(uint8_t type, uint16_t position, uint8_t flags = 0) {
  uint16_t count = switchModifierCount(type);
  uint16_t index = position / count;
  SwitchRef ref = {};
  ref.flags = flags & SWITCH_FLAG_INVERTED;
  if (type >= SWITCH_TYPE_LAST || (flags & ~SWITCH_FLAG_INVERTED)) {
    ref.type = SWITCH_TYPE_INVALID;
    ref.index = SWITCH_INDEX_INVALID;
    return ref;
  }
  ref.type = type;
  if (index >= SWITCH_INDEX_INVALID) {
    ref.index = SWITCH_INDEX_INVALID;
    return ref;
  }
  ref.modifier = position % count;
  ref.index = index;
  return ref;
}

constexpr SwitchRef SwitchRef::fromUint32(uint32_t v) {
  return SwitchRef_((v >> 24) & 0xFF, v & 0xFFFF, (v >> 16) & 0xFF);
}
