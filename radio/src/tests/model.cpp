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

TEST(Model, legacySwitchWarningState)
{
  // switchWarningState is the legacy format (2.10 and older factory models).
  // It must be decoded with the same 2-bit layout as ModelData::switchWarning.
  // Only SA/SB are used, as some targets (e.g. nb4p) have no other switches.
  memset(&g_model, 0, sizeof(g_model));
  loadModelYamlStr("switchWarningState: AuBu\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 1);  // SA up
  EXPECT_EQ(g_model.getSwitchWarning(1), 1);  // SB up

  memset(&g_model, 0, sizeof(g_model));
  loadModelYamlStr("switchWarningState: AdB-\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 3);  // SA down
  EXPECT_EQ(g_model.getSwitchWarning(1), 2);  // SB mid

  memset(&g_model, 0, sizeof(g_model));
  loadModelYamlStr("switchWarningState: Bd\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 0);  // SA not checked
  EXPECT_EQ(g_model.getSwitchWarning(1), 3);  // SB down

  // trailing switch without state is ignored
  memset(&g_model, 0, sizeof(g_model));
  loadModelYamlStr("switchWarningState: AuB\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 1);  // SA up
  EXPECT_EQ(g_model.getSwitchWarning(1), 0);  // SB not checked

  // unknown switches are skipped, following entries are still decoded
  memset(&g_model, 0, sizeof(g_model));
  loadModelYamlStr("switchWarningState: AuZuBd\n");
  EXPECT_EQ(g_model.getSwitchWarning(0), 1);  // SA up
  EXPECT_EQ(g_model.getSwitchWarning(1), 3);  // SB down
}

TEST(Model, limitGVarLegacyParse)
{
  memclear(&g_model, sizeof(g_model));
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

  EXPECT_EQ(g_model.limitData[0].min, vosSource(SourceRef_(SOURCE_TYPE_GVAR, 0)));
  EXPECT_EQ(g_model.limitData[0].max, vosSource(SourceRef_(SOURCE_TYPE_GVAR, 9, SOURCE_FLAG_INVERTED)));
  EXPECT_EQ(g_model.limitData[0].offset, vosNumber(-15));

  EXPECT_EQ(g_model.limitData[1].min, vosNumber(-250));
  EXPECT_EQ(g_model.limitData[1].max, vosNumber(120));
  EXPECT_EQ(g_model.limitData[1].offset, vosSource(SourceRef_(SOURCE_TYPE_GVAR, 1)));
}

static bool stringWriter(void* opaque, const char* str, size_t len)
{
  static_cast<std::string*>(opaque)->append(str, len);
  return true;
}

TEST(Model, limitSourcesRoundTrip)
{
  memclear(&g_model, sizeof(g_model));
  ModelData src;
  memclear(&src, sizeof(src));
  src.limitData[0].min = vosSource(SourceRef_(SOURCE_TYPE_GVAR, 2));
  src.limitData[0].max = vosSource(SourceRef_(SOURCE_TYPE_GVAR, 1, SOURCE_FLAG_INVERTED));
  src.limitData[0].offset = vosSource(SourceRef_(SOURCE_TYPE_CHANNEL, 3));
  src.limitData[1].min = vosNumber(-250);
  src.limitData[1].max = vosNumber(499);
  src.limitData[1].offset = vosNumber(-1000);

  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&src);
  ASSERT_TRUE(tree.generate(stringWriter, &yaml));
  EXPECT_NE(yaml.find("gv(2)"), std::string::npos);

  ModelData dst;
  memclear(&dst, sizeof(dst));
  loadModelYamlStr(yaml.c_str());
  for (int i = 0; i < 2; i++) {
    EXPECT_EQ(g_model.limitData[i].min, src.limitData[i].min) << i;
    EXPECT_EQ(g_model.limitData[i].max, src.limitData[i].max) << i;
    EXPECT_EQ(g_model.limitData[i].offset, src.limitData[i].offset) << i;
  }
}

TEST(Model, legacyGVarWeightsKeepTheirIndex)
{
  memclear(&g_model, sizeof(g_model));
  // "GV10" and above used to be read as GV1
  loadModelYamlStr(
      "mixData:\n"
      "  - weight: GV10\n"
      "    offset: -GV15\n"
      "    destCh: 0\n"
      "    srcRaw: Rud\n");

  EXPECT_EQ(g_model.mixData[0].weight, vosSource(SourceRef_(SOURCE_TYPE_GVAR, 9)));
  EXPECT_EQ(g_model.mixData[0].offset, vosSource(SourceRef_(SOURCE_TYPE_GVAR, 14, SOURCE_FLAG_INVERTED)));
}

TEST(Model, limitNumberBoundariesRoundTrip)
{
  memclear(&g_model, sizeof(g_model));
  ModelData src;
  memclear(&src, sizeof(src));
  const int vals[] = {-1000, -500, -1, 0, 1, 500, 1000};
  for (int i = 0; i < 7; i++) {
    src.limitData[i].min = vosNumber(vals[i]);
    src.limitData[i].max = vosNumber(-vals[i]);
    src.limitData[i].offset = vosNumber(vals[i]);
  }

  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&src);
  ASSERT_TRUE(tree.generate(stringWriter, &yaml));

  loadModelYamlStr(yaml.c_str());
  for (int i = 0; i < 7; i++) {
    EXPECT_EQ(g_model.limitData[i].min, src.limitData[i].min) << i;
    EXPECT_EQ(g_model.limitData[i].max, src.limitData[i].max) << i;
    EXPECT_EQ(g_model.limitData[i].offset, src.limitData[i].offset) << i;
  }
}

TEST(Model, limitInvertedSourceRoundTrip)
{
  memclear(&g_model, sizeof(g_model));
  ModelData src;
  memclear(&src, sizeof(src));
  src.limitData[0].min = vosSource(SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX, SOURCE_FLAG_INVERTED));
  src.limitData[0].max = vosSource(SourceRef_(SOURCE_TYPE_GVAR, MAX_GVARS - 1, SOURCE_FLAG_INVERTED));
  src.limitData[0].offset = vosSource(SourceRef_(SOURCE_TYPE_GVAR, MAX_GVARS - 1));

  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&src);
  ASSERT_TRUE(tree.generate(stringWriter, &yaml));

  loadModelYamlStr(yaml.c_str());
  EXPECT_EQ(g_model.limitData[0].min, src.limitData[0].min);
  EXPECT_EQ(g_model.limitData[0].max, src.limitData[0].max);
  EXPECT_EQ(g_model.limitData[0].offset, src.limitData[0].offset);
}

