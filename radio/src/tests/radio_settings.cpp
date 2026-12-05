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

// radio.yml must always validate against its own stored checksum, including
// when it was loaded with "manuallyEdited: 1" and a valid checksum (as a
// third-party editor, or a hand edit that drops the checksum line, produces).

#include <filesystem>
#include <fstream>
#include <memory>

#include "gtests.h"
#include "location.h"
#include "storage/sdcard_common.h"
#include "storage/sdcard_yaml.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_tree_walker.h"

namespace fs = std::filesystem;

class RadioSettingsFsTest : public ::testing::Test
{
 protected:
  fs::path scratchDir;

  void SetUp() override
  {
    scratchDir =
        fs::temp_directory_path() / fs::path("edgetx-gtest-radio-settings");
    std::error_code ec;
    fs::remove_all(scratchDir, ec);
    fs::create_directories(scratchDir / "RADIO", ec);
    ASSERT_FALSE(ec) << "could not create scratch RADIO directory";

    simuFatfsSetPaths(scratchDir.string().c_str(), nullptr);
    memclear(&g_eeGeneral, sizeof(g_eeGeneral));
  }

  void TearDown() override
  {
    simuFatfsSetPaths(TESTS_PATH, nullptr);
    memclear(&g_eeGeneral, sizeof(g_eeGeneral));

    std::error_code ec;
    fs::remove_all(scratchDir, ec);
  }

  void writeRadioYamlText(const char* text)
  {
    std::ofstream f(scratchDir / fs::path(RADIO_SETTINGS_YAML_PATH).relative_path());
    f << text;
  }

  // Parse radio.yml from the SD card with checksum validation, exactly as
  // done at boot, into a scratch buffer (g_eeGeneral is left untouched).
  ChecksumResult validateRadioYaml(uint8_t* manuallyEdited = nullptr,
                                   RadioData* out = nullptr)
  {
    auto data = std::make_unique<RadioData>();
    memclear(data.get(), sizeof(RadioData));

    YamlTreeWalker tree;
    tree.reset(get_radiodata_nodes(), (uint8_t*)data.get());

    ChecksumResult result = ChecksumResult::None;
    const char* err =
        readYamlFile(RADIO_SETTINGS_YAML_PATH,
                     YamlTreeWalker::get_parser_calls(), &tree, &result);
    EXPECT_EQ(err, nullptr) << err;
    if (manuallyEdited) *manuallyEdited = data->manuallyEdited;
    if (out) *out = *data;
    return result;
  }
};

TEST_F(RadioSettingsFsTest, SaveWithManuallyEditedSetValidates)
{
  g_eeGeneral.manuallyEdited = 1;
  ASSERT_EQ(writeGeneralSettings(), nullptr);

  uint8_t flag = 0xFF;
  EXPECT_EQ(validateRadioYaml(&flag), ChecksumResult::Success)
      << "radio.yml written by the radio fails its own checksum";
  EXPECT_EQ(flag, 0);
}

TEST_F(RadioSettingsFsTest, ValidChecksumWithManuallyEditedSurvivesSave)
{
  // Emulate an external editor: valid checksum AND manuallyEdited: 1
  g_eeGeneral.manuallyEdited = 1;
  uint16_t checksum = 0;
  ASSERT_TRUE(YamlFileChecksum(get_radiodata_nodes(), (uint8_t*)&g_eeGeneral,
                               &checksum));
  ASSERT_EQ(writeFileYaml(RADIO_SETTINGS_YAML_PATH, get_radiodata_nodes(),
                          (uint8_t*)&g_eeGeneral, checksum),
            nullptr);
  ASSERT_EQ(validateRadioYaml(), ChecksumResult::Success);

  // Boot: the file validates, so the manual-edit recovery branch is not taken
  memclear(&g_eeGeneral, sizeof(g_eeGeneral));
  ASSERT_EQ(loadRadioSettingsYaml(true), nullptr);
  EXPECT_EQ(g_eeGeneral.manuallyEdited, 0)
      << "manuallyEdited must not stay set after a successful load";

  // Next save must produce a file that validates on the following boot
  ASSERT_EQ(writeGeneralSettings(), nullptr);
  EXPECT_EQ(validateRadioYaml(), ChecksumResult::Success)
      << "radio.yml would be renamed to radio_error.yml on next boot";
}

// Before #8277 the RadioData *Disabled flags were signed 1-bit fields, so
// radio.yml files from older firmware store a set flag as -1.

#define LEGACY_SIGNED_FLAGS(X)       \
  X(radioGFDisabled)                 \
  X(radioTrainerDisabled)            \
  X(modelHeliDisabled)               \
  X(modelFMDisabled)                 \
  X(modelCurvesDisabled)             \
  X(modelGVDisabled)                 \
  X(modelLSDisabled)                 \
  X(modelSFDisabled)                 \
  X(modelCustomScriptsDisabled)      \
  X(modelTelemetryDisabled)          \
  X(disableTrainerPoweroffAlarm)     \
  X(disablePwrOnOffHaptic)

static void parseRadioYaml(RadioData& data, const std::string& yaml)
{
  memclear(&data, sizeof(RadioData));

  YamlTreeWalker tree;
  tree.reset(get_radiodata_nodes(), (uint8_t*)&data);

  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  yp.set_eof();
  EXPECT_EQ(YamlParser::CONTINUE_PARSING, yp.parse(yaml.c_str(), yaml.size()));
}

