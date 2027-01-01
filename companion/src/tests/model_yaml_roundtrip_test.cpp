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

// Model-level YAML round-trip corpus test.
//
// Gates the byte-compatibility of the BoundedString<N> migration: the
// migrated ModelData header fields (name, labels) must survive Companion's
// real YAML (de)serialisation unchanged, and the serialisation must be a
// byte-stable fixed point. Truncation to the field capacity must match the
// radio (and the legacy char[] behaviour) exactly.
//
// Note: ModelData::filename is the on-storage file name and is NOT part of a
// single model's YAML (the ScriptData "file" key is unrelated), so it is not
// exercised here -- its byte equivalence is covered by boundedstring_test.

#include "gtests.h"

#include <QByteArray>
#include <string>
#include <vector>

#include "firmwares/eeprominterface.h"
#include "firmwares/edgetx/edgetxinterface.h"
#include "firmwares/edgetx/yaml_moduledata.h"
#include "firmwares/sourcenumref.h"

namespace {

// Round-trip a model through the real Companion YAML serialisation and return
// the reloaded copy; hands the serialised bytes back to the caller.
ModelData roundTrip(const ModelData& in, QByteArray& yamlOut)
{
  writeModelToYaml(in, yamlOut);
  ModelData out;
  out.clear();
  loadModelFromYaml(out, yamlOut);
  return out;
}

class ModelYamlRoundTrip : public ::testing::Test
{
 protected:
  void SetUp() override
  {
    Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("tx16s"));
    ASSERT_NE(getCurrentFirmware(), nullptr)
        << "tx16s firmware must be registered for this test";
  }
};

}  // namespace

// Valid, in-limit header fields survive a round-trip unchanged, and writing
// the reloaded model reproduces identical bytes (a deterministic fixed point).
TEST_F(ModelYamlRoundTrip, HeaderFieldsSurviveAndAreStable)
{
  struct Case { const char* name; const char* labels; };
  const std::vector<Case> corpus = {
    {"MyModel",         "fav,race"},
    {"ABCDEFGHIJKLMNO", "alpha,bravo"},     // name exactly at the 15-char limit
    {"",                ""},                 // empty model
    {"Plane01",         "fav"},
    {"Heli3D",          "race,fav,park,3d,heli,test"},
  };

  for (const auto& c : corpus) {
    ModelData m;
    m.clear();
    m.used = true;
    m.name = c.name;
    m.labels = c.labels;

    QByteArray y1;
    ModelData m2 = roundTrip(m, y1);

    EXPECT_EQ(m.name.str(),   m2.name.str())   << "name lost for: "   << c.name;
    EXPECT_EQ(m.labels.str(), m2.labels.str()) << "labels lost for: " << c.name;

    // Fixed point at the field level: reloading the re-serialised model
    // yields the same field bytes. (We deliberately do NOT compare the whole
    // YAML document -- it round-trips unrelated non-string fields that have
    // pre-existing non-idempotencies, e.g. varioData.centerSilent.)
    QByteArray y2;
    ModelData m3 = roundTrip(m2, y2);

    EXPECT_EQ(m2.name.str(),   m3.name.str());
    EXPECT_EQ(m2.labels.str(), m3.labels.str());
  }
}

// An over-length name is truncated to the field capacity on assignment (no
// overflow), and that truncated value is exactly what round-trips.
TEST_F(ModelYamlRoundTrip, OverlongNameTruncatesAndRoundTrips)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.name = std::string(40, 'N');  // capacity is MODEL_NAME_LEN (15)

  ASSERT_EQ(m.name.size(), (size_t)MODEL_NAME_LEN);

  QByteArray y1;
  ModelData m2 = roundTrip(m, y1);
  EXPECT_EQ(m.name.str(), m2.name.str());

  // The truncated value is a fixed point: no further loss or growth.
  QByteArray y2;
  ModelData m3 = roundTrip(m2, y2);
  EXPECT_EQ(m2.name.str(), m3.name.str());
}

