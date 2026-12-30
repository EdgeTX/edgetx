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

#include "gtests.h"

#if defined(DATA_SPLIT)

#include "hal/adc_driver.h"
#include "hal/switch_driver.h"
#include "location.h"
#include "pulses/afhds3.h"
#include "pulses/modules_helpers.h"
#include "pulses/pulses.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_tree_walker.h"

#if defined(LUA)
#include "lua/lua_states.h"
#endif

#include <fstream>
#include <functional>
#include <random>
#include <sstream>

static const char* const modelFiles[] = {"dlg6s.yml", "esoarplus.yml",
                                         "esoarplus310.yml",
                                         "esoarplus310x.yml", "f3f.yml"};

static void loadModelFile(const char* name)
{
  std::ifstream file(std::string(TESTS_PATH "/mixer_models/") + name);
  ASSERT_TRUE(file.good()) << name;
  std::stringstream text;
  text << file.rdbuf();

  // As the reader of model files does
  memclear(&g_model, sizeof(g_model));
  g_model.clearUserData();
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  ASSERT_EQ(YamlParser::CONTINUE_PARSING,
            yp.parse(text.str().c_str(), text.str().size()));
  loadCurves();
}

template <class T>
static void fillRandom(T& data, std::mt19937& random)
{
  for (size_t i = 0; i < sizeof(T); i++) ((uint8_t*)&data)[i] = random();
}

class RtImageTest : public EdgeTxTest
{
 protected:
  ModelCoreData model;
  RadioCoreData radio;

  void SetUp() override
  {
    EdgeTxTest::SetUp();
    model = g_model;
    rtif::rtImageSetFlexSwitches(g_eeGeneral);
    radio = g_eeGeneral;
  }

  // Result of the validator for g_model
  int validateModel()
  {
    model = g_model;
    return rtif::rtImageValidate(model);
  }

  // Exactly the bits of the mask do not change the CRC
  template <class T>
  static void expectMask(T& image, const T& mask)
  {
    const uint32_t crc = rtif::rtImageCrc(image);
    auto p = (uint8_t*)&image;
    for (size_t i = 0; i < sizeof(image) * 8; i++) {
      const uint8_t bit = 1 << (i % 8);
      p[i / 8] ^= bit;
      const bool same = rtif::rtImageCrc(image) == crc;
      p[i / 8] ^= bit;
      ASSERT_EQ((((const uint8_t*)&mask)[i / 8] & bit) != 0, same)
          << "byte " << i / 8 << " bit " << i % 8;
    }
  }
};

TEST_F(RtImageTest, validData)
{
  EXPECT_EQ(-1, rtif::rtImageValidate(model));
  EXPECT_EQ(-1, rtif::rtImageValidate(radio));

  for (auto name : modelFiles) {
    loadModelFile(name);
    EXPECT_EQ(-1, validateModel()) << name;
  }
}

// Offset of the first byte that contains bits of a field
#define FIELD_OFFSET(image, field)                                    \
  [&] {                                                               \
    const auto saved = image;                                         \
    memset(&image, 0, sizeof(image));                                 \
    int offset = -1;                                                  \
    field = offset; /* all bits */                                    \
    offset = 0;                                                       \
    while (((const uint8_t*)&image)[offset] == 0) offset++;           \
    image = saved;                                                    \
    return offset;                                                    \
  }()

