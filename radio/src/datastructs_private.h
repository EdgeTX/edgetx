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

#include <inttypes.h>
#include "board.h"
#include "dataconstants.h"
#include "hal/led_driver.h"
#include "definitions.h"
#include "edgetx_types.h"
#include "globals.h"
#include "serial.h"
#include "usb_joystick.h"
#include "input_mapping.h"
#include "debug.h"
#include "bitfield.h"

#if defined(DATA_COLORLCD)
#include "datastructs_screen.h"
#include "quick_menu_def.h"
#endif

#include <string>

#if defined(PCBTARANIS)
  #define N_TARANIS_FIELD(x)
  #define TARANIS_FIELD(x) x;
#else
  #define N_TARANIS_FIELD(x) x;
  #define TARANIS_FIELD(x)
#endif

#if defined(PCBX9E)
  #define TARANIS_PCBX9E_FIELD(x)       x;
#else
  #define TARANIS_PCBX9E_FIELD(x)
#endif

#if defined(DATA_CURR_MODEL)
  #define N_HORUS_FIELD(x) x;
  #define HORUS_FIELD(x)
#else
  #define N_HORUS_FIELD(x)
  #define HORUS_FIELD(x) x;
#endif

#include "storage/yaml/yaml_defs.h"

PACK(union SourceNumVal {
  struct {
    int16_t value:11;
    uint16_t isSource:1;
  };
  uint16_t rawValue:12;
});

// Inverted sources are stored negated, so every source must fit the signed
// 11-bit value. This also covers ExpoData::srcRaw and LogicalSwitchData::v1,
// and B&W edits output limit sources through this field.
static_assert(INPUTSRC_LAST <= (1 << 10) - 1,
              "Sources no longer fit in SourceNumVal");

// MixData::srcRaw and the radio settings sources are signed 10-bit fields,
// which only hold sources up to MIXSRC_LAST
static_assert(MIXSRC_LAST <= (1 << 9) - 1,
              "Mix sources no longer fit in 10-bit source fields");

inline uint16_t makeSourceNumVal(int16_t val, bool isSource = false)
{
  SourceNumVal v;
  v.value = val;
  v.isSource = isSource;
  return v.rawValue;
}

// Value or source for output limits (0.1% units, range does not fit SourceNumVal)
PACK(union LimitNumVal {
  struct {
    int16_t value:11;
    uint16_t isSource:1;
  };
  uint16_t rawValue:12;
});

static_assert(INPUTSRC_LAST <= (1 << 10) - 1,
              "Sources no longer fit in LimitNumVal");

inline uint16_t makeLimitNumVal(int16_t val, bool isSource = false)
{
  LimitNumVal v;
  v.value = val;
  v.isSource = isSource;
  return v.rawValue;
}

// Conversion for Lua API, numeric limits reach +/-1500 so sources start at 2048
constexpr int LIMIT_LUA_SRC_BASE = 2048;

inline int limitNumValToLuaInt(uint16_t val, int numOffset)
{
  LimitNumVal v;
  v.rawValue = val;
  if (!v.isSource) return v.value + numOffset;
  return v.value + ((v.value < 0) ? -LIMIT_LUA_SRC_BASE : LIMIT_LUA_SRC_BASE);
}

inline uint16_t luaIntToLimitNumVal(int val, int numOffset)
{
  if (val >= LIMIT_LUA_SRC_BASE)
    return makeLimitNumVal(val - LIMIT_LUA_SRC_BASE, true);
  if (val <= -LIMIT_LUA_SRC_BASE)
    return makeLimitNumVal(val + LIMIT_LUA_SRC_BASE, true);
  return makeLimitNumVal(val - numOffset);
}

// Conversion for Lua API
inline int sourceNumValToLuaInt(uint16_t val)
{
  SourceNumVal v;
  v.rawValue = val;
  return v.value + ((v.isSource) ? ((v.value < 0) ? -1024 : 1024) : 0);
}

inline uint16_t luaIntToSourceNumval(int val)
{
  SourceNumVal v;
  if (val >= 1024) {
    v.isSource = true;
    v.value = val - 1024;
  } else if (val <= -1024) {
    v.isSource = true;
    v.value = val + 1024;
  } else {
    v.isSource = false;
    v.value = val;
  }
  return v.rawValue;
}

/*
 * Mixer structure
 */

PACK(struct CurveRef {
  uint16_t type:4;
  uint16_t value:12 CUST(r_sourceNumVal,w_sourceNumVal);
});

PACK(struct MixData {
  uint16_t destCh:5;
  int16_t  srcRaw:10 CUST(r_mixSrcRawEx,w_mixSrcRawEx); // srcRaw=0 means not used
  uint16_t carryTrim:1;
  uint16_t mixWarn:2;       // mixer warning
  uint16_t mltpx:2 ENUM(MixerMultiplex);
  uint16_t delayPrec:1;
  uint16_t speedPrec:1;
  uint16_t flightModes:9 CUST(r_flightModes, w_flightModes);
  uint16_t spare:1 SKIP;
  uint32_t weight:12 CUST(r_sourceNumVal,w_sourceNumVal);
  uint32_t offset:12 CUST(r_sourceNumVal,w_sourceNumVal);
  uint32_t delayUp:8;
  int16_t  swtch:10 CUST(r_swtchSrc,w_swtchSrc);
  uint16_t spare3:6 SKIP;
  CurveRef curve;
  uint8_t  delayDown;
  uint8_t  speedUp;
  uint8_t  speedDown;
  CUST_ATTR(name, r_name, w_name);
});

/*
 * Expo/Input structure
 */

PACK(struct ExpoData {
  uint16_t mode:2;
  uint16_t scale:14;
  uint32_t flightModes:9 CUST(r_flightModes, w_flightModes);
  int32_t  srcRaw:11 ENUM(MixSources) CUST(r_mixSrcRawEx,w_mixSrcRawEx);
  uint32_t weight:12 CUST(r_sourceNumVal,w_sourceNumVal);
  // r_carryTrim writes at its own offset, keep it just before trimSource
  CUST_ATTR(carryTrim, r_carryTrim, nullptr); //pre 2.9
  int32_t  trimSource:6;
  uint32_t offset:12 CUST(r_sourceNumVal,w_sourceNumVal);
  int32_t  swtch:10 CUST(r_swtchSrc,w_swtchSrc);
  uint32_t spare3:4 SKIP;
  CurveRef curve;
  uint8_t  chn:5;
  uint8_t  spare:3 SKIP;
  CUST_ATTR(name, r_name, w_name);
});

/*
 * Limit structure
 */

PACK(struct LimitData {
  uint32_t min:12 CUST(r_limitNumVal,w_limitNumVal);
  uint32_t max:12 CUST(r_limitNumVal,w_limitNumVal);
  int32_t ppmCenter:10; // TODO can be reduced to 8 bits
  uint16_t offset:12 CUST(r_limitNumVal,w_limitNumVal);
  uint16_t symetrical:1;
  uint16_t revert:1;
  int8_t curve;
  CUST_ATTR(name, r_name, w_name);
});