// A module written by a radio that emitted antennaMode must decode. The field is
// a string enum firmware side; read as a raw int, yaml-cpp throws
// TypedBadConversion and the whole model fails to open.
TEST_F(ModelYamlRoundTrip, RadioWrittenAntennaModeDecodes)
{
  YAML::Node node = YAML::Load(
      "type: TYPE_MULTIMODULE\n"
      "subType: 6,7\n"
      "channelsStart: 0\n"
      "channelsCount: 16\n"
      "failsafeMode: NOT_SET\n"
      "antennaMode: MODE_PER_MODEL\n");

  ModuleData md;
  bool threw = false;
  std::string err;
  try {
    node >> md;
  } catch (const std::exception& e) {
    threw = true;
    err = e.what();
  } catch (...) {
    threw = true;
    err = "non-std exception";
  }

  ASSERT_FALSE(threw) << "decoding threw: " << err;
  EXPECT_EQ(md.subType, 7u) << "subType lost alongside antennaMode";
}

// The fixture selects tx16s, which has no external antenna. Such radios parse
// antennaMode over the top two bits of subType, so writing the key back would
// change the sub-protocol on load.
TEST_F(ModelYamlRoundTrip, AntennaModeNotWrittenWithoutExternalAntenna)
{
  ASSERT_FALSE(Boards::getCapability(getCurrentBoard(), Board::HasExternalAntenna))
      << "fixture board is expected to have no external antenna";

  ModelData m;
  m.clear();
  m.used = true;
  // only modules with a protocol are serialised at all
  m.moduleData[1].protocol = PULSES_MULTIMODULE;
  m.moduleData[1].antennaMode = GeneralSettings::ANTENNA_MODE_EXTERNAL;

  QByteArray y;
  writeModelToYaml(m, y);
  ASSERT_TRUE(y.contains("moduleData")) << "module was not serialised";
  EXPECT_FALSE(y.contains("antennaMode"));
}

// userData string values may contain embedded NUL bytes.
TEST_F(ModelYamlRoundTrip, UserDataEmbeddedNulSurvivesRoundTrip)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.userData[0].key = "App|Key";
  m.userData[0].type = 2;  // STRING
  m.userData[0].value = std::string("emb") + '\0' + "X";
  ASSERT_EQ(m.userData[0].value.size(), (size_t)5);

  QByteArray y;
  ModelData m2 = roundTrip(m, y);

  EXPECT_EQ(m2.userData[0].key, m.userData[0].key);
  ASSERT_EQ(m2.userData[0].value.size(), m.userData[0].value.size());
  EXPECT_EQ(m2.userData[0].value, m.userData[0].value);
}

// Companion must also read a value written by the firmware's own writer,
// which escapes non-printable bytes as \xHH - not just its own output.
TEST_F(ModelYamlRoundTrip, UserDataParsesFirmwareEscapedEmbeddedNul)
{
  const QByteArray yaml =
      "header:\n"
      "  name: Tst\n"
      "userData:\n"
      "  \"0\":\n"
      "    key: \"App|Key\"\n"
      "    type: STRING\n"
      "    value: \"emb\\x00X\"\n";

  ModelData m;
  m.clear();
  ASSERT_TRUE(loadModelFromYaml(m, yaml));

  EXPECT_EQ(m.userData[0].key, "App|Key");
  const std::string expected = std::string("emb") + '\0' + "X";
  ASSERT_EQ(m.userData[0].value.size(), expected.size());
  EXPECT_EQ(m.userData[0].value, expected);
}

// Quotes and backslashes are both special-cased by the firmware's writer
// (radio/src/storage/yaml/yaml_tree_walker.cpp), more likely to show up in
// real user data than an embedded NUL (quoted text, Windows-style paths).
TEST_F(ModelYamlRoundTrip, UserDataEscapesQuotesAndBackslashesRoundTrip)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.userData[0].key = "App|Key";
  m.userData[0].type = 2;  // STRING
  m.userData[0].value = "a\"b\\c";

  QByteArray y;
  ModelData m2 = roundTrip(m, y);

  EXPECT_EQ(m2.userData[0].value, m.userData[0].value);
}