// The first and the last permitted value are accepted. The next ones, if the
// field can store them, are refused with the offset of the field "reported".
#define EXPECT_LIMITS_AT(image, field, first, last, reported) \
  do {                                                        \
    SCOPED_TRACE(#field);                                     \
    const auto saved = image;                                 \
    const int offset = FIELD_OFFSET(image, reported);         \
    for (int v : {int(first), int(last)}) {                   \
      field = v;                                              \
      ASSERT_EQ(v, int(field));                               \
      EXPECT_EQ(-1, rtif::rtImageValidate(image)) << v;       \
    }                                                         \
    for (int v : {int(first) - 1, int(last) + 1}) {           \
      field = v;                                              \
      if (int(field) == v) {                                  \
        EXPECT_EQ(offset, rtif::rtImageValidate(image)) << v; \
      }                                                       \
    }                                                         \
    image = saved;                                            \
  } while (0)

#define EXPECT_LIMITS(image, field, first, last) \
  EXPECT_LIMITS_AT(image, field, first, last, field)

TEST_F(RtImageTest, limitsOfModel)
{
  EXPECT_LIMITS(model, model.trimInc, -2, 2);
  EXPECT_LIMITS(model, model.usbMode, 0, USBMODE_SERIAL);
  EXPECT_LIMITS(model, model.thrTraceSrc, 0, MAX_POTS + MAX_OUTPUT_CHANNELS);
  EXPECT_LIMITS(model, model.radioGFDisabled, 0, OVERRIDE_ON);
  EXPECT_LIMITS(model, model.modelHeliDisabled, 0, OVERRIDE_ON);
  EXPECT_LIMITS(model, model.modelSFDisabled, 0, OVERRIDE_ON);

  // the first and the last element of each array
  for (int i : {0, MAX_EXPOS - 1})
    EXPECT_LIMITS(model, model.expoData[i].trimSource, -MAX_TRIMS, 31);

  for (int i : {0, MAX_CURVES - 1})
    EXPECT_LIMITS(model, model.curves[i].points, MIN_POINTS_PER_CURVE - 5,
                  MAX_POINTS_PER_CURVE - 5);

  for (int i : {0, MAX_LOGICAL_SWITCHES - 1})
    EXPECT_LIMITS(model, model.logicalSw[i].v1, -1024, INPUTSRC_LAST);

  for (int fm : {0, MAX_FLIGHT_MODES - 1}) {
    for (int i : {0, MAX_GVARS - 1})
      EXPECT_LIMITS(model, model.flightModeData[fm].gvars[i], GVAR_MIN,
                    GVAR_MAX + MAX_FLIGHT_MODES - 1);
    for (int i : {0, MAX_TRIMS - 1}) {
      auto& trim = model.flightModeData[fm].trim[i];
      EXPECT_LIMITS(model, trim.mode, 0, TRIM_MODE_3POS);
      EXPECT_LIMITS(model, trim.mode, TRIM_MODE_NONE, TRIM_MODE_NONE);
    }
  }

  for (int i : {0, MAX_GVARS - 1}) {
    EXPECT_LIMITS(model, model.gvars[i].min, 0, 2 * GVAR_MAX);
    EXPECT_LIMITS(model, model.gvars[i].max, 0, 2 * GVAR_MAX);
  }

  for (int i : {0, DATA_FUNCTION_SWITCHES - 1}) {
    auto& cfs = model.customSwitches[i];
    EXPECT_LIMITS(model, cfs.type, 0, SWITCH_GLOBAL);
    EXPECT_LIMITS(model, cfs.group, 0, DATA_FUNCTION_SWITCH_GROUPS);
    EXPECT_LIMITS(model, cfs.start, 0, FS_START_PREVIOUS);
  }

  for (int i : {0, MAX_SCRIPTS - 1}) {
    for (int j : {0, MAX_SCRIPT_OUTPUTS - 1})
      EXPECT_LIMITS(model, model.splitExt.scripts[i].outputs[j].value, -1024,
                    1024);
  }
}

// usb_joystick.cpp accepts all values
TEST_F(RtImageTest, joystick)
{
  auto channels = (uint8_t*)g_model.usbJoystickCh;
  for (int seed : {0, 1, 2}) {
    for (size_t i = 0; i < sizeof(g_model.usbJoystickCh); i++)
      channels[i] = seed ? i * 37 + seed : 0xFF;
    g_model.usbJoystickExtMode = 1;
    g_model.usbJoystickIfMode = 7 - seed;
    g_model.usbJoystickCircularCut = 15 - seed;
    EXPECT_EQ(-1, validateModel());
  }
}

template <class T>
static void expectFunctionLimits(T& image)
{
  for (int i : {0, MAX_SPECIAL_FUNCTIONS - 1}) {
    auto& cfn = image.customFn[i];
    auto& all = cfn.all;
    memset(&cfn, 0, sizeof(cfn));

    cfn.func = FUNC_OVERRIDE_CHANNEL;
    EXPECT_LIMITS_AT(image, all.param, 0, MAX_OUTPUT_CHANNELS - 1, all.val);
    cfn.func = FUNC_SET_TIMER;
    EXPECT_LIMITS_AT(image, all.param, 0, MAX_TIMERS - 1, all.val);
    cfn.func = FUNC_PUSH_CUST_SWITCH;
    EXPECT_LIMITS_AT(image, all.param, 0, DATA_FUNCTION_SWITCHES - 1,
                     all.val);

    cfn.func = FUNC_ADJUST_GVAR;
    for (int mode = FUNC_ADJUST_GVAR_CONSTANT; mode <= FUNC_ADJUST_GVAR_INCDEC;
         mode++) {
      all.mode = mode;
      EXPECT_LIMITS_AT(image, all.param, 0, MAX_GVARS - 1, all.val);
      if (mode == FUNC_ADJUST_GVAR_CONSTANT)
        EXPECT_LIMITS(image, all.val, -GVAR_MAX, GVAR_MAX);
      else if (mode == FUNC_ADJUST_GVAR_GVAR)
        EXPECT_LIMITS(image, all.val, 0, MAX_GVARS - 1);
      else
        EXPECT_LIMITS(image, all.val, INT16_MIN, INT16_MAX);
    }
    memset(&cfn, 0, sizeof(cfn));
  }
}

TEST_F(RtImageTest, limitsOfFunctions)
{
  expectFunctionLimits(model);
  expectFunctionLimits(radio);
}

TEST_F(RtImageTest, limitsOfModules)
{
  for (int i : {INTERNAL_MODULE, EXTERNAL_MODULE}) {
    auto& module = model.moduleData[i];
    memset(&module, 0, sizeof(module));
    EXPECT_LIMITS(model, module.type, 0, MODULE_TYPE_COUNT - 1);
    EXPECT_LIMITS(model, module.channelsStart, 0, MAX_OUTPUT_CHANNELS - 1);
    EXPECT_LIMITS(model, module.failsafeMode, 0, FAILSAFE_LAST);

    module.type = MODULE_TYPE_FLYSKY_AFHDS3;
    EXPECT_LIMITS(model, module.afhds3.phyMode, 0, afhds3::PHYMODE_MAX);
    EXPECT_LIMITS(model, module.afhds3.rfPower, 0, AFHDS3_FRM303_POWER_MAX);

    module.type = MODULE_TYPE_CROSSFIRE;
    EXPECT_LIMITS(model, module.crsf.telemetryBaudrate, 0,
                  DIM(CROSSFIRE_BAUDRATES) - 1);

    // the bytes of the options are free for all other types
    for (int type = 0; type < MODULE_TYPE_COUNT; type++) {
      if (type == MODULE_TYPE_FLYSKY_AFHDS3 || type == MODULE_TYPE_CROSSFIRE)
        continue;
      memset(&module, 0, sizeof(module));
      module.type = type;
      memset(module.raw, 0xFF, sizeof(module.raw));
      EXPECT_EQ(-1, rtif::rtImageValidate(model)) << type;
    }

    memset(&module, 0, sizeof(module));
  }

  EXPECT_LIMITS(model, model.trainerData.mode, 0, TRAINER_MODE_CRSF);
  EXPECT_LIMITS(model, model.trainerData.channelsCount, -8, 8);
}

TEST_F(RtImageTest, limitsOfSensors)
{
  for (int i : {0, MAX_TELEMETRY_SENSORS - 1}) {
    auto& sensor = model.telemetrySensors[i];
    memset(&sensor, 0, sizeof(sensor));
    sensor.type = TELEM_TYPE_CALCULATED;

    sensor.formula = TELEM_FORMULA_CELL;
    EXPECT_LIMITS(model, sensor.cell.source, 0, MAX_TELEMETRY_SENSORS);
    sensor.formula = TELEM_FORMULA_CONSUMPTION;
    EXPECT_LIMITS(model, sensor.consumption.source, 0, MAX_TELEMETRY_SENSORS);
    sensor.formula = TELEM_FORMULA_TOTALIZE;
    EXPECT_LIMITS(model, sensor.consumption.source, 0, MAX_TELEMETRY_SENSORS);
    sensor.formula = TELEM_FORMULA_DIST;
    EXPECT_LIMITS(model, sensor.dist.gps, 0, MAX_TELEMETRY_SENSORS);
    EXPECT_LIMITS(model, sensor.dist.alt, 0, MAX_TELEMETRY_SENSORS);

    // a custom sensor has its instance in the byte of the formula
    memset(&sensor, 0, sizeof(sensor));
    sensor.param = 0xFFFFFFFF;
    for (int instance = 0; instance < 256; instance++) {
      sensor.instance = instance;
      EXPECT_EQ(-1, rtif::rtImageValidate(model)) << instance;
    }

    // negative sources are subtracted
    sensor.type = TELEM_TYPE_CALCULATED;
    for (int formula = TELEM_FORMULA_ADD; formula <= TELEM_FORMULA_MULTIPLY;
         formula++) {
      sensor.formula = formula;
      EXPECT_EQ(-1, rtif::rtImageValidate(model)) << formula;
    }

    memset(&sensor, 0, sizeof(sensor));
  }
}

TEST_F(RtImageTest, limitsOfRadio)
{
  EXPECT_LIMITS(radio, radio.internalModule, 0, MODULE_TYPE_COUNT - 1);
  EXPECT_LIMITS(radio, radio.internalModuleBaudrate, 0,
                DIM(CROSSFIRE_BAUDRATES) - 1);
  EXPECT_LIMITS(radio, radio.bluetoothMode, 0, BLUETOOTH_TRAINER);
  EXPECT_LIMITS(radio, radio.uartSampleMode, 0, UART_SAMPLE_MODE_MAX);

  for (int i : {0, NUM_CAL_PPM - 1}) {
    EXPECT_LIMITS(radio, radio.trainer.mix[i].srcChn, 0, NUM_CAL_PPM - 1);
    EXPECT_LIMITS(radio, radio.trainer.mix[i].mode, 0, TRAINER_REPL);
  }

  for (int i : {0, int(DIM(radio.switchConfig)) - 1}) {
    EXPECT_LIMITS(radio, radio.switchConfig[i].type, 0, SWITCH_GLOBAL - 1);
    EXPECT_LIMITS(radio, radio.switchConfig[i].start, 0, FS_START_PREVIOUS);
  }

  for (int i = 0; i < DATA_FLEX_SWITCHES; i++) {
    const int offset = FIELD_OFFSET(radio, radio.flexSwitchInputs[i]);
    for (int v = 0; v < 256; v++) {
      radio.flexSwitchInputs[i] = v;
      EXPECT_EQ(v < MAX_POTS || v == 0xFF ? -1 : offset,
                rtif::rtImageValidate(radio))
          << v;
    }
  }

  // one byte per port, the mode is in the lower 4 bits
  const int offset = FIELD_OFFSET(radio, radio.serialPort);
  for (unsigned port = 0; port < sizeof(radio.serialPort); port++) {
    const int shift = port * SERIAL_CONF_BITS_PER_PORT;
    for (uint32_t other : {0x00, 0xF0}) {
      radio.serialPort = (other | (UART_MODE_COUNT - 1)) << shift;
      EXPECT_EQ(-1, rtif::rtImageValidate(radio)) << port;
      radio.serialPort = (other | UART_MODE_COUNT) << shift;
      EXPECT_EQ(offset, rtif::rtImageValidate(radio)) << port;
    }
  }
}

TEST_F(RtImageTest, valuesOfRt)
{
  loadModelFile("f3f.yml");
  g_model.extendedLimits = 1;
  g_model.moduleData[0].channelsStart = 0;
  g_model.moduleData[0].channelsCount = 8;

  for (int output : {-32768, -7000, -1536, 1536, 7000, 32767}) {
    for (auto& channel : channelOutputs) channel = output;
    // it does not overwrite the special values and larger ones
    memset(g_model.failsafeChannels, 0, sizeof(g_model.failsafeChannels));
    setCustomFailsafe(0);
    EXPECT_EQ(output, g_model.failsafeChannels[0]);
    EXPECT_EQ(-1, validateModel()) << output;
    copySticksToOffset(0);
    EXPECT_EQ(-1, validateModel()) << output;
  }

  for (int value : {-32768, int(FAILSAFE_CHANNEL_HOLD),
                    int(FAILSAFE_CHANNEL_NOPULSE), 32767}) {
    g_model.failsafeChannels[3] = value;
    EXPECT_EQ(-1, validateModel()) << value;
  }

  for (int value : {-1024, 1023}) {
    for (auto& flightMode : g_model.flightModeData) {
      for (auto& trim : flightMode.trim) trim.value = value;
    }
    EXPECT_EQ(-1, validateModel()) << value;
    for (int i = 0; i < 6; i++) {
      moveTrimsToOffsets();
      EXPECT_EQ(-1, validateModel()) << value;
    }
  }
}

TEST_F(RtImageTest, channelsReportedByModule)
{
  // The drivers store the number in the answer to a bind
  for (int type : {MODULE_TYPE_MULTIMODULE, MODULE_TYPE_LEMON_DSMP}) {
    auto& module = g_model.moduleData[EXTERNAL_MODULE];
    memset(&module, 0, sizeof(module));
    module.type = type;
    module.channelsStart = MAX_OUTPUT_CHANNELS - 1;
    for (int channels = 0; channels < 256; channels++) {
      module.channelsCount = channels - 8;
      EXPECT_EQ(-1, validateModel()) << type << " " << channels;
    }
  }
}

TEST_F(RtImageTest, sensorsWithDecimals)
{
  for (int i = 0; i < 3; i++) {
    auto& sensor = g_model.telemetrySensors[i];
    memset(&sensor, 0, sizeof(sensor));
    sensor.label[0] = 'a' + i;
    sensor.prec = 3;
  }
  EXPECT_EQ(-1, validateModel());

  auto& product = g_model.telemetrySensors[2];
  product.type = TELEM_TYPE_CALCULATED;
  product.formula = TELEM_FORMULA_MULTIPLY;
  product.calc.sources[0] = 1;
  product.calc.sources[1] = 2;
  product.prec = 0;
  EXPECT_EQ(-1, validateModel());
}

TEST_F(RtImageTest, channelsOfMenus)
{
  for (int i : {INTERNAL_MODULE, EXTERNAL_MODULE}) {
    auto& module = g_model.moduleData[i];
    for (int type = 0; type < MODULE_TYPE_COUNT; type++) {
      memset(&module, 0, sizeof(module));
      module.type = type;
      // the table of these modules has no entries for other values
      const int lastSubType = isModuleXJT(i) ? MODULE_SUBTYPE_PXX1_LAST : 15;
      for (int subType = 0; subType <= lastSubType; subType++) {
        module.subType = subType;
        module.channelsCount = maxModuleChannels_M8(i);
        EXPECT_EQ(-1, validateModel()) << type << " " << subType;
      }
    }
    memset(&module, 0, sizeof(module));
  }
}

#if defined(LUA)
TEST_F(RtImageTest, valuesOfLua)
{
  extern lua_State* lsScripts;
  if (!lsScripts) {
    luaInitMainState();
    luaInit();
  }
  ASSERT_NE(nullptr, lsScripts);

  auto lua = [&](const std::string& code) {
    const bool failed = luaL_dostring(lsScripts, code.c_str());
    EXPECT_FALSE(failed) << lua_tostring(lsScripts, -1);
  };
  // { key = v, ... }
  auto table = [](std::initializer_list<const char*> keys, int v) {
    std::string text = "{";
    for (auto key : keys)
      text += std::string("['") + key + "']=" + std::to_string(v) + ",";
    return text;
  };

  // The fields without a rule, with values that no menu offers
  for (int v : {INT32_MIN, -40000, -32768, -2000, -129, -1, 255, 2047, 32767,
                65535, INT32_MAX}) {
    MODEL_RESET();
    lua("model.insertMix(0, 0, " +
        table({"source", "weight", "offset", "switch", "curveType",
               "curveValue", "multiplex", "flightModes", "mixWarn",
               "delayPrec", "delayUp", "delayDown", "speedPrec", "speedUp",
               "speedDown"}, v) + "carryTrim=true})");
    EXPECT_EQ(1, g_model.mixData[0].carryTrim);
    lua("model.insertInput(0, 0, " +
        table({"source", "scale", "side", "weight", "offset", "switch",
               "curveType", "curveValue", "flightModes"}, v) + "})");
    lua("model.setOutput(0, " +
        table({"min", "max", "offset", "ppmCenter", "symetrical", "revert",
               "curve"}, v) + "})");
    lua("model.setLogicalSwitch(0, " +
        table({"func", "v2", "v3", "and", "delay", "duration"}, v) +
        "state=true, persistent=true})");
    EXPECT_EQ(-1, validateModel()) << v;

    for (int func = 0; func < 64; func++) {
      // these have a rule for the parameters
      if (func == FUNC_OVERRIDE_CHANNEL || func == FUNC_SET_TIMER ||
          func == FUNC_ADJUST_GVAR || func == FUNC_PUSH_CUST_SWITCH)
        continue;
      lua("model.setCustomFunction(0, " +
          table({"switch", "value", "mode", "param", "active", "repetition"},
                v) + "func=" + std::to_string(func) + "})");
      EXPECT_EQ(-1, validateModel()) << v << " function " << func;
    }
  }
}
#endif

TEST_F(RtImageTest, curvePoints)
{
  // 14 custom curves with 32 points each, 512 points together
  auto fill = [&] {
    for (int i = 0; i < MAX_CURVES; i++) {
      auto& curve = model.curves[i];
      curve.type = i < 14 ? CURVE_TYPE_CUSTOM : CURVE_TYPE_STANDARD;
      curve.points = (i < 14 ? 17 : 2) - 5;
    }
    model.curves[14].points = 17 - 5;
    model.curves[15].points = 15 - 5;
  };
  const int curves = offsetof(ModelCoreData, curves);

  fill();
  EXPECT_EQ(-1, rtif::rtImageValidate(model));
  model.curves[16].points++;
  EXPECT_EQ(curves + MAX_CURVES - 1, rtif::rtImageValidate(model));

  // a custom curve with 2 points needs no more than a standard one
  fill();
  model.curves[MAX_CURVES - 1].type = CURVE_TYPE_CUSTOM;
  EXPECT_EQ(-1, rtif::rtImageValidate(model));
  model.curves[MAX_CURVES - 1].points++;
  EXPECT_EQ(curves + MAX_CURVES - 1, rtif::rtImageValidate(model));

  // the sum is exceeded before the last curve
  for (int i = 0; i < MAX_CURVES; i++) {
    model.curves[i].type = CURVE_TYPE_CUSTOM;
    model.curves[i].points = 17 - 5;
  }
  EXPECT_EQ(curves + 16, rtif::rtImageValidate(model));
}

TEST_F(RtImageTest, channelRanges)
{
  static const struct {
    uint8_t type;
    uint8_t max;
  } modules[] = {
      {MODULE_TYPE_PPM, 16},
      {MODULE_TYPE_FLYSKY_AFHDS2A, 14},
      {MODULE_TYPE_FLYSKY_AFHDS3, 18},
      {MODULE_TYPE_ISRM_PXX2, 24},
      {MODULE_TYPE_R9M_PXX2, 24},
      {MODULE_TYPE_R9M_LITE_PXX2, 24},
      {MODULE_TYPE_R9M_LITE_PRO_PXX2, 24},
      {MODULE_TYPE_XJT_LITE_PXX2, 24},
  };

  for (int i : {INTERNAL_MODULE, EXTERNAL_MODULE}) {
    auto& module = model.moduleData[i];
    for (auto& m : modules) {
      SCOPED_TRACE(int(m.type));
      memset(&module, 0, sizeof(module));
      module.type = m.type;
      EXPECT_LIMITS(model, module.channelsCount, -8, m.max - 8);

      // Companion can store a range beyond the last channel. It is accepted.
      auto& data = g_model.moduleData[i];
      memset(&data, 0, sizeof(data));
      data.type = m.type;
      for (int start = 0; start < MAX_OUTPUT_CHANNELS; start++) {
        for (int count = -8; count <= m.max - 8; count++) {
          data.channelsStart = start;
          data.channelsCount = count;
          ASSERT_EQ(-1, validateModel()) << start << " " << count;
          ASSERT_EQ(count, module.channelsCount);
        }
      }
      EXPECT_LIMITS(model, module.channelsStart, 0, MAX_OUTPUT_CHANNELS - 1);
      memset(&data, 0, sizeof(data));
    }
    memset(&module, 0, sizeof(module));
  }

  // The trainer output ends at the last channel by itself
  model.trainerData.channelsCount = 8;
  model.trainerData.channelsStart = 255;
  EXPECT_EQ(-1, rtif::rtImageValidate(model));
}

TEST_F(RtImageTest, moduleTypes)
{
  // Also types that the board does not have, and both modules together: such a
  // module stays off, as on a radio without a split
  for (int internal = 0; internal < MODULE_TYPE_COUNT; internal++) {
    for (int external = 0; external < MODULE_TYPE_COUNT; external++) {
      g_model.moduleData[INTERNAL_MODULE].type = internal;
      g_model.moduleData[EXTERNAL_MODULE].type = external;
      EXPECT_EQ(-1, validateModel()) << internal << " " << external;
    }
  }
}

TEST_F(RtImageTest, invalidCalibration)
{
  for (int fill : {0x00, 0x7F, 0x80, 0xFF}) {
    memset(radio.calib, fill, sizeof(radio.calib));
    memset(radio.trainer.calib, fill, sizeof(radio.trainer.calib));
    radio.chkSum = 0;
    EXPECT_EQ(-1, rtif::rtImageValidate(radio)) << fill;
  }
}

// ---- Lua outputs that a throttle channel depends on

class LuaThrottleTest : public RtImageTest
{
 protected:
  int thr, ele;
  int mixes = 0;
  int expos = 0;

  void SetUp() override
  {
    RtImageTest::SetUp();
    memclear(&g_model, sizeof(g_model));
    thr = throttleSource2Source(0);
    ele = MIXSRC_FIRST_STICK + (thr == MIXSRC_FIRST_STICK);
  }

  static int lua(int script, int output = 0)
  {
    return MIXSRC_FIRST_LUA + script * MAX_SCRIPT_OUTPUTS + output;
  }
  static int ch(int channel) { return MIXSRC_FIRST_CH + channel; }
  static uint64_t bit(int source) { return 1ull << (source - lua(0)); }

  MixData& mix(int channel, int source)
  {
    MixData& line = g_model.mixData[mixes++];
    line.destCh = channel;
    line.srcRaw = source;
    line.weight = 100;
    return line;
  }
  ExpoData& expo(int input, int source)
  {
    ExpoData& line = g_model.expoData[expos++];
    line.mode = 3;
    line.chn = input;
    line.srcRaw = source;
    line.weight = 100;
    return line;
  }
  static int in(int input) { return MIXSRC_FIRST_INPUT + input; }
  static uint64_t outputs() { return rtif::luaThrottleOutputs(g_model); }
};

TEST_F(LuaThrottleTest, compensationIsNoThrottleChannel)
{
  mix(1, ele);
  mix(1, thr);
  mix(1, lua(0));
  EXPECT_EQ(outputs(), 0u);
  // Nor is a copy of it, or a script that has it as an input
  mix(4, ch(1));
  mix(4, lua(1));
  g_model.scriptsData[2].inputs[0].source = ch(1);
  mix(5, lua(2));
  EXPECT_EQ(outputs(), 0u);
}

TEST_F(LuaThrottleTest, compensationThroughInputs)
{
  expo(1, ele);
  expo(2, thr);
  mix(1, in(1));
  mix(1, in(2));
  mix(1, lua(0));
  EXPECT_EQ(outputs(), 0u);
  // An input with both sticks can be the one of a throttle
  expo(1, thr);
  EXPECT_EQ(outputs(), bit(lua(0)));
}

TEST_F(LuaThrottleTest, stickInALaterLine)
{
  mix(2, MIXSRC_MAX);
  mix(2, -thr);
  mix(2, lua(8, 5));
  EXPECT_EQ(outputs(), bit(lua(8, 5)));
  g_model.mixData[0].srcRaw = lua(3);
  EXPECT_EQ(outputs(), bit(lua(8, 5)) | bit(lua(3)));
}

TEST_F(LuaThrottleTest, scriptWithTheStickAsInput)
{
  g_model.scriptsData[1].inputs[3].source = thr;
  mix(2, lua(1, 2));
  mix(3, lua(0));
  EXPECT_EQ(outputs(), bit(lua(1, 2)));
  // Through an input line
  expo(4, thr);
  g_model.scriptsData[1].inputs[3].source = in(4);
  EXPECT_EQ(outputs(), bit(lua(1, 2)));
  g_model.scriptsData[1].inputs[3].source = in(5);
  EXPECT_EQ(outputs(), 0u);
}

TEST_F(LuaThrottleTest, throughAnotherChannel)
{
  mix(9, thr);
  mix(9, lua(0));
  mix(2, ch(9));
  mix(2, lua(1));
  mix(3, lua(2));
  EXPECT_EQ(outputs(), bit(lua(0)) | bit(lua(1)));
}

TEST_F(LuaThrottleTest, weightAndOffset)
{
  mix(2, thr).weight = makeSourceNumVal(lua(0), true);
  g_model.mixData[0].offset = makeSourceNumVal(-lua(1), true);
  EXPECT_EQ(outputs(), bit(lua(0)) | bit(lua(1)));
  g_model.mixData[0].srcRaw = in(2);
  expo(2, thr).weight = makeSourceNumVal(lua(2), true);
  g_model.expoData[0].offset = makeSourceNumVal(lua(3), true);
  EXPECT_EQ(outputs(),
            bit(lua(0)) | bit(lua(1)) | bit(lua(2)) | bit(lua(3)));
  // Not a source but a number
  g_model.mixData[0].weight = makeSourceNumVal(lua(0));
  EXPECT_EQ(outputs(), bit(lua(1)) | bit(lua(2)) | bit(lua(3)));
}

TEST_F(LuaThrottleTest, selectedChannel)
{
  mix(2, thr);
  mix(2, lua(0));
  mix(5, ele);
  mix(5, lua(1));
  g_model.thrTraceSrc = MAX_POTS + 1 + 5;
  EXPECT_EQ(outputs(), bit(lua(1)));
  g_model.thrTraceSrc = 1;  // a pot
  EXPECT_EQ(outputs(), 0u);
  mix(6, MIXSRC_FIRST_POT);
  mix(6, lua(2));
  EXPECT_EQ(outputs(), bit(lua(2)));
}

TEST_F(LuaThrottleTest, channelsThatUseEachOther)
{
  mix(2, thr);
  mix(2, ch(3));
  mix(3, ch(2));
  mix(3, lua(4));
  EXPECT_EQ(outputs(), bit(lua(4)));
}

TEST_F(RtImageTest, flexSwitches)
{
  auto expectInputs = [&](int first, int second) {
    rtif::rtImageSetFlexSwitches(radio);
    const int inputs[DATA_FLEX_SWITCHES] = {first, second, 0xFF, 0xFF};
    for (int i = 0; i < DATA_FLEX_SWITCHES; i++)
      EXPECT_EQ(inputs[i], radio.flexSwitchInputs[i]) << i;
    EXPECT_EQ(-1, rtif::rtImageValidate(radio));
  };

  switchInit();
  expectInputs(0xFF, 0xFF);

  if (MAX_FLEX_SWITCHES < 2 || adcGetMaxInputs(ADC_INPUT_FLEX) < 2) return;
  const uint32_t crc = rtif::rtImageCrc(radio);

  g_eeGeneral.potsConfig = FLEX_SWITCH | (FLEX_SWITCH << POT_CFG_BITS);
  switchConfigFlex_raw(0, 1);
  expectInputs(1, 0xFF);
  EXPECT_NE(crc, rtif::rtImageCrc(radio));
  switchConfigFlex_raw(1, 0);
  expectInputs(1, 0);

  switchConfigFlex_raw(0, -1);
  switchConfigFlex_raw(1, -1);
  expectInputs(0xFF, 0xFF);
  EXPECT_EQ(crc, rtif::rtImageCrc(radio));
}

// Bit by bit
static uint32_t crc32Reference(const void* data, size_t size)
{
  uint32_t crc = ~0u;
  for (auto p = (const uint8_t*)data; size--; p++) {
    crc ^= *p;
    for (int i = 0; i < 8; i++) crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320 : 0);
  }
  return ~crc;
}