/*
 * LogicalSwitch structure
 */

PACK(struct LogicalSwitchData {
  uint8_t  func ENUM(LogicalSwitchesFunctions);
  CUST_ATTR(def,r_logicSw,w_logicSw);
  int32_t  v1:11 SKIP;
  int32_t  v3:10 SKIP;
  int32_t  andsw:10 CUST(r_swtchSrc,w_swtchSrc);
  uint32_t lsPersist:1;
  uint8_t  lsState:1;
  uint8_t  spare:7 SKIP;
  int16_t  v2 SKIP;
  uint8_t  delay;
  uint8_t  duration;
});

/*
 * SpecialFunction structure
 */

PACK(struct CustomFunctionData {
  int16_t  swtch:10 CUST(r_swtchSrc,w_swtchSrc);
  uint16_t func:6 ENUM(Functions); // TODO: 6 bits for Functions?
  CUST_ATTR(def,r_customFn,w_customFn);
  PACK(union {
    PACK(struct {
      char name[LEN_FUNCTION_NAME];  // file played by the function
    }) play;

    PACK(struct {
      int16_t val;
      uint8_t mode;
      uint8_t param;
      int32_t val2;
    }) all;

    PACK(struct {
      int32_t val1;
      int32_t val2;
    }) clear;
  }) NAME(fp) SKIP;
  uint8_t active : 1 SKIP;
  int8_t repeat:7 SKIP;

  bool isEmpty() const
  {
    return swtch == 0;
  }
});

/*
 * FlightMode structure
 */

PACK(struct trim_t {
  int16_t  value:11;
  uint16_t mode:5;
});

PACK(struct FlightModeData {
  trim_t trim[MAX_TRIMS];
  CUST_ATTR(name, r_name, w_name);
  // swtch of phase[0] is not used
  int16_t swtch:10 ENUM(SwitchSources) CUST(r_swtchSrc,w_swtchSrc);
  int16_t spare:6 SKIP;
  uint8_t fadeIn;
  uint8_t fadeOut;
  gvar_t gvars[MAX_GVARS] FUNC(gvar_is_active);
});

/*
 * Curve structure
 */

PACK(struct CurveHeader {
  uint8_t type:1;
  uint8_t smooth:1;
  int8_t  points:6;   // describes number of points - 5
  CUST_ATTR(name, r_name, w_name);
});

/*
 * GVar structure
 */

PACK(struct GVarData {
  CUST_ATTR(name, r_name, w_name);
  uint32_t min:12;
  uint32_t max:12;
  uint32_t popup:1;
  uint32_t prec:1;
  uint32_t unit:2;
  uint32_t spare:4 SKIP;
});

/*
 * Timer structure
 */

PACK(struct TimerData {
  uint32_t start:22;
  int32_t  swtch:10 CUST(r_swtchSrc,w_swtchSrc);
  int32_t  value:22;
  uint32_t mode:3 ENUM(TimerModes);
  uint32_t countdownBeep:2;
  uint32_t minuteBeep:1;
  uint32_t persistent:2;
  int32_t  countdownStart:2;
  uint8_t  showElapsed:1;
  uint8_t  extraHaptic:1;
  uint8_t  spare:6 SKIP;
  CUST_ATTR(name, r_name, w_name);
});

/*
 * Swash Ring structure
 */

PACK(struct SwashRingData {
  uint8_t   type ENUM(SwashType);
  uint8_t   value;
  uint8_t   collectiveSource CUST(r_mixSrcRaw,w_mixSrcRaw);
  uint8_t   aileronSource CUST(r_mixSrcRaw,w_mixSrcRaw);
  uint8_t   elevatorSource CUST(r_mixSrcRaw,w_mixSrcRaw);
  int8_t    collectiveWeight;
  int8_t    aileronWeight;
  int8_t    elevatorWeight;
});

#if MAX_SCRIPTS > 0
union ScriptDataInput {
  int16_t value;
  source_t source CUST(r_mixSrcRaw,w_mixSrcRaw);
} FUNC(select_script_input);

PACK(struct ScriptData {
  char            file[LEN_SCRIPT_FILENAME];
  char            name[LEN_SCRIPT_NAME];
  ScriptDataInput inputs[MAX_SCRIPT_INPUTS];
});
#endif

/*
 * Frsky Telemetry structure (legacy read-only)
 */
PACK(struct RssiAlarmData {
  // int8_t disabled:1;
  CUST_ATTR(disabled,r_rssiDisabled,nullptr);
  // int8_t warning:6; + 45
  CUST_ATTR(warning,r_rssiWarning,nullptr);
  // int8_t critical:6; + 42
  CUST_ATTR(critical,r_rssiCritical,nullptr);
});

PACK(struct RFAlarmData {
  int8_t warning;
  int8_t critical;
});

typedef int16_t ls_telemetry_value_t;

#if !defined(DATA_COLORLCD)
PACK(struct FrSkyBarData {
  source_t source CUST(r_mixSrcRaw,w_mixSrcRaw);
  ls_telemetry_value_t barMin;           // minimum for bar display
  ls_telemetry_value_t barMax;           // ditto for max display (would usually = ratio)
});

// This is used to be able to use
// custom read/write functions in
// an array made of typdef'ed literal types
// (YAML generator)
#if defined(YAML_GENERATOR)
PACK(struct LineDataSource {
  source_t val CUST(r_mixSrcRaw,w_mixSrcRaw);
});
PACK(struct FrSkyLineData {
  LineDataSource sources[NUM_LINE_ITEMS];
});
#else
// This here is the real structure used at run-time
PACK(struct FrSkyLineData {
  source_t sources[NUM_LINE_ITEMS];
});
#endif

#if defined(PCBTARANIS)
PACK(struct TelemetryScriptData {
  char    file[LEN_SCRIPT_FILENAME];
  int16_t inputs[MAX_TELEM_SCRIPT_INPUTS];
});
#endif

#if defined(YAML_GENERATOR)
union TelemetryScreenData_u {
  FrSkyBarData  bars[4];
  FrSkyLineData lines[4];
#if defined(PCBTARANIS)
  TelemetryScriptData script;
#endif
};
PACK(struct TelemetryScreenData {
  CUST_ATTR(type,r_tele_screen_type,w_tele_screen_type);
  TelemetryScreenData_u u FUNC(select_tele_screen_data);
});
#else
union TelemetryScreenData {
  FrSkyBarData  bars[4];
  FrSkyLineData lines[4];
#if defined(PCBTARANIS)
  TelemetryScriptData script;
#endif
} FUNC(select_tele_screen_data);
#endif

#endif

PACK(struct VarioData {
  uint8_t source:7 CUST(r_tele_sensor,w_tele_sensor); // telemetry sensor idx + 1
  uint8_t centerSilent:1;
  int8_t  centerMax;
  int8_t  centerMin;
  int8_t  min;
  int8_t  max;
});