TEST(RadioSettingsYaml, LegacySignedFlagsLoadAsSet)
{
  std::string yaml;
#define LEGACY_FLAG_LINE(f) yaml += #f ": -1\n";
  LEGACY_SIGNED_FLAGS(LEGACY_FLAG_LINE)

  auto data = std::make_unique<RadioData>();
  parseRadioYaml(*data, yaml);

#define LEGACY_FLAG_CHECK(f) EXPECT_EQ(1, data->f) << #f;
  LEGACY_SIGNED_FLAGS(LEGACY_FLAG_CHECK)
}

static bool radio_yaml_writer(void* opaque, const char* str, size_t len)
{
  static_cast<std::string*>(opaque)->append(str, len);
  return true;
}

// Set flags must be written as 1 (not -1) and read back as set.
TEST(RadioSettingsYaml, FlagsRoundTrip)
{
  auto data = std::make_unique<RadioData>();
  memclear(data.get(), sizeof(RadioData));
#define FLAG_SET(f) data->f = 1;
  LEGACY_SIGNED_FLAGS(FLAG_SET)

  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(get_radiodata_nodes(), (uint8_t*)data.get());
  ASSERT_TRUE(tree.generate(radio_yaml_writer, &yaml));

#define FLAG_WRITTEN(f) \
  EXPECT_NE(std::string::npos, yaml.find("\n" #f ": 1\r\n")) << #f;
  LEGACY_SIGNED_FLAGS(FLAG_WRITTEN)

  auto readBack = std::make_unique<RadioData>();
  parseRadioYaml(*readBack, yaml);
#define FLAG_READ(f) EXPECT_EQ(1, readBack->f) << #f;
  LEGACY_SIGNED_FLAGS(FLAG_READ)
}

// Radio settings that cannot be read are replaced by defaults: the models on
// the SD card must survive it.

extern bool simuCreateDefaultSettings;

#if defined(STORAGE_MODELSLIST)
  #define CURRENT_MODEL_FILE "MODELS/" DEFAULT_MODEL_FILENAME
#else
  #define CURRENT_MODEL_FILE "MODELS/model00.yml"
#endif

class RadioSettingsResetTest : public RadioSettingsFsTest
{
 protected:
  void SetUp() override
  {
    RadioSettingsFsTest::SetUp();
    std::error_code ec;
    fs::create_directories(scratchDir / "MODELS", ec);
    ASSERT_FALSE(ec);
    // As in the web simulator: no alert (they wait for a key)
    simuCreateDefaultSettings = true;
  }

  void TearDown() override
  {
    simuCreateDefaultSettings = false;
    RadioSettingsFsTest::TearDown();
  }

  std::string readFile(const char* name)
  {
    std::ifstream f(scratchDir / name);
    return std::string(std::istreambuf_iterator<char>(f), {});
  }
};

TEST_F(RadioSettingsResetTest, MissingRadioSettingsKeepCurrentModel)
{
  const std::string model =
      "semver: 2.11.0\r\n"
      "header: \r\n"
      "   name: \"Keep me\"\r\n";
  std::ofstream(scratchDir / CURRENT_MODEL_FILE) << model;

  storageReadAll();

  EXPECT_TRUE(fs::exists(scratchDir / "RADIO" / "radio.yml"));
  EXPECT_STREQ(g_model.header.name, "Keep me");
  EXPECT_EQ(readFile(CURRENT_MODEL_FILE), model) << "model file overwritten";
}

TEST_F(RadioSettingsResetTest, MissingRadioSettingsCreateMissingModel)
{
  storageReadAll();

  EXPECT_TRUE(fs::exists(scratchDir / "RADIO" / "radio.yml"));
  EXPECT_TRUE(fs::exists(scratchDir / CURRENT_MODEL_FILE));
}

// pre 3.1 pwrOnSpeed shared the pwrOffSpeed encoding (0 = 2s). B&W radios
// keep their delay, colour radios (which ignored it) keep starting at once.
TEST_F(RadioSettingsFsTest, PwrOnSpeedConversion)
{
  RadioData data;
  const struct {
    const char* yaml;
    uint8_t bw;      // expected pwrOnDelay on B&W
    uint8_t colour;  // expected pwrOnDelay on colour
  } cases[] = {
      {"pwrOnSpeed: 0\n", 3, 0},   // 2s, the default
      {"pwrOnSpeed: 1\n", 2, 0},   // 1s
      {"pwrOnSpeed: 2\n", 0, 0},   // 0s
      {"pwrOnSpeed: -2\n", 1, 0},  // 0.5s
      {"pwrOnSpeed: -1\n", 4, 0},  // 3s
      {"pwrOnDelay: 2\n", 2, 2},
  };

  for (const auto& c : cases) {
    writeRadioYamlText(c.yaml);
    validateRadioYaml(nullptr, &data);
#if defined(COLORLCD)
    EXPECT_EQ(data.pwrOnDelay, c.colour) << c.yaml;
#else
    EXPECT_EQ(data.pwrOnDelay, c.bw) << c.yaml;
#endif
  }
}

TEST_F(RadioSettingsFsTest, PwrOnDelayRoundTrip)
{
  g_eeGeneral.pwrOnDelay = 4;
  ASSERT_EQ(writeGeneralSettings(), nullptr);

  RadioData data;
  EXPECT_EQ(validateRadioYaml(nullptr, &data), ChecksumResult::Success);
  EXPECT_EQ(data.pwrOnDelay, 4);
}