TEST_F(RtImageTest, crc32)
{
  EXPECT_EQ(0xCBF43926u, ~rtif::crc32Add(~0u, "123456789", 9));
  EXPECT_EQ(0xA58B899Cu, ~rtif::crc32Add(~0u, "model1.yml", 10));

  std::mt19937 random(8);
  for (int n = 0; n < 100; n++) {
    fillRandom(model, random);
    ASSERT_EQ(crc32Reference(&model, sizeof(model)),
              ~rtif::crc32Add(~0u, &model, sizeof(model)));
  }

  // no masked value in use: the CRC of all bytes
  memset(radio.customFn, 0, sizeof(radio.customFn));
  EXPECT_EQ(~rtif::crc32Add(~0u, &radio, sizeof(radio)),
            rtif::rtImageCrc(radio));
}

TEST_F(RtImageTest, crcOfModel)
{
  std::mt19937 random(4);
  fillRandom(model, random);
  // The bits that shall not change the CRC
  static ModelCoreData mask;
  memset(&mask, 0, sizeof(mask));

  for (int i = 0; i < MAX_TIMERS; i++) model.timers[i].persistent = i;
  mask.timers[1].value = ~0;
  mask.timers[2].value = ~0;

  for (int i = 0; i < MAX_LOGICAL_SWITCHES; i++) mask.logicalSw[i].lsState = 1;

  for (int i = 0; i < MAX_SPECIAL_FUNCTIONS; i++) {
    model.customFn[i].func = i < 32 ? i : FUNC_PUSH_CUST_SWITCH;
    if (i == FUNC_PUSH_CUST_SWITCH || i >= 32) mask.customFn[i].all.val2 = ~0;
  }

  for (auto& flightMode : mask.flightModeData) {
    for (auto& trim : flightMode.trim) {
      trim.value = ~0;
      trim.mode = TRIM_MODE_NONE;  // all bits
    }
    memset(flightMode.gvars, 0xFF, sizeof(flightMode.gvars));
  }

  memset(mask.failsafeChannels, 0xFF, sizeof(mask.failsafeChannels));

  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    auto& sensor = model.telemetrySensors[i];
    sensor.type = i % 4 / 2;
    sensor.persistent = i % 2;
    if (sensor.type == TELEM_TYPE_CALCULATED && sensor.persistent)
      mask.telemetrySensors[i].id = 0xFFFF;
  }

  for (auto& cfs : mask.customSwitches) cfs.state = 1;
  mask.sfPushState = 0xFF;

  expectMask(model, mask);
}