/*
 * Telemetry Sensor structure
 */

#define TELEMETRY_ENDPOINT_NONE    0xFF
#define TELEMETRY_ENDPOINT_SPORT   0x07

// Calculated sensor source: sensor index or GVar
// (see TELEM_CALC_SRC_GV1 in telemetry/telemetry_sensors.h)
#if defined(YAML_GENERATOR)
PACK(struct CalcSensorSource {
  int8_t val CUST(r_calcSource,w_calcSource);
});
#endif

PACK(struct TelemetrySensor {
  union {
    uint16_t id;  // data identifier, for FrSky we can reuse existing ones.
                  // Source unit is derived from type.
    uint16_t persistentValue;
  } NAME(id1) FUNC(select_id1);
  union {
    PACK(struct {
      uint8_t physID:5;
      uint8_t rxIndex:3; // 1 bit for module index, 2 bits for receiver index
    }) frskyInstance;
    uint8_t instance;
    uint8_t formula ENUM(TelemetrySensorFormula);
  } NAME(id2) FUNC(select_id2);
  // user defined label, also set by the telemetry; a sensor without it is free
  char label[TELEM_LABEL_LEN];
  uint8_t  subId;
  uint8_t  type:1 ENUM(TelemetrySensorType); // 0=custom / 1=calculated
                   // user can choose what unit to display each value in
  uint8_t  spare1:1 SKIP;
  uint8_t  unit:6;
  uint8_t  prec:2;
  uint8_t  autoOffset:1;
  uint8_t  filter:1;
  uint8_t  logs:1;
  uint8_t  persistent:1;
  uint8_t  onlyPositive:1;
  uint8_t  spare2:1 SKIP;
  union {
    PACK(struct {
      uint16_t ratio;
      int16_t  offset;
    }) custom;
    PACK(struct {
      uint8_t source;
      uint8_t index;
      uint16_t spare SKIP;
    }) cell;
    PACK(struct {
#if defined(YAML_GENERATOR)
      CalcSensorSource sources[4];
#else
      int8_t sources[4];
#endif
    }) calc;
    PACK(struct {
      uint8_t source;
      uint8_t spare[3] SKIP;
    }) consumption;
    PACK(struct {
      uint8_t gps;
      uint8_t alt;
      uint16_t spare SKIP;
    }) dist;
    uint32_t param;
  } NAME(cfg) FUNC(select_sensor_cfg);
  void init(const char *label, uint8_t unit=UNIT_RAW, uint8_t prec=0);
  void init(uint16_t id);
  bool isAvailable() const;
  bool isOfflineFresh() const;
  int32_t getValue(int32_t value, uint8_t unit, uint8_t prec) const;
  bool isConfigurable() const;
  bool isPrecConfigurable() const;
  int32_t getPrecMultiplier() const;
  int32_t getPrecDivisor() const;
  bool isSameInstance(TelemetryProtocol protocol, uint8_t instance);
});

/*
 * Trainer module structure
 */

PACK(struct TrainerModuleData {
  uint8_t mode CUST(r_trainerMode,w_trainerMode);
  uint8_t channelsStart;
  int8_t  channelsCount; // 0=8 channels
  int8_t frameLength;
  int8_t  delay:6;
  uint8_t pulsePol:1;
  uint8_t spare2:1 SKIP;
});

/*
 * Module structure
 */

PACK(struct PpmModule {
  int8_t  delay:6;
  uint8_t pulsePol:1;
  uint8_t outputType:1;    // false = open drain, true = push pull
  int8_t  frameLength;
});

PACK(struct ModuleData {
  // antennaMode stays unconditional as boards differing on EXTERNAL_ANTENNA share
  // generated YAML descriptors.
  uint8_t type:6 ENUM(ModuleType) CUST(r_moduleType, w_moduleType);
  int8_t  antennaMode:2 ENUM(AntennaModes);
  CUST_ATTR(subType,r_modSubtype,w_modSubtype);
  uint8_t channelsStart;
  int8_t  channelsCount CUST(r_channelsCount,w_channelsCount); // 0=8 channels
  uint8_t failsafeMode:4 ENUM(FailsafeModes);  // only 3 bits used
  uint8_t subType:4 SKIP;

  union {
    uint8_t raw[PXX2_MAX_RECEIVERS_PER_MODULE * PXX2_LEN_RX_NAME + 1];
    PpmModule ppm;
    struct {
      uint8_t rfProtocol SKIP;
      uint8_t disableTelemetry:1;
      uint8_t disableMapping:1;
      uint8_t autoBindMode:1;
      uint8_t lowPowerMode:1;
      uint8_t receiverTelemetryOff:1;
      uint8_t receiverHigherChannels:1;
      uint8_t spare:2 SKIP;
      int8_t optionValue;
    } multi;
    struct {
      uint8_t power:2;                  // 0=10 mW, 1=100 mW, 2=500 mW, 3=1W
      uint8_t spare1:2 SKIP;
      uint8_t receiverTelemetryOff:1;     // false = receiver telem enabled
      uint8_t receiverHigherChannels:1;  // false = pwm out 1-8, true 9-16
      uint8_t spare2:2 SKIP;
      uint8_t spare3 SKIP;
    } pxx;
    struct {
      uint8_t spare1:6 SKIP;
      uint8_t noninverted:1;
      uint8_t spare2:1 SKIP;
      int8_t refreshRate;  // definition as framelength for ppm (* 5 + 225 = time in 1/10 ms)
    } sbus;
    struct {
      uint8_t receivers:7; // 4 bits spare
      uint8_t racingMode:1;
      // set by the PXX2 telemetry
      char receiverName[PXX2_MAX_RECEIVERS_PER_MODULE][PXX2_LEN_RX_NAME];
    } pxx2;
    struct {
      uint8_t rx_id[4];
      uint8_t mode:3;
      uint8_t rfPower:1;
      uint8_t reserved:4;
      uint8_t rx_freq[2];

      void setDefault() {
        rx_id[0] = rx_id[1] = rx_id[2] = rx_id[3] = 0;
        mode = 3;
        rfPower = 0;
        rx_freq[0] = 50;
        rx_freq[1] = 0;
      }
    } flysky;
    struct {
      uint8_t emi:2;
      uint8_t telemetry:1;
      uint8_t phyMode:3;
      uint8_t reserved:2;
      uint8_t rfPower;
    } afhds3;
    struct {
      uint8_t raw12bits:1;
      uint8_t telemetryBaudrate:3;
      uint8_t spare1:4 SKIP;
    } ghost;
    PACK(struct {
      uint8_t telemetryBaudrate:3;
      uint8_t crsfArmingMode:1;
      uint8_t spare2:4 SKIP;
      int16_t crsfArmingTrigger:10 CUST(r_swtchSrc,w_swtchSrc);
      int16_t spare3:6;
    }) crsf;
    struct {
      uint8_t flags;
      uint8_t enableAETR : 1;
    } dsmp;
  } NAME(mod) FUNC(select_mod_type);

  inline uint8_t getChannelsCount() const
  {
    return channelsCount + 8;
  }
});

