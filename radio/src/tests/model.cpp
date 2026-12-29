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

#include "gtests.h"

#include "storage/yaml/yaml_tree_walker.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_bits.h"
#include "mixes.h"
#include "names.h"
#include "gvars.h"

#include <string>

extern void setDefaultGVars();

static const char* _model_config[] =
  {
    // As written by radio firmware - always enclosed in double quotes
    "header: \n"
    "   name: \"Tst Name\"\n",         // no embedded double quote

    "header: \n"
    "   name: \"Tst \\x22 Name\"\n",   // embedded and encoded double quote

    // As written by Companion - only enclosed in double quotes when necessary
    "header: \n"
    "   name: Tst Name\n",             // no embedded double quote

    "header: \n"
    "   name: Tst \" Name\n",          // embedded double quote in string

    "header: \n"
    "   name: \"\\\"Tst Name\"\n",     // embedded double quote at start of string
  };

static void loadModelYamlStr(const char* str)
{
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);

  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);

  size_t len = strlen(str);
  yp.parse(str, len);
}

static char* modelName()
{
  static char name[LEN_MODEL_NAME + 1];
  strncpy(name, g_model.header.name, LEN_MODEL_NAME);
  name[LEN_MODEL_NAME] = 0;
  return name;
}

TEST(Model, testModelNameParse)
{
  loadModelYamlStr(_model_config[0]);
  EXPECT_STREQ(modelName(), "Tst Name");
  loadModelYamlStr(_model_config[1]);
  EXPECT_STREQ(modelName(), "Tst \" Name");
  loadModelYamlStr(_model_config[2]);
  EXPECT_STREQ(modelName(), "Tst Name");
  loadModelYamlStr(_model_config[3]);
  EXPECT_STREQ(modelName(), "Tst \" Name");
  loadModelYamlStr(_model_config[4]);
  EXPECT_STREQ(modelName(), "\"Tst Name");
}

// Legacy GVar format: GV1..GV9 (1-based) and -GV1..-GV9
TEST(Model, testLegacyGVarWeight)
{
  modelArenaInit();

  // Positive GVar: GV6 → 0-based index 5
  loadModelYamlStr(
    "mixData:\n"
    " -\n"
    "   weight: GV6\n"
    "   destCh: 0\n"
  );

  MixData* mix = mixAddress(0);
  ASSERT_NE(mix, nullptr);
  EXPECT_TRUE(mix->weight.isSource);
  EXPECT_EQ(mix->weight.srcType, SOURCE_TYPE_GVAR);

  SourceRef ref = mix->weight.toSourceRef();
  EXPECT_EQ(ref.type, SOURCE_TYPE_GVAR);
  EXPECT_EQ(ref.index, 5);  // GV6 is 1-based → index 5
  EXPECT_FALSE(ref.isInverted());

  // Negative GVar: -GV6 → 0-based index 5, inverted
  modelArenaInit();
  loadModelYamlStr(
    "mixData:\n"
    " -\n"
    "   weight: -GV6\n"
    "   destCh: 0\n"
  );

  mix = mixAddress(0);
  ASSERT_NE(mix, nullptr);
  EXPECT_TRUE(mix->weight.isSource);
  EXPECT_EQ(mix->weight.srcType, SOURCE_TYPE_GVAR);

  ref = mix->weight.toSourceRef();
  EXPECT_EQ(ref.type, SOURCE_TYPE_GVAR);
  EXPECT_EQ(ref.index, 5);  // GV6 is 1-based → index 5
  EXPECT_TRUE(ref.isInverted());

  // New format: gv(5) → 0-based index 5
  modelArenaInit();
  loadModelYamlStr(
    "mixData:\n"
    " -\n"
    "   weight: \"gv(5)\"\n"
    "   destCh: 0\n"
  );

  mix = mixAddress(0);
  ASSERT_NE(mix, nullptr);
  EXPECT_TRUE(mix->weight.isSource);

  ref = mix->weight.toSourceRef();
  EXPECT_EQ(ref.type, SOURCE_TYPE_GVAR);
  EXPECT_EQ(ref.index, 5);
  EXPECT_FALSE(ref.isInverted());

  // New format inverted: !gv(5) → 0-based index 5, inverted
  modelArenaInit();
  loadModelYamlStr(
    "mixData:\n"
    " -\n"
    "   weight: \"!gv(5)\"\n"
    "   destCh: 0\n"
  );

  mix = mixAddress(0);
  ASSERT_NE(mix, nullptr);
  EXPECT_TRUE(mix->weight.isSource);

  ref = mix->weight.toSourceRef();
  EXPECT_EQ(ref.type, SOURCE_TYPE_GVAR);
  EXPECT_EQ(ref.index, 5);
  EXPECT_TRUE(ref.isInverted());
}