// Text as written by Companion (sources unquoted unless they need it)
TEST(Model, limitCompanionFormatParses)
{
  memclear(&g_model, sizeof(g_model));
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

  EXPECT_EQ(g_model.limitData[0].min, vosSource(SourceRef_(SOURCE_TYPE_GVAR, 2)));
  EXPECT_EQ(g_model.limitData[0].max, vosSource(SourceRef_(SOURCE_TYPE_GVAR, 8, SOURCE_FLAG_INVERTED)));
  EXPECT_EQ(g_model.limitData[0].offset, vosSource(SourceRef_(SOURCE_TYPE_CHANNEL, 3)));
  EXPECT_EQ(g_model.limitData[1].min, vosNumber(200));
  EXPECT_EQ(g_model.limitData[1].max, vosNumber(200));
  EXPECT_EQ(g_model.limitData[1].offset, vosNumber(-35));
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
      SourceRef_(SOURCE_TYPE_RADIO, RADIO_VOLTAGE),
      TelemetryRef_(0),
      TelemetryRef_(MAX_TELEMETRY_SENSORS - 1, TELEM_MAX)};
  for (SourceRef s : srcs) {
    for (uint8_t flags : {SOURCE_FLAG_NONE, SOURCE_FLAG_INVERTED}) {
      s.flags = flags;
      ModelData src;
      memclear(&src, sizeof(src));
      src.limitData[0].max = vosSource(s);

      std::string yaml;
      YamlTreeWalker tree;
      tree.reset(get_modeldata_nodes(), (uint8_t*)&src);
      ASSERT_TRUE(tree.generate(stringWriter, &yaml));

      memclear(&g_model, sizeof(g_model));
      loadModelYamlStr(yaml.c_str());
      EXPECT_EQ(g_model.limitData[0].max, src.limitData[0].max) << s.toUint32();
    }
  }
}