/*
 * Model structure
 */

#if LEN_BITMAP_NAME > 0
#define MODEL_HEADER_BITMAP_FIELD      char bitmap[LEN_BITMAP_NAME];
#else
#define MODEL_HEADER_BITMAP_FIELD
#endif


PACK(struct ModelHeader {
  char      name[LEN_MODEL_NAME]; // must be first for eeLoadModelName
  uint8_t   modelId[NUM_MODULES];
  MODEL_HEADER_BITMAP_FIELD
#if defined(STORAGE_MODELSLIST)
  char      labels[LABELS_LENGTH + 1];  // alow null terminator
#endif
});

// The same keys in a model file; ModelData has the name, the picture and the
// labels.
PACK(struct ModelCoreHeader {
  CUST_ATTR(name, r_name, w_name);
  uint8_t   modelId[NUM_MODULES];
#if LEN_BITMAP_NAME > 0
  CUST_ATTR(bitmap, r_modelBitmap, w_modelBitmap);
#endif
#if defined(STORAGE_MODELSLIST)
  CUST_ATTR(labels, r_modelLabels, w_modelLabels);
#endif
});

// 2 bits per switch, max 32 switches
static_assert(sizeof(swconfig_t) >= (MAX_SWITCHES * 2 + 7) / 8,
              "MAX_SWITCHES must fit swconfig_t");

static_assert(sizeof(swarnstate_t) >= (MAX_SWITCHES * 2 + 7) / 8,
              "MAX_SWITCHES must fit swarnstate_t");

// pot config: 4 bits per pot
static_assert(sizeof(potconfig_t) * 8 >= ((MAX_POTS - 1) / 4) + 1,
              "MAX_POTS must fit potconfig_t");

// pot warning enabled: 1 bit per pot
static_assert(sizeof(potwarnen_t) * 8 >= MAX_POTS,
              "MAX_POTS must fit potwarnen_t");

#if defined(PCBX9D) || defined(PCBX9DP) || defined(PCBX9E)
  // telemetry sensor idx + 1
  #define TOPBAR_DATA \
    uint8_t voltsSource CUST(r_tele_sensor,w_tele_sensor); \
    uint8_t altitudeSource CUST(r_tele_sensor,w_tele_sensor);
#else
  #define TOPBAR_DATA
#endif

struct RGBLedColor {
  uint8_t r;
  uint8_t g;
  uint8_t b;

  uint32_t getColor() {
    return ((r << 16) + (g << 8) + b);
  }

  void setColor(uint32_t color) {
    r = color >> 16;
    g = color >> 8;
    b = color;
  }
};

#if defined(DATA_FUNCTION_SWITCHES)
enum booleanEnum {
  BOOL_OFF,
  BOOL_ON
};

PACK(struct customSwitch {
  CUST_IDX(sw, cfs_idx_read, cfs_idx_write);
  CUST_ATTR(name, r_name, w_name);
  uint8_t type:3 ENUM(SwitchConfig);
#if DATA_FUNCTION_SWITCH_GROUPS > 3
  uint8_t group:3;
#else
  uint8_t group:2;
#endif
  uint8_t start:2 ENUM(fsStartPositionType);
  uint8_t state:1;
#if defined(DATA_FUNCTION_SWITCHES_RGB_LEDS)
  uint8_t onColorLuaOverride:1 ENUM(booleanEnum);
  uint8_t offColorLuaOverride:1 ENUM(booleanEnum);
#if DATA_FUNCTION_SWITCH_GROUPS > 3
  uint8_t spare:5 SKIP;
#else
  uint8_t spare:6 SKIP;
#endif
  // used by the driver of the LEDs
  RGBLedColor onColor FUNC(isAlwaysActive);
  RGBLedColor offColor FUNC(isAlwaysActive);
#else
#if DATA_FUNCTION_SWITCH_GROUPS > 3
  uint8_t spare:7 SKIP;
#endif
#endif
});
#endif

#if defined(DATA_FUNCTION_SWITCHES)
#if defined(DATA_SPLIT)
  #define CFS_IS_ACTIVE cfsIsActive
#else
  #define CFS_IS_ACTIVE isAlwaysActive
#endif
#if defined(DATA_FUNCTION_SWITCHES_RGB_LEDS)
  #define FUNCTION_SWITCHS_RGB_LEDS_FIELDS \
    CUST_ARRAY(functionSwitchLedONColor, struct_cfsOnColorConfig, NUM_FUNCTIONS_SWITCHES, nullptr); \
    CUST_ARRAY(functionSwitchLedOFFColor, struct_cfsOffColorConfig, NUM_FUNCTIONS_SWITCHES, nullptr);
#else
  #define FUNCTION_SWITCHS_RGB_LEDS_FIELDS
#endif
  #define FUNCTION_SWITCHS_FIELDS \
    CUST_ATTR(functionSwitchConfig, r_functionSwitchConfig, nullptr); \
    CUST_ATTR(functionSwitchGroup, r_functionSwitchGroup, nullptr); \
    CUST_ATTR(functionSwitchStartConfig, r_functionSwitchStartConfig, nullptr); \
    CUST_ATTR(functionSwitchLogicalState, r_functionSwitchLogicalState, nullptr); \
    CUST_ARRAY(switchNames, struct_cfsNameConfig, NUM_FUNCTIONS_SWITCHES, nullptr); \
    FUNCTION_SWITCHS_RGB_LEDS_FIELDS \
    customSwitch customSwitches[DATA_FUNCTION_SWITCHES] FUNC(CFS_IS_ACTIVE) NO_IDX; \
    uint8_t cfsGroupOn ARRAY(1, struct_cfsGroupOn, cfsGroupIsActive); \
    uint8_t sfPushState SKIP;
#else
  #define FUNCTION_SWITCHS_FIELDS
#endif

PACK(struct PartialModel {
  CUST_ATTR(semver,nullptr,w_semver);
  ModelHeader header;
  ModuleData moduleData[NUM_MODULES];
});

/*
 * USB Joystick channel structure
 */

PACK(struct USBJoystickChData {
  uint8_t mode:3 ENUM(USBJoystickCh);
  uint8_t inversion:1;
  uint8_t param:4;
  uint8_t btn_num:5;
  uint8_t switch_npos:3;

#if defined(USBJ_EX)
  uint8_t btnCount() {
    // Use one less joystick button for 2POS and 3POS switches for Companion mode
    if ((param == USBJOYS_BTN_MODE_COMPANION) && (switch_npos > 0) && (switch_npos < 3))
      return switch_npos;
    return switch_npos + 1;
  }
  uint8_t lastBtnNumNoCLip() {
    uint8_t last = btn_num + switch_npos;
    // Use one less joystick button for 2POS and 3POS switches for Companion mode
    if ((param == USBJOYS_BTN_MODE_COMPANION) && (switch_npos > 0) && (switch_npos < 3)) last -= 1;
    return last;
  }
  uint8_t lastBtnNum() {
    uint8_t last = lastBtnNumNoCLip();
    if (last >= USBJ_BUTTON_SIZE) {
      last = USBJ_BUTTON_SIZE - 1;
    }
    return last;
  }
#endif
});