// Helper: write model YAML to a std::string
static std::string writeModelYamlToString()
{
  std::string result;
  auto writer = [](void* opaque, const char* str, size_t len) -> bool {
    auto* s = reinterpret_cast<std::string*>(opaque);
    s->append(str, len);
    return true;
  };

  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
  tree.generate(writer, &result);
  return result;
}

// Test reading old YAML format: gvar values nested inside flightModeData
TEST(Model, readGVarsNestedInFlightModes)
{
  modelArenaInit();
  setDefaultGVars();

  loadModelYamlStr(
    "flightModeData:\n"
    "   0:\n"
    "      gvars:\n"
    "         0:\n"
    "            val: 100\n"
    "         2:\n"
    "            val: -50\n"
    "   1:\n"
    "      name: \"FM1\"\n"
    "      gvars:\n"
    "         0:\n"
    "            val: 200\n"
  );

  // FM0 gvar values
  EXPECT_EQ(GVAR_VALUE(0, 0), 100);
  EXPECT_EQ(GVAR_VALUE(1, 0), 0);      // default
  EXPECT_EQ(GVAR_VALUE(2, 0), -50);

  // FM1 gvar values
  EXPECT_EQ(GVAR_VALUE(0, 1), 200);

  // FM1 name
  EXPECT_STREQ(nameGet(NAME_FLIGHT_MODE, 1), "FM1");

  // Unmodified FMs should keep defaults
  EXPECT_EQ(GVAR_VALUE(0, 2), GVAR_MAX + 1);
}

// Test writing old YAML format: gvar values appear nested inside flightModeData
TEST(Model, writeGVarsNestedInFlightModes)
{
  modelArenaInit();
  setDefaultGVars();

  // Set some gvar values
  *gvarValueAllocAt(0, 0) = 42;     // FM0, GV0
  *gvarValueAllocAt(1, 1) = 123;    // FM1, GV1

  std::string yaml = writeModelYamlToString();

  // Should contain gvars nested under flightModeData
  EXPECT_NE(yaml.find("flightModeData:"), std::string::npos)
      << "flightModeData not found in YAML output";

  // FM0 should have gvar 0 with val 42
  EXPECT_NE(yaml.find("val: 42"), std::string::npos)
      << "FM0 GV0 value not found in YAML output";

  // FM1 should have gvar 1 with val 123
  EXPECT_NE(yaml.find("val: 123"), std::string::npos)
      << "FM1 GV1 value not found in YAML output";

  // Should NOT contain top-level gvarValues
  EXPECT_EQ(yaml.find("gvarValues:"), std::string::npos)
      << "Top-level gvarValues should not appear in YAML output";
}

// Test full round-trip: write → read → verify
TEST(Model, gvarYamlRoundTrip)
{
  modelArenaInit();
  setDefaultGVars();

  // Set diverse gvar values across multiple FMs
  *gvarValueAllocAt(0, 0) = 500;     // FM0, GV0
  *gvarValueAllocAt(2, 0) = -100;    // FM0, GV2
  *gvarValueAllocAt(0, 1) = 200;     // FM1, GV0
  *gvarValueAllocAt(3, 2) = -1024;   // FM2, GV3

  // Write to YAML string
  std::string yaml = writeModelYamlToString();

  // Clear model and reinitialize
  memset(&g_model, 0, sizeof(g_model));
  modelArenaInit();
  setDefaultGVars();

  // Verify all gvar values are at defaults
  EXPECT_EQ(GVAR_VALUE(0, 0), 0);
  EXPECT_EQ(GVAR_VALUE(0, 1), GVAR_MAX + 1);

  // Parse the YAML back
  loadModelYamlStr(yaml.c_str());

  // Verify all values survived the round-trip
  EXPECT_EQ(GVAR_VALUE(0, 0), 500);
  EXPECT_EQ(GVAR_VALUE(2, 0), -100);
  EXPECT_EQ(GVAR_VALUE(0, 1), 200);
  EXPECT_EQ(GVAR_VALUE(3, 2), -1024);

  // Unset values should remain at defaults
  EXPECT_EQ(GVAR_VALUE(1, 0), 0);           // FM0 default = 0
  EXPECT_EQ(GVAR_VALUE(1, 1), GVAR_MAX + 1); // FM1+ default = inherit
}