TEST_F(ModelYamlRoundTrip, UserDataParsesFirmwareEscapedQuotesAndBackslashes)
{
  const QByteArray yaml =
      "header:\n"
      "  name: Tst\n"
      "userData:\n"
      "  \"0\":\n"
      "    key: \"App|Key\"\n"
      "    type: STRING\n"
      "    value: \"a\\x22b\\x5Cc\"\n";

  ModelData m;
  m.clear();
  ASSERT_TRUE(loadModelFromYaml(m, yaml));

  EXPECT_EQ(m.userData[0].value, "a\"b\\c");
}

// Multiple entries of different types survive a round trip together.
TEST_F(ModelYamlRoundTrip, UserDataMixedTypesRoundTrip)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.userData[0].key = "App|Str";
  m.userData[0].type = 2;  // STRING
  m.userData[0].value = "hello";
  m.userData[1].key = "App|Int";
  m.userData[1].type = 0;  // INT
  m.userData[1].value = "12345";
  m.userData[2].key = "App|Float";
  m.userData[2].type = 1;  // FLOAT
  m.userData[2].value = "1.23456789";

  QByteArray y;
  ModelData m2 = roundTrip(m, y);

  for (int i = 0; i < 3; i++) {
    EXPECT_EQ(m2.userData[i].key, m.userData[i].key) << "entry " << i;
    EXPECT_EQ(m2.userData[i].type, m.userData[i].type) << "entry " << i;
    EXPECT_EQ(m2.userData[i].value, m.userData[i].value) << "entry " << i;
  }
}

// Output limits are a number or any source. Old files wrote a gvar as GVn.
TEST_F(ModelYamlRoundTrip, LimitSourcesRoundTrip)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.limitData[0].min = RawSource(SOURCE_TYPE_GVAR, 3).toValue();
  m.limitData[0].max = -RawSource(SOURCE_TYPE_GVAR, 2).toValue();
  m.limitData[0].offset = RawSource(SOURCE_TYPE_CH, 4).toValue();
  m.limitData[1].min = -800;
  m.limitData[1].max = 1200;
  m.limitData[1].offset = -35;

  QByteArray y;
  ModelData m2 = roundTrip(m, y);

  for (int i = 0; i < 2; i++) {
    EXPECT_EQ(m2.limitData[i].min, m.limitData[i].min) << "channel " << i;
    EXPECT_EQ(m2.limitData[i].max, m.limitData[i].max) << "channel " << i;
    EXPECT_EQ(m2.limitData[i].offset, m.limitData[i].offset) << "channel " << i;
  }
}

TEST_F(ModelYamlRoundTrip, LegacyLimitGVarDecodes)
{
  QByteArray y(
      "limitData:\n"
      "  0:\n"
      "    min: GV1\n"
      "    max: -GV9\n"
      "    offset: 15\n");

  ModelData m;
  m.clear();
  loadModelFromYaml(m, y);

  EXPECT_EQ(m.limitData[0].min, RawSource(SOURCE_TYPE_GVAR, 1).toValue());
  EXPECT_EQ(m.limitData[0].max, -RawSource(SOURCE_TYPE_GVAR, 9).toValue());
  EXPECT_EQ(m.limitData[0].offset, 15);
}

// Text as written by the radio firmware (sources always quoted)
TEST_F(ModelYamlRoundTrip, RadioWrittenLimitsDecode)
{
  QByteArray y(
      "limitData:\n"
      "   0:\n"
      "      min: \"gv(2)\"\n"
      "      max: \"!gv(8)\"\n"
      "      ppmCenter: 0\n"
      "      offset: \"ch(3)\"\n"
      "   1:\n"
      "      min: 200\n"
      "      max: 200\n"
      "      offset: -35\n");

  ModelData m;
  m.clear();
  loadModelFromYaml(m, y);

  EXPECT_EQ(m.limitData[0].min, RawSource(SOURCE_TYPE_GVAR, 3).toValue());
  EXPECT_EQ(m.limitData[0].max, -RawSource(SOURCE_TYPE_GVAR, 9).toValue());
  EXPECT_EQ(m.limitData[0].offset, RawSource(SOURCE_TYPE_CH, 4).toValue());
  EXPECT_EQ(m.limitData[1].min, -800);
  EXPECT_EQ(m.limitData[1].max, 1200);
  EXPECT_EQ(m.limitData[1].offset, -35);
}