// Key/Value data for Lua scripts
enum UDType {
  UD_INT,
  UD_FLOAT,
  UD_STRING,
};
struct UserData {
#if defined(YAML_GENERATOR)
  CUST_ATTR(key, r_userdata_key, w_userdata_key);
  CUST_ATTR(type, r_userdata_type, w_userdata_type);
  CUST_ATTR(value, r_userdata_value, w_userdata_value);
#else
  std::string key;
  UDType type = UD_STRING;
  std::string value;
  UserData() = default;
  UserData(const char* k, const char* v, UDType t) { key = k; value = v; type = t; }
#endif
};

#if defined(DATA_SPLIT)
/*
 * Lua script outputs while the UI, which runs the scripts, does not send them
 */

enum LuaFallbackMode {
  LUA_FALLBACK_HOLD,   // keep the last output
  LUA_FALLBACK_VALUE,  // use the value below
};

PACK(struct LuaFallbackData {
  int16_t  value:12;
  uint16_t mode:1 ENUM(LuaFallbackMode);
  uint16_t spare:3 SKIP;
});

PACK(struct ScriptFallbackData {
  LuaFallbackData outputs[MAX_SCRIPT_OUTPUTS];
});

PACK(struct ModelDataSplitExt {
  ScriptFallbackData scripts[MAX_SCRIPTS];
});
#endif

// Settings for the mixer, the modules, the telemetry, the trainer and the
// functions. What only the user interface and Lua use belongs to ModelData,
// with a few exceptions that have a comment.
PACK(struct ModelCoreData {
  CUST_ATTR(semver,nullptr,w_semver);
  ModelCoreHeader header FUNC(header_is_active);

  TimerData timers[MAX_TIMERS] FUNC(named_is_active);
  uint8_t   telemetryProtocol:3;
  uint8_t   thrTrim:1;            // Enable Throttle Trim
  uint8_t   noGlobalFunctions:1;  // only read to set radioGFDisabled
  uint8_t   ignoreSensorIds:1;
  uint8_t   extendedLimits:1;
  uint8_t   extendedTrims:1;
  int8_t    trimInc:3;            // Trim Increments
  uint8_t   thrTrimSw:3;
  uint8_t   jitterFilter:2 ENUM(ModelOverridableEnable);
  uint8_t   usbMode:3 ENUM(ModelUsbMode);
  uint8_t   throttleReversed:1;
  uint8_t   disableTelemetryWarning:1;
#if defined(DATA_HATS_MODE)
  uint8_t   hatsMode:2 ENUM(HatsMode);
#else
  uint8_t   spare1:2 SKIP;
#endif
  uint8_t   spare2:1 SKIP;  // padding to 8-bit aligment
  BeepANACenter beepANACenter;
  MixData   mixData[MAX_MIXERS] FUNC(named_is_active) NO_IDX;
  LimitData limitData[MAX_OUTPUT_CHANNELS] FUNC(named_is_active);
  ExpoData  expoData[MAX_EXPOS] FUNC(named_is_active) NO_IDX;

  CurveHeader curves[MAX_CURVES] FUNC(named_is_active);
  int8_t    points[MAX_CURVE_POINTS];

  LogicalSwitchData logicalSw[MAX_LOGICAL_SWITCHES];
  CustomFunctionData customFn[MAX_SPECIAL_FUNCTIONS] FUNC(cfn_is_active);
  SwashRingData swashR FUNC(swash_is_active);
  FlightModeData flightModeData[MAX_FLIGHT_MODES] FUNC(fmd_is_active);

  uint8_t thrTraceSrc CUST(r_thrSrc,w_thrSrc);

  GVarData gvars[MAX_GVARS] FUNC(named_is_active);

  uint8_t rssiSource CUST(r_tele_sensor,w_tele_sensor);

#if defined(YAML_GENERATOR)
  RssiAlarmData rssiAlarms;
#endif
  RFAlarmData rfAlarms;

  ModuleData moduleData[NUM_MODULES];
  int16_t failsafeChannels[MAX_OUTPUT_CHANNELS];
  TrainerModuleData trainerData;

  char modelRegistrationID[PXX2_LEN_REGISTRATION_ID];  // used by the PXX2 protocol

  FUNCTION_SWITCHS_FIELDS

  uint8_t getThrottleStickTrimSource() const
  {
    // Makes Throttle the default (=0)
    auto thr = inputMappingGetThrottle();
    if (thrTrimSw == 0) {
      return MIXSRC_FIRST_TRIM + thr;
    } else if (thrTrimSw == thr) {
      return MIXSRC_FIRST_TRIM;
    } else {
      return MIXSRC_FIRST_TRIM + thrTrimSw;
    }
  }

  void setThrottleStickTrimSource(int16_t src)
  {
    auto thr = inputMappingGetThrottle();
    if (src == MIXSRC_FIRST_TRIM + thr) {
      thrTrimSw = 0;
    } else if (src == MIXSRC_FIRST_TRIM) {
      thrTrimSw = thr;
    } else {
      thrTrimSw = src - MIXSRC_FIRST_TRIM;
    }
  }

  uint8_t usbJoystickExtMode:1;
  uint8_t usbJoystickIfMode:3 ENUM(USBJoystickIfMode);
  uint8_t usbJoystickCircularCut:4;
  USBJoystickChData usbJoystickCh[USBJ_MAX_JOYSTICK_CHANNELS];

#if defined(DATA_SPLIT)
  ModelDataSplitExt splitExt;
#endif

  // Tabs control (model settings) of what the mixer and the functions use, see
  // ModelData for the others
  uint8_t radioGFDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t modelHeliDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t modelSFDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t   spare3:2 SKIP;  // padding to 8-bit aligment

  // Must be the last field: the RAM backup can be without the sensors
  TelemetrySensor telemetrySensors[MAX_TELEMETRY_SENSORS];

  SwitchConfig getSwitchType(uint8_t n);
  void setSwitchType(uint8_t n, SwitchConfig v);

#if defined(DATA_FUNCTION_SWITCHES)
  uint8_t getSwitchGroup(uint8_t n);
  fsStartPositionType getSwitchStart(uint8_t n);
  void setSwitchStart(uint8_t n, fsStartPositionType v);
  SwitchConfig cfsType(uint8_t n);
  void cfsSetType(uint8_t n, SwitchConfig v);
  uint8_t cfsGroup(uint8_t n);
  void cfsSetGroup(uint8_t n, uint8_t v);
  fsStartPositionType cfsStart(uint8_t n);
  void cfsSetStart(uint8_t n, fsStartPositionType v);
  bool cfsState(uint8_t n);
  void cfsSetState(uint8_t n, bool v);
  bool cfsSFState(uint8_t n);
  void cfsSetSFState(uint8_t n, bool v);
  void cfsResetSFState();
#if defined(DATA_FUNCTION_SWITCHES_RGB_LEDS)
  RGBLedColor& getSwitchOnColor(uint8_t n);
  RGBLedColor& getSwitchOffColor(uint8_t n);
  bool getSwitchOnColorLuaOverride(uint8_t n);
  bool getSwitchOffColorLuaOverride(uint8_t n);
  RGBLedColor& cfsOnColor(uint8_t n);
  RGBLedColor& cfsOffColor(uint8_t n);
  bool cfsOnColorLuaOverride(uint8_t n);
  bool cfsOffColorLuaOverride(uint8_t n);
  void cfsSetOnColorLuaOverride(uint8_t n, bool v);
  void cfsSetOffColorLuaOverride(uint8_t n, bool v);
#endif
  bool cfsGroupAlwaysOn(uint8_t n) { return bfGet<uint8_t>(cfsGroupOn, n, 1); }
  void cfsSetGroupAlwaysOn(uint8_t n, bool v) { cfsGroupOn = bfSet<uint8_t>(cfsGroupOn, v, n, 1); }
#endif
});