// Start every YAML test from an empty model and arena
static void resetModel()
{
  memclear(&g_model, sizeof(g_model));
  modelArenaInit();
}

TEST(Model, legacySwitchWarningState)
{
  // switchWarningState is the legacy format (2.10 and older factory models).
  // It must be decoded with the same 2-bit layout as ModelData::switchWarning.
  // Only SA/SB are used, as some targets (e.g. nb4p) have no other switches.
  resetModel();
  loadModelYamlStr("switchWarningState: AuBu\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 1);  // SA up
  EXPECT_EQ(g_model.getSwitchWarning(1), 1);  // SB up

  resetModel();
  loadModelYamlStr("switchWarningState: AdB-\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 3);  // SA down
  EXPECT_EQ(g_model.getSwitchWarning(1), 2);  // SB mid

  resetModel();
  loadModelYamlStr("switchWarningState: Bd\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 0);  // SA not checked
  EXPECT_EQ(g_model.getSwitchWarning(1), 3);  // SB down

  // trailing switch without state is ignored
  resetModel();
  loadModelYamlStr("switchWarningState: AuB\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 1);  // SA up
  EXPECT_EQ(g_model.getSwitchWarning(1), 0);  // SB not checked

  // unknown switches are skipped, following entries are still decoded
  resetModel();
  loadModelYamlStr("switchWarningState: AuZuBd\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 1);  // SA up
  EXPECT_EQ(g_model.getSwitchWarning(1), 3);  // SB down
}

static ValueOrSource vosSource(uint8_t type, uint16_t index, bool inverted = false)
{
  ValueOrSource v = {};
  v.setSource(SourceRef_(type, index, inverted ? SOURCE_FLAG_INVERTED : 0));
  return v;
}

static ValueOrSource vosNumber(int16_t value)
{
  ValueOrSource v = {};
  v.setNumeric(value);
  return v;
}

static void expectVos(const ValueOrSource& actual, const ValueOrSource& expected,
                      const char* what)
{
  EXPECT_EQ(actual.isSource, expected.isSource) << what;
  EXPECT_EQ(actual.value, expected.value) << what;
  if (expected.isSource) EXPECT_EQ(actual.srcType, expected.srcType) << what;
}

static void setLimit(int ch, ValueOrSource min, ValueOrSource max,
                     ValueOrSource offset)
{
  g_model.limitData[ch].min = min;
  g_model.limitData[ch].max = max;
  g_model.limitData[ch].offset = offset;
}

static void expectLimit(int ch, ValueOrSource min, ValueOrSource max,
                        ValueOrSource offset)
{
  SCOPED_TRACE(ch);
  expectVos(g_model.limitData[ch].min, min, "min");
  expectVos(g_model.limitData[ch].max, max, "max");
  expectVos(g_model.limitData[ch].offset, offset, "offset");
}

// Write g_model to YAML, then load it back into an empty model
static std::string yamlRoundTrip()
{
  std::string yaml = writeModelYamlToString();
  resetModel();
  loadModelYamlStr(yaml.c_str());
  return yaml;
}

TEST(Model, limitGVarLegacyParse)
{
  resetModel();
  loadModelYamlStr(
      "limitData:\n"
      "  0:\n"
      "    min: GV1\n"
      "    max: -GV10\n"
      "    offset: -15\n"
      "  1:\n"
      "    min: -250\n"
      "    max: 120\n"
      "    offset: GV2\n");

  expectLimit(0, vosSource(SOURCE_TYPE_GVAR, 0),
              vosSource(SOURCE_TYPE_GVAR, 9, true), vosNumber(-15));
  expectLimit(1, vosNumber(-250), vosNumber(120),
              vosSource(SOURCE_TYPE_GVAR, 1));
}

TEST(Model, limitSourcesRoundTrip)
{
  resetModel();
  setLimit(0, vosSource(SOURCE_TYPE_GVAR, 2),
           vosSource(SOURCE_TYPE_GVAR, 1, true),
           vosSource(SOURCE_TYPE_CHANNEL, 3));
  setLimit(1, vosNumber(-250), vosNumber(499), vosNumber(-1000));

  std::string yaml = yamlRoundTrip();
  EXPECT_NE(yaml.find("gv(2)"), std::string::npos);

  expectLimit(0, vosSource(SOURCE_TYPE_GVAR, 2),
              vosSource(SOURCE_TYPE_GVAR, 1, true),
              vosSource(SOURCE_TYPE_CHANNEL, 3));
  expectLimit(1, vosNumber(-250), vosNumber(499), vosNumber(-1000));
}

TEST(Model, legacyGVarWeightsKeepTheirIndex)
{
  resetModel();
  // "GV10" and above used to be read as GV1
  loadModelYamlStr(
      "mixData:\n"
      "  - weight: GV10\n"
      "    offset: -GV15\n"
      "    destCh: 0\n"
      "    srcRaw: I0\n");

  MixData* mix = mixAddress(0);
  ASSERT_NE(mix, nullptr);
  expectVos(mix->weight, vosSource(SOURCE_TYPE_GVAR, 9), "weight");
  expectVos(mix->offset, vosSource(SOURCE_TYPE_GVAR, 14, true), "offset");
}

TEST(Model, limitNumberBoundariesRoundTrip)
{
  resetModel();
  const int vals[] = {-1000, -500, -1, 0, 1, 500, 1000};
  for (int i = 0; i < 7; i++)
    setLimit(i, vosNumber(vals[i]), vosNumber(-vals[i]), vosNumber(vals[i]));

  yamlRoundTrip();
  for (int i = 0; i < 7; i++)
    expectLimit(i, vosNumber(vals[i]), vosNumber(-vals[i]), vosNumber(vals[i]));
}

TEST(Model, limitInvertedSourceRoundTrip)
{
  resetModel();
  setLimit(0, vosSource(SOURCE_TYPE_MAX, 0, true),
           vosSource(SOURCE_TYPE_GVAR, MAX_GVARS - 1, true),
           vosSource(SOURCE_TYPE_GVAR, MAX_GVARS - 1));

  yamlRoundTrip();
  expectLimit(0, vosSource(SOURCE_TYPE_MAX, 0, true),
              vosSource(SOURCE_TYPE_GVAR, MAX_GVARS - 1, true),
              vosSource(SOURCE_TYPE_GVAR, MAX_GVARS - 1));
}

// Text as written by Companion (sources unquoted unless they need it)
TEST(Model, limitCompanionFormatParses)
{
  resetModel();
  loadModelYamlStr(
      "limitData:\n"
      "  0:\n"
      "    min: gv(2)\n"
      "    max: \"!gv(8)\"\n"
      "    revert: 0\n"
      "    offset: ch(3)\n"
      "  1:\n"
      "    min: 200\n"
      "    max: 200\n"
      "    offset: -35\n");

  expectLimit(0, vosSource(SOURCE_TYPE_GVAR, 2),
              vosSource(SOURCE_TYPE_GVAR, 8, true),
              vosSource(SOURCE_TYPE_CHANNEL, 3));
  expectLimit(1, vosNumber(200), vosNumber(200), vosNumber(-35));
}

// The highest valid sources, plain and inverted, must survive the YAML text
TEST(Model, limitSourceExtremesRoundTrip)
{
  const SourceRef srcs[] = {
      SourceRef_(SOURCE_TYPE_INPUT, 0),
      SourceRef_(SOURCE_TYPE_CHANNEL, 0),
      SourceRef_(SOURCE_TYPE_CHANNEL, MAX_OUTPUT_CHANNELS - 1),
      SourceRef_(SOURCE_TYPE_GVAR, 0),
      SourceRef_(SOURCE_TYPE_GVAR, MAX_GVARS - 1),
      SourceRef_(SOURCE_TYPE_TX_VOLTAGE, 0),
      SourceRef_(SOURCE_TYPE_TELEMETRY, 0),
      SourceRef_(SOURCE_TYPE_TELEMETRY, 3 * MAX_TELEMETRY_SENSORS - 1),
  };
  for (const auto& s : srcs) {
    for (bool inv : {false, true}) {
      SCOPED_TRACE(testing::Message() << (int)s.type << ":" << s.index << (inv ? "!" : ""));
      resetModel();
      g_model.limitData[0].max = vosSource(s.type, s.index, inv);
      yamlRoundTrip();
      expectVos(g_model.limitData[0].max, vosSource(s.type, s.index, inv), "max");
    }
  }
}

// Stored values are relative to -/+100%: extended limits reach -/+500, subtrim -/+1000
TEST(Model, limitExtendedRangeRoundTrip)
{
  resetModel();
  setLimit(0, vosNumber(-LIMIT_EXT_MAX + LIMIT_STD_MAX),  // -150%
           vosNumber(LIMIT_EXT_MAX - LIMIT_STD_MAX),      // +150%
           vosNumber(-LIMIT_STD_MAX));
  setLimit(1, vosNumber(LIMIT_STD_MAX),                   // 0%
           vosNumber(-LIMIT_STD_MAX), vosNumber(LIMIT_STD_MAX));

  yamlRoundTrip();
  EXPECT_EQ(LIMIT_MIN(&g_model.limitData[0]), -LIMIT_EXT_MAX);
  EXPECT_EQ(LIMIT_MAX(&g_model.limitData[0]), LIMIT_EXT_MAX);
  EXPECT_EQ(LIMIT_OFS(&g_model.limitData[0]), -LIMIT_STD_MAX);
  EXPECT_EQ(LIMIT_MIN(&g_model.limitData[1]), 0);
  EXPECT_EQ(LIMIT_MAX(&g_model.limitData[1]), 0);
  EXPECT_EQ(LIMIT_OFS(&g_model.limitData[1]), LIMIT_STD_MAX);
}

// Every source, including the last telemetry sensor, must survive a YAML
// round trip in each field that can hold one
TEST(Model, sourceFieldsRoundTripAllSources)
{
  const SourceRef srcs[] = {
      SourceRef_(SOURCE_TYPE_STICK, 0),
      SourceRef_(SOURCE_TYPE_GVAR, 0),
      SourceRef_(SOURCE_TYPE_GVAR, MAX_GVARS - 1),
      SourceRef_(SOURCE_TYPE_TELEMETRY, 0),
      SourceRef_(SOURCE_TYPE_TELEMETRY, 3 * MAX_TELEMETRY_SENSORS - 2),
      SourceRef_(SOURCE_TYPE_TELEMETRY, 3 * MAX_TELEMETRY_SENSORS - 1),
  };
  for (const auto& s : srcs) {
    for (bool inv : {false, true}) {
      SCOPED_TRACE(testing::Message() << (int)s.type << ":" << s.index << (inv ? "!" : ""));
      SourceRef ref = SourceRef_(s.type, s.index, inv ? SOURCE_FLAG_INVERTED : 0);
      SourceRef neg = SourceRef_(s.type, s.index, inv ? 0 : SOURCE_FLAG_INVERTED);
      resetModel();

      ExpoData* expo = expoAllocAt(0);
      expo->mode = 3;
      expo->srcRaw = ref;
      expo->weight.setSource(ref);
      expo->offset.setSource(neg);
      expo->curve.value.setSource(ref);

      MixData* mix = mixAllocAt(0);
      mix->srcRaw = SourceRef_(SOURCE_TYPE_INPUT, 0);
      mix->weight.setSource(ref);
      mix->offset.setSource(neg);
      mix->curve.value.setSource(ref);

      LogicalSwitchData* ls = lswAllocAt(0);
      ls->func = LS_FUNC_VPOS;
      ls->v1.source = ref;
      ls->v2.value = 10;
      ls = lswAllocAt(1);
      ls->func = LS_FUNC_GREATER;
      ls->v1.source = ref;
      ls->v2.source = neg;

      CustomFunctionData* cfn = customFnAllocAt(0);
      cfn->swtch = SwitchRef_(SWITCH_TYPE_ON, 0);
      cfn->func = FUNC_PLAY_VALUE;
      cfn->all.val.source = ref;

      yamlRoundTrip();

      // A field too narrow for the source would truncate both copies alike,
      // so compare with the intended source
      EXPECT_EQ(expoAddress(0)->srcRaw, ref);
      EXPECT_EQ(expoAddress(0)->weight.toSourceRef(), ref);
      EXPECT_EQ(expoAddress(0)->offset.toSourceRef(), neg);
      EXPECT_EQ(expoAddress(0)->curve.value.toSourceRef(), ref);
      EXPECT_EQ(mixAddress(0)->weight.toSourceRef(), ref);
      EXPECT_EQ(mixAddress(0)->offset.toSourceRef(), neg);
      EXPECT_EQ(mixAddress(0)->curve.value.toSourceRef(), ref);
      EXPECT_EQ(lswAddress(0)->v1.source, ref);
      EXPECT_EQ(lswAddress(0)->v2.value, 10);
      EXPECT_EQ(lswAddress(1)->v1.source, ref);
      EXPECT_EQ(lswAddress(1)->v2.source, neg);
      EXPECT_EQ(customFnAddress(0)->all.val.source, ref);
    }
  }
}

// Pre 2.9 models store the input trim source as carryTrim. r_carryTrim writes
// at its own offset, so it must stay just before ExpoData::trimSource.
TEST(Model, expoLegacyCarryTrim)
{
  resetModel();
  loadModelYamlStr(
      "expoData:\n"
      "  - mode: 3\n"
      "    srcRaw: I0\n"
      "    weight: 100\n"
      "    offset: -7\n"
      "    carryTrim: -2\n");

  const ExpoData* expo = expoAddress(0);
  EXPECT_EQ(expo->trimSource, -2);
  expectVos(expo->weight, vosNumber(100), "weight");
  expectVos(expo->offset, vosNumber(-7), "offset");
  EXPECT_EQ(expo->srcRaw, SourceRef_(SOURCE_TYPE_INPUT, 0));
}

// Fill every field so a field overlapping another, or a YAML node out of step
// with the struct layout, changes the round-tripped bytes
TEST(Model, mixExpoAllFieldsRoundTrip)
{
  resetModel();
  const SourceRef lastTelem =
      SourceRef_(SOURCE_TYPE_TELEMETRY, 3 * MAX_TELEMETRY_SENSORS - 1);

  MixData mix;
  memclear(&mix, sizeof(mix));
  mix.destCh = MAX_OUTPUT_CHANNELS - 1;
  mix.srcRaw = lastTelem;
  mix.carryTrim = 1;
  mix.mixWarn = 3;
  mix.mltpx = MLTPX_REPL;
  mix.delayPrec = 1;
  mix.speedPrec = 1;
  mix.flightModes = 0x155;
  mix.weight.setSource(SourceRef_(lastTelem.type, lastTelem.index, SOURCE_FLAG_INVERTED));
  mix.offset.setNumeric(-1023);
  mix.delayUp = 201;
  mix.swtch = SwitchRef_(SWITCH_TYPE_SWITCH, 2, SWITCH_FLAG_INVERTED);
  mix.curve.type = CURVE_REF_CUSTOM;
  mix.curve.value.setNumeric(-MAX_CURVES);
  mix.delayDown = 202;
  mix.speedUp = 203;
  mix.speedDown = 204;
  *mixAllocAt(0) = mix;
  nameSet(NAME_MIX, 0, "MixNm");

  ExpoData expo;
  memclear(&expo, sizeof(expo));
  expo.mode = 3;
  expo.scale = 0x3FFF;
  expo.flightModes = 0x0AA;
  expo.srcRaw = SourceRef_(lastTelem.type, lastTelem.index, SOURCE_FLAG_INVERTED);
  expo.weight.setNumeric(1023);
  expo.trimSource = -32;
  expo.offset.setSource(SourceRef_(lastTelem.type, lastTelem.index, SOURCE_FLAG_INVERTED));
  expo.swtch = SwitchRef_(SWITCH_TYPE_SWITCH, 2, SWITCH_FLAG_INVERTED);
  expo.curve.type = CURVE_REF_DIFF;
  expo.curve.value.setNumeric(-100);
  expo.chn = 31;
  *expoAllocAt(0) = expo;
  nameSet(NAME_EXPO, 0, "ExpNm");

  std::string yaml = yamlRoundTrip();

  EXPECT_EQ(memcmp(mixAddress(0), &mix, sizeof(MixData)), 0) << yaml;
  EXPECT_EQ(memcmp(expoAddress(0), &expo, sizeof(ExpoData)), 0) << yaml;
  EXPECT_STREQ(nameGet(NAME_MIX, 0), "MixNm") << yaml;
  EXPECT_STREQ(nameGet(NAME_EXPO, 0), "ExpNm") << yaml;
}