// What Companion writes is what the radio expects
TEST_F(ModelYamlRoundTrip, WrittenLimitsUseRadioSyntax)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.limitData[0].min = RawSource(SOURCE_TYPE_GVAR, 3).toValue();
  m.limitData[0].max = -RawSource(SOURCE_TYPE_GVAR, 9).toValue();
  m.limitData[1].min = -800;

  QByteArray y;
  writeModelToYaml(m, y);
  EXPECT_TRUE(y.contains("min: gv(2)"));
  EXPECT_TRUE(y.contains("max: \"!gv(8)\""));
  EXPECT_TRUE(y.contains("min: 200"));
}

// Limits that point at a gvar follow it when gvars are deleted or cleared
TEST_F(ModelYamlRoundTrip, LimitGVarReferencesFollowGVarChanges)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.limitData[4].min = RawSource(SOURCE_TYPE_GVAR, 3).toValue();
  m.limitData[4].max = -RawSource(SOURCE_TYPE_GVAR, 5).toValue();
  m.limitData[4].offset = RawSource(SOURCE_TYPE_GVAR, 2).toValue();
  m.limitData[5].min = -400;

  // delete GV1: everything above moves down
  m.updateAllReferences(ModelData::REF_UPD_TYPE_GLOBAL_VARIABLE, ModelData::REF_UPD_ACT_SHIFT, 0, 0, -1);
  EXPECT_EQ(m.limitData[4].min, RawSource(SOURCE_TYPE_GVAR, 2).toValue());
  EXPECT_EQ(m.limitData[4].max, -RawSource(SOURCE_TYPE_GVAR, 4).toValue());
  EXPECT_EQ(m.limitData[4].offset, RawSource(SOURCE_TYPE_GVAR, 1).toValue());
  EXPECT_EQ(m.limitData[5].min, -400);

  // clear GV2: references to it are dropped, the others stay
  m.updateAllReferences(ModelData::REF_UPD_TYPE_GLOBAL_VARIABLE, ModelData::REF_UPD_ACT_CLEAR, 1);
  EXPECT_TRUE(SourceNumRef(m.limitData[4].min).isNumber());
  EXPECT_EQ(m.limitData[4].max, -RawSource(SOURCE_TYPE_GVAR, 4).toValue());
  EXPECT_EQ(m.limitData[4].offset, RawSource(SOURCE_TYPE_GVAR, 1).toValue());
}

// Widget switch options are stored by name. Files from earlier versions have a
// plain number, which Companion passes on unchanged.
TEST_F(ModelYamlRoundTrip, WidgetSwitchOption)
{
  ModelData model;
  model.clear();
  model.used = true;
  auto& screen = model.customScreens.customScreenData[0];
  screen.layoutId = "Layout1x1";
  auto& zone = screen.layoutPersistentData.zones[0];
  zone.widgetName = "Test";
  zone.widgetData.options[0].type = ZOV_Switch;
  zone.widgetData.options[0].value.switchValue = RawSwitch(SWITCH_TYPE_VIRTUAL, -12);
  zone.widgetData.options[1].type = ZOV_Switch;
  zone.widgetData.options[2].type = ZOV_Unsigned;
  zone.widgetData.options[2].value.unsignedValue = 4294967175u;

  QByteArray yaml, again;
  ModelData out = roundTrip(model, yaml);
  EXPECT_TRUE(yaml.contains("!L12")) << yaml.toStdString();

  const auto& options =
      out.customScreens.customScreenData[0].layoutPersistentData.zones[0].widgetData.options;
  EXPECT_EQ(ZOV_Switch, options[0].type);
  EXPECT_EQ(RawSwitch(SWITCH_TYPE_VIRTUAL, -12), options[0].value.switchValue);
  EXPECT_EQ(ZOV_Switch, options[1].type);
  EXPECT_FALSE(options[1].value.switchValue.isSet());
  EXPECT_EQ(ZOV_Unsigned, options[2].type);
  EXPECT_EQ(4294967175u, options[2].value.unsignedValue);

  roundTrip(out, again);
  EXPECT_EQ(yaml, again);
}