PACK(struct ModelData : ModelCoreData {
  char name[LEN_MODEL_NAME] SKIP;
#if LEN_BITMAP_NAME > 0
  char bitmap[LEN_BITMAP_NAME] SKIP;
#endif
#if defined(STORAGE_MODELSLIST)
  char labels[LABELS_LENGTH + 1] SKIP;  // allow null terminator
#endif

  uint8_t displayTrims:2;
  // Radio level tabs control (model settings)
  uint8_t radioTrainerDisabled:2 ENUM(ModelOverridableEnable);
  // Model level tabs control (model setting)
  uint8_t modelFMDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t modelCurvesDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t modelGVDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t modelLSDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t modelCustomScriptsDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t modelTelemetryDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t showInstanceIds:1;
  uint8_t displayChecklist:1;
  uint8_t checklistInteractive:1;
  uint8_t disableThrottleWarning:1;
  uint8_t enableCustomThrottleWarning:1;
  uint8_t potsWarnMode:2 ENUM(PotsWarnMode);
#if defined(DATA_COLORLCD)
  uint8_t radioThemesDisabled:2 ENUM(ModelOverridableEnable);
  uint8_t flagsSpare:7 SKIP;  // padding to 8-bit aligment
#else
  uint8_t flagsSpare:1 SKIP;  // padding to 8-bit aligment
#endif

  int8_t customThrottleWarningPosition;
  CUST_ATTR(switchWarningState, r_swtchWarn, nullptr);
  swarnstate_t switchWarning ARRAY(2, struct_swtchWarn, nullptr);
  potwarnen_t potsWarnEnabled;
  int8_t potsWarnPosition[MAX_POTS];

  VarioData varioData;

  TOPBAR_DATA

  char timerNames[MAX_TIMERS][LEN_TIMER_NAME] SKIP;
  char mixNames[MAX_MIXERS][LEN_EXPOMIX_NAME] SKIP;
  char limitNames[MAX_OUTPUT_CHANNELS][LEN_CHANNEL_NAME] SKIP;
  char expoNames[MAX_EXPOS][LEN_EXPOMIX_NAME] SKIP;
  char curveNames[MAX_CURVES][LEN_CURVE_NAME] SKIP;
  char flightModeNames[MAX_FLIGHT_MODES][LEN_FLIGHT_MODE_NAME] SKIP;
  char gvarNames[MAX_GVARS][LEN_GVAR_NAME] SKIP;
#if defined(DATA_FUNCTION_SWITCHES)
  char customSwitchNames[DATA_FUNCTION_SWITCHES][LEN_SWITCH_NAME] SKIP;
#endif

  ScriptData scriptsData[MAX_SCRIPTS];

  char inputNames[MAX_INPUTS][LEN_INPUT_NAME];

  TARANIS_PCBX9E_FIELD(uint8_t toplcdTimer)

#if defined(DATA_COLORLCD)
#if defined(YAML_GENERATOR)
  CustomScreenData screenData[MAX_CUSTOM_SCREENS] FUNC(screen_is_active);
  TopBarPersistentData topbarData FUNC(isAlwaysActive);
#endif
  uint8_t topbarWidgetWidth[DATA_TOPBAR_ZONES];
  uint8_t view;

  void resetScreenData();
  const char* getScreenLayoutId(int screenNum);
  void setScreenLayoutId(int screenNum, const char* s);
  TopBarPersistentData* getTopbarData();
  bool hasScreenData(int screenNum);
  CustomScreenData* getScreenData(int screenNum);
  LayoutPersistentData* getScreenLayoutData(int screenNum);
  WidgetPersistentData* getWidgetData(int screenNum, int zoneNum);
  void removeScreenLayout(int idx);
#else
  uint8_t screensType SKIP; /* 2bits per screen (None/Gauges/Numbers/Script) */
  TelemetryScreenData screens[MAX_TELEMETRY_SCREENS];
  uint8_t view;
#endif

#if defined(YAML_GENERATOR)
  UserData userData[MAX_USER_DATA] FUNC(userdata_is_active);
#endif
  char* copySwitchCustomName(char* dest, uint8_t n);
  bool switchHasCustomName(uint8_t n);

  uint8_t getSwitchStateForWarning(uint8_t n);
  uint8_t getSwitchWarning(uint8_t n) { return bfGet<swarnstate_t>(switchWarning, n * 2, 2); }
  void setSwitchWarning(uint8_t n, uint8_t v) { switchWarning = bfSet<swarnstate_t>(switchWarning, v, n * 2, 2); }

  bool hasUserData(int n);
  UserData* getUserData(int n);
  UserData* getUserData(const char* key);
  // Used by the YAML reader: get (creating/resizing as needed) the entry
  // at parsed array index n, in case of a sparse/non-contiguous index
  // sequence (e.g. a hand-edited or Companion-generated model file).
  UserData* getOrCreateUserData(int n);
  bool setUserData(const char* key, const char* str);
  // str may contain embedded NUL bytes.
  bool setUserData(const char* key, const char* str, size_t len);
  bool setUserData(const char* key, int32_t num);
  bool setUserData(const char* key, float num);
  void deleteUserData(const char* key);
  void clearUserData();
  int getUserDataCount();
});

/*
 * Radio structure
 */

#if XPOTS_MULTIPOS_COUNT > 0
PACK(struct StepsCalibData {
  uint8_t count;
  uint8_t steps[XPOTS_MULTIPOS_COUNT-1];
});
#endif

PACK(struct CalibData {
  CUST_IDX(calib, r_calib, w_calib);
  int16_t mid;
  int16_t spanNeg;
  int16_t spanPos;
});