// Stored values are relative to -/+100%: extended limits reach -/+500, subtrim -/+1000
TEST(Model, limitExtendedRangeRoundTrip)
{
  ModelData src;
  memclear(&src, sizeof(src));
  src.limitData[0].min = vosNumber(-LIMIT_EXT_MAX + LIMIT_STD_MAX);  // -150%
  src.limitData[0].max = vosNumber(LIMIT_EXT_MAX - LIMIT_STD_MAX);   // +150%
  src.limitData[0].offset = vosNumber(-LIMIT_STD_MAX);
  src.limitData[1].min = vosNumber(LIMIT_STD_MAX);                   // 0%
  src.limitData[1].max = vosNumber(-LIMIT_STD_MAX);
  src.limitData[1].offset = vosNumber(LIMIT_STD_MAX);

  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&src);
  ASSERT_TRUE(tree.generate(stringWriter, &yaml));

  memclear(&g_model, sizeof(g_model));
  loadModelYamlStr(yaml.c_str());
  for (int i = 0; i < 2; i++) {
    EXPECT_EQ(LIMIT_MIN(&g_model.limitData[i]), LIMIT_MIN(&src.limitData[i])) << i;
    EXPECT_EQ(LIMIT_MAX(&g_model.limitData[i]), LIMIT_MAX(&src.limitData[i])) << i;
    EXPECT_EQ(LIMIT_OFS(&g_model.limitData[i]), LIMIT_OFS(&src.limitData[i])) << i;
  }
  EXPECT_EQ(LIMIT_MIN(&g_model.limitData[0]), -LIMIT_EXT_MAX);
  EXPECT_EQ(LIMIT_MAX(&g_model.limitData[0]), LIMIT_EXT_MAX);
}

// Every source, including the last telemetry sensor (581 on TX16S MK3 with 99
// sensors), must survive a YAML round trip in each field that can hold one
TEST(Model, sourceFieldsRoundTripAllSources)
{
  const SourceRef srcs[] = {
      SourceRef_(SOURCE_TYPE_INPUT, 0),
      SourceRef_(SOURCE_TYPE_GVAR, 0),
      SourceRef_(SOURCE_TYPE_GVAR, MAX_GVARS - 1),
      TelemetryRef_(0),
      TelemetryRef_(MAX_TELEMETRY_SENSORS - 1, TELEM_MIN),
      TelemetryRef_(MAX_TELEMETRY_SENSORS - 1, TELEM_MAX)};
  for (const SourceRef& s : srcs) {
    for (uint8_t flags : {SOURCE_FLAG_NONE, SOURCE_FLAG_INVERTED}) {
      SourceRef v = s;
      v.flags = flags;
      SourceRef inv = s;
      inv.flags = flags ^ SOURCE_FLAG_INVERTED;
      ModelData src;
      memclear(&src, sizeof(src));

      ExpoData& expo = src.expoData[0];
      expo.mode = 3;
      expo.srcRaw = v;
      expo.weight = vosSource(v);
      expo.offset = vosSource(inv);
      expo.curve.value = vosSource(v);

      MixData& mix = src.mixData[0];
      mix.srcRaw = SourceRef_(SOURCE_TYPE_INPUT, 0);
      mix.weight = vosSource(v);
      mix.offset = vosSource(inv);
      mix.curve.value = vosSource(v);

      src.logicalSw[0].func = LS_FUNC_VPOS;
      src.logicalSw[0].v1.source = v;
      src.logicalSw[0].v2.value = 10;
      src.logicalSw[1].func = LS_FUNC_GREATER;
      src.logicalSw[1].v1.source = v;
      src.logicalSw[1].v2.source = inv;

      src.customFn[0].swtch = SwitchRef_(SWITCH_TYPE_STATE, STATE_ON);
      src.customFn[0].func = FUNC_PLAY_VALUE;
      CFN_PARAM_SRC(&src.customFn[0]) = v;

      std::string yaml;
      YamlTreeWalker tree;
      tree.reset(get_modeldata_nodes(), (uint8_t*)&src);
      ASSERT_TRUE(tree.generate(stringWriter, &yaml));

      memclear(&g_model, sizeof(g_model));
      loadModelYamlStr(yaml.c_str());

      // Compare with the intended source, a too narrow field truncates the
      // original and the reloaded copy alike
      EXPECT_EQ(g_model.expoData[0].srcRaw, v);
      EXPECT_EQ(g_model.expoData[0].weight, vosSource(v));
      EXPECT_EQ(g_model.expoData[0].offset, vosSource(inv));
      EXPECT_EQ(g_model.expoData[0].curve.value, vosSource(v));
      EXPECT_EQ(g_model.mixData[0].weight, vosSource(v));
      EXPECT_EQ(g_model.mixData[0].offset, vosSource(inv));
      EXPECT_EQ(g_model.mixData[0].curve.value, vosSource(v));
      EXPECT_EQ(g_model.logicalSw[0].v1.source, v);
      EXPECT_EQ(g_model.logicalSw[0].v2.value, 10) << v.toUint32();
      EXPECT_EQ(g_model.logicalSw[1].v1.source, v);
      EXPECT_EQ(g_model.logicalSw[1].v2.source, inv);
      EXPECT_EQ(CFN_PARAM_SRC(&g_model.customFn[0]), v);
    }
  }
}