TEST_F(RtImageTest, crcOfRadio)
{
  std::mt19937 random(5);
  fillRandom(radio, random);
  static RadioCoreData mask;
  memset(&mask, 0, sizeof(mask));

  for (int i = 0; i < MAX_SPECIAL_FUNCTIONS; i++) {
    radio.customFn[i].func = i < 32 ? i : FUNC_PUSH_CUST_SWITCH;
    if (i == FUNC_PUSH_CUST_SWITCH || i >= 32) mask.customFn[i].all.val2 = ~0;
  }

  expectMask(radio, mask);
}

// An accepted image must not make the RT read or write foreign memory. To find
// it reliably, compile all sources with -fsanitize=address,bounds,
// integer-divide-by-zero: TESTS_ASAN covers only this directory.
TEST_F(RtImageTest, changedImages)
{
  std::mt19937 random(6);
  int accepted = 0, refused = 0;

  for (auto name : modelFiles) {
    for (int n = 0; n < 60; n++) {
      SCOPED_TRACE(std::string(name) + " " + std::to_string(n));
      MIXER_RESET();
      loadModelFile(name);
      model = g_model;
      for (int i = 1 + random() % 4; i > 0; i--)
        ((uint8_t*)&model)[random() % sizeof(model)] = random();

      if (rtif::rtImageValidate(model) >= 0) {
        refused++;
        continue;
      }
      accepted++;

      (ModelCoreData&)g_model = model;
      loadCurves();
      logicalSwitchesInit(false);
      customFunctionsReset();
      flightReset(false);
      for (int tick = 0; tick < 1000; tick++) {
        evalMixes(1);
        g_tmr10ms++;
      }
      setupPulsesPPMTrainer();
    }
  }
  EXPECT_GT(accepted, 100);
  EXPECT_GT(refused, 10);
}

TEST_F(RtImageTest, randomImages)
{
  std::mt19937 random(7);
  for (int n = 0; n < 1000; n++) {
    fillRandom(model, random);
    EXPECT_GE(rtif::rtImageValidate(model), 0) << n;
    fillRandom(radio, random);
    EXPECT_GE(rtif::rtImageValidate(radio), 0) << n;
  }
}

// Every byte with several values: the reported offset is in the image
template <class T>
static void changeEachByte(T& image)
{
  ASSERT_EQ(-1, rtif::rtImageValidate(image));
  auto p = (uint8_t*)&image;
  for (size_t i = 0; i < sizeof(image); i++) {
    const uint8_t old = p[i];
    for (int v : {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x7F, 0x80,
                  0xFF}) {
      p[i] = v;
      EXPECT_LT(rtif::rtImageValidate(image), int(sizeof(image)));
    }
    p[i] = old;
  }
  EXPECT_EQ(-1, rtif::rtImageValidate(image));
}

TEST_F(RtImageTest, eachByteChanged)
{
  changeEachByte(model);
  changeEachByte(radio);
}

#endif