PACK(struct TrainerMix {
  uint8_t srcChn:6; // 0-7 = ch1-8
  uint8_t mode:2 ENUM(TrainerMultiplex);   // off,add-mode,subst-mode
  int8_t  studWeight;
});

PACK(struct TrainerData {
  int16_t        calib[4];
  TrainerMix mix[4];
});

PACK(struct switchDef {
  CUST_IDX(sw, sw_idx_read, sw_idx_write);
  CUST_ATTR(name, r_name, w_name);
  uint8_t type:3 ENUM(SwitchConfig);
#if defined(DATA_FUNCTION_SWITCHES)
  uint8_t start:2 ENUM(fsStartPositionType) FUNC(switch_is_cfs);
#if defined(DATA_FUNCTION_SWITCHES_RGB_LEDS)
  uint8_t onColorLuaOverride:1 ENUM(booleanEnum) FUNC(switch_is_cfs);
  uint8_t offColorLuaOverride:1 ENUM(booleanEnum) FUNC(switch_is_cfs);
  uint8_t spare:1 SKIP;
  RGBLedColor onColor FUNC(switch_is_cfs);
  RGBLedColor offColor FUNC(switch_is_cfs);
#else
  uint8_t spare:3 SKIP;
#endif
#else
  uint8_t spare:5 SKIP;
#endif
});

#if defined(DATA_COLORLCD)
#define MAX_KEY_SHORTCUTS 6
#define MAX_QM_FAVORITES 12
PACK(struct KeyShortcut {
  CUST_ATTR(shortcut, r_keyShortcut, w_keyShortcut);
  uint8_t shortcut ENUM(QMPage) SKIP;
});
PACK(struct QMFavorite {
  CUST_ATTR(shortcut, r_qmFavorite, w_qmFavorite);
  uint8_t shortcut ENUM(QMPage) SKIP;
});
#endif

// As ModelCoreData; what only the user interface and Lua use is in RadioData
PACK(struct RadioCoreData {

  // Real attributes
  CUST_ATTR(telemetryBaudrate, r_telemetryBaudrate, nullptr);
  uint8_t internalModuleBaudrate:3;
  int8_t timezoneMinutes:3;    // -3 to +3 ==> (-45 to 45 minutes in 15 minute increments)
#if defined(DATA_HATS_MODE)
  uint8_t hatsMode:2 ENUM(HatsMode);
#else
  uint8_t hatsModeSpare:2 SKIP;
#endif
  CUST_ATTR(semver,nullptr,w_semver);
  CUST_ATTR(board,nullptr,w_board);
  CalibData calib[MAX_CALIB_ANALOG_INPUTS] NO_IDX;
  uint16_t chkSum SKIP;  // of the calibration
  N_HORUS_FIELD(int8_t currModel);  // shown after an unexpected reset
  uint8_t vBatWarn;
  int8_t txVoltageCalibration;
  // Used by the mixer and the functions, see RadioData for the others
  uint8_t radioGFDisabled:1;
  uint8_t modelHeliDisabled:1;
  uint8_t modelSFDisabled:1;
  int8_t antennaMode:2 ENUM(AntennaModes);
  uint8_t keysBacklight:1;  // used by the driver of the keys
  uint8_t fai:1;
  uint8_t  audioMuteEnable:1;
  uint8_t internalModule ENUM(ModuleType);
  TrainerData trainer;
  uint8_t stickMode:2;
  int8_t timezone:5;
  uint8_t adjustRTC:1;
  uint8_t inactivityTimer;
  int8_t hapticMode:2 CUST(r_beeperMode,w_beeperMode);
  int8_t hapticStrength:3 CUST(r_5pos,w_5pos);
  uint8_t keyLockEnabled:1;
#if defined(DATA_COLORLCD)
  // 0 = trainer in/out on their own jack contacts (crossover lead, default),
  // 1 = both on the tip (mono / straight lead). TRAINER_JACK_CROSSOVER only
  uint8_t trainerTipOnly:1;
#else
  uint8_t trainerTipOnlySpare:1 SKIP;
#endif
#if defined(DATA_USB_CHARGE_CONTROL)
  // 0 = charge while USB active (default), 1 = hold the charger off while USB
  // is plugged in SD/Joystick/VCP mode
  uint8_t usbChargeDisabled:1;
#else
  uint8_t usbChargeSpare:1 SKIP;
#endif
  int8_t switchesDelay;
  uint8_t templateSetup;   // RETA order for receiver channels
  int8_t PPM_Multiplier;
  int8_t hapticLength CUST(r_5pos,w_5pos);
  int8_t vBatMin CUST(r_vbat_min,w_vbat_min);
  int8_t vBatMax CUST(r_vbat_max,w_vbat_max);

  uint8_t  bluetoothBaudrate:4;
  uint8_t  bluetoothMode:4 ENUM(BluetoothModes);

  uint8_t  countryCode:2;
  int8_t   pwrOnSpeed:3;
  int8_t   pwrOffSpeed:3;

  CUST_ATTR(jitterFilter, r_jitterFilter, nullptr);
  uint8_t  noJitterFilter:1; /* 0 - Jitter filter active */
  uint8_t  imperial:1;
  uint8_t  disableRssiPoweroffAlarm:1;
  uint8_t  USBMode:2;
  uint8_t  jackMode:2;
  uint8_t  sportUpdatePower:1 SKIP;

  CustomFunctionData customFn[MAX_SPECIAL_FUNCTIONS] FUNC(cfn_is_active);

  CUST_ATTR(auxSerialMode, r_serialMode, nullptr);
  CUST_ATTR(aux2SerialMode, r_serialMode, nullptr);
  uint32_t serialPort ARRAY(SERIAL_CONF_BITS_PER_PORT,struct_serialConfig,nullptr);

  CUST_ARRAY(sticksConfig, struct_stickConfig, MAX_STICKS, stick_name_valid);
  CUST_ARRAY(slidersConfig, struct_sliderConfig, MAX_POTS, nullptr);
  uint8_t stickInvert SKIP;
  potconfig_t potsConfig ARRAY(4,struct_potConfig,nullptr);
  switchDef switchConfig[MAX_SWITCHES] FUNC(switchIsActive) NO_IDX;
  CUST_ARRAY(flexSwitches, struct_flexSwitch, MAX_FLEX_SWITCHES, flex_sw_valid);
#if defined(DATA_SPLIT)
  // Pot index, 0xFF = none. Else only the switch driver has this setting.
  uint8_t flexSwitchInputs[DATA_FLEX_SWITCHES] SKIP;
#endif

  char bluetoothName[LEN_BLUETOOTH_NAME];  // used by the driver

  char ownerRegistrationID[PXX2_LEN_REGISTRATION_ID];  // used by the PXX2 protocol

  CUST_ATTR(rotEncDirection, r_rotEncDirection, nullptr);
  uint8_t  rotEncMode:3;

#if defined(DATA_UART_SAMPLE_MODE)
  int8_t uartSampleMode:2; // See UartSampleModes
#else
  uint8_t uartSampleModeSpare:2 SKIP;
#endif

#if defined(DATA_STICK_DEAD_ZONE)
  uint8_t  stickDeadZone:3;
#else
  uint8_t  stickDeadZoneSpare:3 SKIP;
#endif

#if defined(DATA_IMU)
  int8_t imuMax;
  int8_t imuOffset;
  uint8_t imuInvert;  // user inversion, default off; XORed with hal.h IMU_INVERT_X/Y at apply time (bit0=X, bit1=Y)
#endif

  uint8_t disableTrainerPoweroffAlarm:1;
  uint8_t disablePwrOnOffHaptic:1;
  // Also for the alarms
  int8_t beepMode:2 ENUM(BeeperMode) CUST(r_beeperMode,w_beeperMode);
  uint8_t spare1:4 SKIP;

  uint8_t pwrOffIfInactive;

#if defined(STATUS_LED_SETTINGS) || defined(DATA_SPLIT)
  uint8_t statusLedError:2 ENUM(StatusLedColor);
  uint8_t statusLedReady:2 ENUM(StatusLedColor);
  uint8_t statusLedEmit:2 ENUM(StatusLedColor);
  uint8_t statusLedSpare:2 SKIP;
#endif

#if defined(DATA_STATUS_LED_PWM)
  // dimming, so that 0 (what older settings load as) is full brightness
  uint8_t statusLedDim;
  int16_t statusLedSrc:10 CUST(r_mixSrcRawEx,w_mixSrcRawEx);
  int16_t statusLedPwmSpare:6 SKIP;
#endif

  SwitchConfig switchType(uint8_t n);
  void switchSetType(uint8_t n, SwitchConfig v);
#if defined(DATA_FUNCTION_SWITCHES)
  uint8_t switchGroup(uint8_t n) { return 0; }
  fsStartPositionType switchStart(uint8_t n);
  void switchSetStart(uint8_t n, fsStartPositionType v);
#if defined(DATA_FUNCTION_SWITCHES_RGB_LEDS)
  RGBLedColor& switchOnColor(uint8_t n);
  RGBLedColor& switchOffColor(uint8_t n);
  bool cfsOnColorLuaOverride(uint8_t n);
  bool cfsOffColorLuaOverride(uint8_t n);
  void cfsSetOnColorLuaOverride(uint8_t n, bool v);
  void cfsSetOffColorLuaOverride(uint8_t n, bool v);
#endif
#endif
});