// Pre 2.9 models store the input trim source as carryTrim. r_carryTrim writes
// at its own offset, so it must stay just before ExpoData::trimSource.
TEST(Model, expoLegacyCarryTrim)
{
  memclear(&g_model, sizeof(g_model));
  loadModelYamlStr(
      "expoData:\n"
      "  - mode: 3\n"
      "    srcRaw: I0\n"
      "    weight: 100\n"
      "    offset: -7\n"
      "    carryTrim: -2\n");

  const ExpoData& expo = g_model.expoData[0];
  EXPECT_EQ(expo.trimSource, -2);
  EXPECT_EQ(expo.weight, vosNumber(100));
  EXPECT_EQ(expo.offset, vosNumber(-7));
  EXPECT_EQ(expo.srcRaw, SourceRef_(SOURCE_TYPE_INPUT, 0));
}

// Fill every field so a field overlapping another, or a YAML node out of step
// with the struct layout, changes the round-tripped bytes
TEST(Model, mixExpoAllFieldsRoundTrip)
{
  ModelData src;
  memclear(&src, sizeof(src));

  MixData& mix = src.mixData[0];
  mix.destCh = 31;
  mix.srcRaw = SourceRef_(SOURCE_TYPE_GVAR, MAX_GVARS - 1);
  mix.carryTrim = 1;
  mix.mixWarn = 3;
  mix.mltpx = MLTPX_REPL;
  mix.delayPrec = 1;
  mix.speedPrec = 1;
  mix.flightModes = 0x155;
  mix.weight = vosSource(TelemetryRef_(MAX_TELEMETRY_SENSORS - 1, TELEM_MAX, SOURCE_FLAG_INVERTED));
  mix.offset = vosNumber(-1023);
  mix.delayUp = 201;
  mix.swtch = SwitchRef_(SWITCH_TYPE_STATE, STATE_ON, SWITCH_FLAG_INVERTED);
  mix.curve.type = 3;
  mix.curve.value = vosSource(TelemetryRef_(MAX_TELEMETRY_SENSORS - 1, TELEM_MAX));
  mix.delayDown = 202;
  mix.speedUp = 203;
  mix.speedDown = 204;
  strncpy(mix.name, "MixNm", LEN_EXPOMIX_NAME);

  ExpoData& expo = src.expoData[0];
  expo.mode = 3;
  expo.scale = 0x3FFF;
  expo.flightModes = 0x0AA;
  expo.srcRaw = TelemetryRef_(MAX_TELEMETRY_SENSORS - 1, TELEM_MAX, SOURCE_FLAG_INVERTED);
  expo.weight = vosNumber(1023);
  expo.trimSource = -32;
  expo.offset = vosSource(TelemetryRef_(MAX_TELEMETRY_SENSORS - 1, TELEM_MAX, SOURCE_FLAG_INVERTED));
  expo.swtch = SwitchRef_(SWITCH_TYPE_STATE, STATE_ON, SWITCH_FLAG_INVERTED);
  expo.curve.type = 3;
  expo.curve.value = vosNumber(-1023);
  expo.chn = 31;
  strncpy(expo.name, "ExpNm", LEN_EXPOMIX_NAME);

  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&src);
  ASSERT_TRUE(tree.generate(stringWriter, &yaml));

  memclear(&g_model, sizeof(g_model));
  loadModelYamlStr(yaml.c_str());

  EXPECT_EQ(memcmp(&g_model.mixData[0], &mix, sizeof(MixData)), 0) << yaml;
  EXPECT_EQ(memcmp(&g_model.expoData[0], &expo, sizeof(ExpoData)), 0) << yaml;
}
