/* Copyright (C) EdgeTX. License GPLv2. */

#include "gtests.h"
#include "firmwares/eeprominterface.h"
#include "firmwares/edgetx/yaml_customfunctiondata.h"
#include "firmwares/generalsettings.h"

TEST(FunctionShortcuts, YamlRoundTripAndRecordCopy)
{
  Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("v12"));
  ASSERT_NE(nullptr, getCurrentFirmware());
  CustomFunctionData source;
  source.swtch = RawSwitch(SWITCH_TYPE_ON);
  source.func = FuncShortcut;
  source.enabled = true;
  source.param = GeneralSettings::QM_APP;
  const char* name = "ELRS, finder: \"test\" \\ tool";
  qstrncpy(source.shortcutTool, name, sizeof(source.shortcutTool));
  auto yaml = YAML::convert<CustomFunctionData>::encode(source);
  CustomFunctionData restored;
  ASSERT_TRUE(YAML::convert<CustomFunctionData>::decode(YAML::Load(YAML::Dump(yaml)), restored));
  EXPECT_EQ(FuncShortcut, restored.func);
  EXPECT_EQ(GeneralSettings::QM_APP, restored.param);
  EXPECT_TRUE(restored.enabled);
  EXPECT_STREQ(name, restored.shortcutTool);
  CustomFunctionData copied;
  memcpy(&copied, &restored, sizeof(copied));
  EXPECT_STREQ(name, copied.shortcutTool);
  copied.clear();
  EXPECT_STREQ("", copied.shortcutTool);

  source.param = GeneralSettings::QM_MODEL_TELEMETRY;
  yaml = YAML::convert<CustomFunctionData>::encode(source);
  ASSERT_TRUE(YAML::convert<CustomFunctionData>::decode(yaml, restored));
  EXPECT_EQ(GeneralSettings::QM_MODEL_TELEMETRY, restored.param);
  EXPECT_STREQ("", restored.shortcutTool);
}

TEST(FunctionShortcuts, RejectsMalformedYaml)
{
  Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("v12"));
  CustomFunctionData function;
  auto yaml = YAML::Load("swtch: ON\nfunc: SHORTCUT\ndef: 'APP,tool,maybe'\n");
  EXPECT_FALSE(YAML::convert<CustomFunctionData>::decode(yaml, function));
}