PACK(struct RadioData : RadioCoreData {
  char switchNames[MAX_SWITCHES][LEN_SWITCH_NAME] SKIP;

  uint8_t manuallyEdited:1;
  uint8_t ppmunit:2;  // PPMUnit enum
  uint8_t disableRtcWarning:1;
  uint8_t dontPlayHello:1;
  uint8_t alarmsFlash:1;
  uint8_t disableMemoryWarning:1;
  uint8_t disableAlarmWarning:1;
  uint8_t gpsFormat:1;
  uint8_t radioTrainerDisabled:1;
  uint8_t modelFMDisabled:1;
  uint8_t modelCurvesDisabled:1;
  uint8_t modelGVDisabled:1;
  uint8_t modelLSDisabled:1;
  uint8_t modelCustomScriptsDisabled:1;
  uint8_t modelTelemetryDisabled:1;
  uint8_t modelQuickSelect:1;
  uint8_t oneLogPerDay:1;
#if defined(DATA_COLORLCD)
  uint8_t labelSingleSelect:1;  // 0 = multi-select, 1 = single select labels
  uint8_t labelMultiMode:1;     // 0 = match all labels (AND), 1 = match any labels (OR)
  uint8_t favMultiMode:1;       // 0 = match all (AND), 1 = match any (OR)
  // Radio level tabs control (global settings)
  uint8_t modelSelectLayout:2;
  uint8_t radioThemesDisabled:1;
#elif LCD_W == 128
  uint8_t invertLCD:1;          // Invert B&W LCD display
  uint8_t flagsSpare:5 SKIP;
#else
  uint8_t flagsSpare:6 SKIP;
#endif

  N_HORUS_FIELD(uint8_t contrast);
#if defined(DATA_COLORLCD)
  uint8_t blOffBright;
#else
  uint8_t backlightColor;
#endif
  uint8_t backlightBright;
  uint8_t lightAutoOff;
  int16_t backlightSrc:10 CUST(r_mixSrcRawEx,w_mixSrcRawEx);
  uint16_t backlightMode:3 ENUM(BacklightMode);
  uint16_t spare1:3 SKIP;

  int16_t volumeSrc:10 CUST(r_mixSrcRawEx,w_mixSrcRawEx);
  int16_t splashMode:3;
  int16_t beepLength:3 CUST(r_5pos,w_5pos);

  int8_t varioPitch CUST(r_vPitch,w_vPitch);
  int8_t varioRange CUST(r_vPitch,w_vPitch);
  int8_t varioRepeat;

  uint8_t view;            // index of view in main screen
  uint8_t speakerPitch CUST(r_spPitch,w_spPitch);
  int8_t speakerVolume CUST(r_vol,w_vol);
  uint32_t globalTimer;
  char     ttsLanguage[2];
  char     uiLanguage[2];
  int8_t   beepVolume:4 CUST(r_5pos,w_5pos);
  int8_t   wavVolume:4 CUST(r_5pos,w_5pos);
  int8_t   varioVolume:4 CUST(r_5pos,w_5pos);
  int8_t   backgroundVolume:4 CUST(r_5pos,w_5pos);
#if defined(DATA_COLORLCD)
  char currModelFilename[LEN_MODEL_FILENAME+1];
  char selectedTheme[SELECTED_THEME_NAME_LEN];
  KeyShortcut keyShortcuts[MAX_KEY_SHORTCUTS];
  QMFavorite qmFavorites[MAX_QM_FAVORITES];
#endif

  uint8_t getBrightness() const
  {
#if OLED_SCREEN
    return contrast;
#else
    return backlightBright;
#endif
  }

  char* getSwitchCustomName(uint8_t n);
  bool switchHasCustomName(uint8_t n);
  char* switchName(uint8_t n);

#if defined(DATA_COLORLCD)
  int getKeyShortcutNum(event_t event);
  event_t getKeyShortcutEvent(int n);
  QMPage getKeyShortcut(event_t event);
  bool hasKeyShortcut(QMPage shortcut, event_t event);
  void setKeyShortcut(event_t event, QMPage shortcut);
  void defaultKeyShortcuts();
  void setKeyToolName(event_t event, const std::string name);
  const std::string getKeyToolName(event_t event);
  void setFavoriteToolName(int fav, const std::string name);
  const std::string getFavoriteToolName(int fav);
#endif
});

#undef SWITCHES_WARNING_DATA
#undef MODEL_GVARS_DATA
#undef TELEMETRY_DATA
#undef SCRIPTS_DATA
#undef CUSTOM_SCREENS_DATA
