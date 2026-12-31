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

#include "yaml_helpers.h"

// The order of the keys in a file does not have to be the order of the fields.
// Here, keys of ModelData and RadioData stand between those of ModelCoreData
// and RadioCoreData.

static const char modelYaml[] =
    "header: \n"
    "   name: \"Test\"\n"
    "displayTrims: 2\n"
    "ignoreSensorIds: 1\n"
    "trimInc: -2\n"
    "displayChecklist: 1\n"
    "extendedTrims: 1\n"
    "showInstanceIds: 1\n"
    "checklistInteractive: 1\n"
    "thrTrimSw: 3\n"
    "usbMode: JOYSTICK\n"
#if defined(PCBX9D) || defined(PCBX9DP) || defined(PCBX9E)
    "voltsSource: 2\n"
    "altitudeSource: 5\n"
#endif
    "rfAlarms: \n"
    "   warning: 50\n"
    "   critical: 40\n"
#if defined(LUA_MODEL_SCRIPTS)
    "scriptsData: \n"
    "   1:\n"
    "      file: \"mix\"\n"
    "      name: \"Lua\"\n"
#endif
    "inputNames: \n"
    "   0:\n"
    "      val: \"Thr\"\n"
    "   2:\n"
    "      val: \"Ail\"\n"
    "potsWarnEnabled: 1\n"
#if defined(PCBX9E)
    "toplcdTimer: 1\n"
#endif
#if defined(COLORLCD)
    "screenData: \n"
    "   0:\n"
    "      LayoutId: Layout2x1\n"
    "      layoutData: \n"
    "         zones: \n"
    "            1:\n"
    "               widgetName: \"Text\"\n"
    "topbarData: \n"
    "   zones: \n"
    "      0:\n"
    "         widgetName: \"Date\"\n"
    "topbarWidgetWidth: \n"
    "   0:\n"
    "      val: 2\n"
#else
    "screens: \n"
    "   1:\n"
    "      type: SCRIPT\n"
    "      u: \n"
    "         script: \n"
    "            file: \"tele\"\n"
#endif
#if defined(COLORLCD)
    "radioThemesDisabled: ON\n"
#endif
    "radioGFDisabled: OFF\n"
    "radioTrainerDisabled: ON\n"
    "modelHeliDisabled: ON\n"
    "modelFMDisabled: OFF\n"
    "modelCurvesDisabled: ON\n"
    "modelGVDisabled: OFF\n"
    "modelLSDisabled: ON\n"
    "modelSFDisabled: OFF\n"
    "modelCustomScriptsDisabled: ON\n"
    "modelTelemetryDisabled: OFF\n"
    "view: 1\n"
    "modelRegistrationID: \"ABCD\"\n"
    "userData: \n"
    "   0:\n"
    "      key: \"key\"\n"
    "      type: INT\n"
    "      value: \"42\"\n";

static const char radioYaml[] =
    "manuallyEdited: 1\n"
    "timezoneMinutes: -3\n"
    "ppmunit: 2\n"
    "disableRtcWarning: 1\n"
    "keysBacklight: 1\n"
    "dontPlayHello: 1\n"
    "beepMode: mode_all\n"
    "alarmsFlash: 1\n"
    "disableMemoryWarning: 1\n"
    "disableAlarmWarning: 1\n"
    "telemetryBaudrate: 5\n"  // old key
    "splashMode: -4\n"
    "hapticMode: mode_alarms\n"
    "beepLength: 4\n"
    "hapticStrength: 0\n"
    "gpsFormat: 1\n"
    "audioMuteEnable: 1\n"
    "vBatWarn: 66\n"
    "view: 1\n"
    "stickMode: 2\n"
    "speakerPitch: 30\n"
    "speakerVolume: 7\n"
    "vBatMin: 65\n"
    "globalTimer: 123456\n"
    "imperial: 1\n"
    "ttsLanguage: \"de\"\n"
    "uiLanguage: \"fr\"\n"
    "beepVolume: 4\n"
    "wavVolume: 3\n"
    "varioVolume: 1\n"
    "backgroundVolume: 0\n"
    "varioRepeat: 5\n"
#if defined(COLORLCD)
    "currModelFilename: \"model7.yml\"\n"
#endif
    "bluetoothName: \"Radio\"\n"
    "ownerRegistrationID: \"EFGH\"\n"
#if defined(COLORLCD)
    "selectedTheme: \"Dark\"\n"
#endif
    "radioGFDisabled: 1\n"
    "modelFMDisabled: 1\n"
    "modelGVDisabled: 1\n"
    "modelTelemetryDisabled: 1\n"
    "disablePwrOnOffHaptic: 1\n"
    "modelQuickSelect: 1\n"
    "keyLockEnabled: 1\n"
#if LCD_W == 128
    "invertLCD: 1\n"
#endif
#if defined(COLORLCD)
    "labelMultiMode: 1\n"
    "modelSelectLayout: 2\n"
    "radioThemesDisabled: 1\n"
    "trainerTipOnly: 1\n"
    "keyShortcuts: \n"
    "   0:\n"
    "      shortcut: \"MODEL_MIXES\"\n"
    "   1:\n"
    "      shortcut: \"APP,Tool A\"\n"
    "qmFavorites: \n"
    "   0:\n"
    "      shortcut: \"MODEL_INPUTS\"\n"
    "   3:\n"
    "      shortcut: \"APP,Tool B\"\n"
#endif
    ;

#define EXPECT_FIELD(field, expected) \
  EXPECT_EQ(std::string(expected),    \
            std::string(field, strnlen(field, sizeof(field))))

class YamlRoundTripTest : public EdgeTxTest
{
 protected:
  void SetUp() override
  {
    EdgeTxTest::SetUp();
    clear();
  }

  void TearDown() override { clear(); }

  // Also the data outside g_model and g_eeGeneral
  static void clear()
  {
    g_model.clearUserData();
    memset(&g_model, 0, sizeof(g_model));
#if defined(COLORLCD)
    g_model.resetScreenData();
    for (int i = 0; i < MAX_KEY_SHORTCUTS; i += 1)
      g_eeGeneral.setKeyToolName(g_eeGeneral.getKeyShortcutEvent(i), "");
    for (int i = 0; i < MAX_QM_FAVORITES; i += 1)
      g_eeGeneral.setFavoriteToolName(i, "");
#endif
    memset(&g_eeGeneral, 0, sizeof(g_eeGeneral));
  }

  static void checkModel()
  {
    EXPECT_FIELD(g_model.name, "Test");
    EXPECT_EQ(2, g_model.displayTrims);
    EXPECT_EQ(1, g_model.ignoreSensorIds);
    EXPECT_EQ(-2, g_model.trimInc);
    EXPECT_EQ(1, g_model.displayChecklist);
    EXPECT_EQ(0, g_model.extendedLimits);
    EXPECT_EQ(1, g_model.extendedTrims);
    EXPECT_EQ(1, g_model.showInstanceIds);
    EXPECT_EQ(1, g_model.checklistInteractive);
    EXPECT_EQ(3, g_model.thrTrimSw);
    EXPECT_EQ(USBMODE_JOYSTICK, g_model.usbMode);
#if defined(PCBX9D) || defined(PCBX9DP) || defined(PCBX9E)
    EXPECT_EQ(3, g_model.voltsSource);
    EXPECT_EQ(6, g_model.altitudeSource);
#endif
#if defined(COLORLCD)
    EXPECT_EQ(OVERRIDE_ON, g_model.radioThemesDisabled);
#endif
    EXPECT_EQ(OVERRIDE_OFF, g_model.radioGFDisabled);
    EXPECT_EQ(OVERRIDE_ON, g_model.radioTrainerDisabled);
    EXPECT_EQ(OVERRIDE_ON, g_model.modelHeliDisabled);
    EXPECT_EQ(OVERRIDE_OFF, g_model.modelFMDisabled);
    EXPECT_EQ(OVERRIDE_ON, g_model.modelCurvesDisabled);
    EXPECT_EQ(OVERRIDE_OFF, g_model.modelGVDisabled);
    EXPECT_EQ(OVERRIDE_ON, g_model.modelLSDisabled);
    EXPECT_EQ(OVERRIDE_OFF, g_model.modelSFDisabled);
    EXPECT_EQ(OVERRIDE_ON, g_model.modelCustomScriptsDisabled);
    EXPECT_EQ(OVERRIDE_OFF, g_model.modelTelemetryDisabled);
    EXPECT_EQ(50, g_model.rfAlarms.warning);
    EXPECT_EQ(40, g_model.rfAlarms.critical);
    EXPECT_EQ(1, g_model.potsWarnEnabled);
    EXPECT_FIELD(g_model.modelRegistrationID, "ABCD");
#if defined(LUA_MODEL_SCRIPTS)
    EXPECT_FIELD(g_model.scriptsData[1].file, "mix");
    EXPECT_FIELD(g_model.scriptsData[1].name, "Lua");
#endif
    EXPECT_FIELD(g_model.inputNames[0], "Thr");
    EXPECT_FIELD(g_model.inputNames[2], "Ail");
#if defined(PCBX9E)
    EXPECT_EQ(1, g_model.toplcdTimer);
#endif
#if defined(COLORLCD)
    EXPECT_STREQ("Layout2x1", g_model.getScreenLayoutId(0));
    EXPECT_STREQ("Text", g_model.getScreenLayoutData(0)->getWidgetName(1));
    EXPECT_STREQ("Date", g_model.getTopbarData()->getWidgetName(0));
    EXPECT_EQ(2, g_model.topbarWidgetWidth[0]);
#else
    EXPECT_EQ(TELEMETRY_SCREEN_TYPE_SCRIPT << 2, g_model.screensType);
    EXPECT_FIELD(g_model.screens[1].script.file, "tele");
#endif
    EXPECT_EQ(1, g_model.view);
    auto ud = g_model.getUserData("key");
    ASSERT_NE(ud, nullptr);
    EXPECT_EQ(UD_INT, ud->type);
    EXPECT_EQ("42", ud->value);
  }

  static void checkRadio()
  {
    EXPECT_EQ(1, g_eeGeneral.manuallyEdited);
    EXPECT_EQ(-3, g_eeGeneral.timezoneMinutes);
    EXPECT_EQ(2, g_eeGeneral.ppmunit);
    EXPECT_EQ(1, g_eeGeneral.disableRtcWarning);
    EXPECT_EQ(1, g_eeGeneral.keysBacklight);
    EXPECT_EQ(1, g_eeGeneral.dontPlayHello);
    EXPECT_EQ(e_mode_all, g_eeGeneral.beepMode);
    EXPECT_EQ(1, g_eeGeneral.alarmsFlash);
    EXPECT_EQ(1, g_eeGeneral.disableMemoryWarning);
    EXPECT_EQ(1, g_eeGeneral.disableAlarmWarning);
    EXPECT_EQ(5, g_eeGeneral.internalModuleBaudrate);
    EXPECT_EQ(-4, g_eeGeneral.splashMode);
    EXPECT_EQ(e_mode_alarms, g_eeGeneral.hapticMode);
    EXPECT_EQ(2, g_eeGeneral.beepLength);
    EXPECT_EQ(-2, g_eeGeneral.hapticStrength);
    EXPECT_EQ(1, g_eeGeneral.gpsFormat);
    EXPECT_EQ(1, g_eeGeneral.audioMuteEnable);
    EXPECT_EQ(66, g_eeGeneral.vBatWarn);
    EXPECT_EQ(2, g_eeGeneral.stickMode);
    EXPECT_EQ(65 - 90, g_eeGeneral.vBatMin);
    EXPECT_EQ(1, g_eeGeneral.imperial);
    EXPECT_EQ(5, g_eeGeneral.varioRepeat);
    EXPECT_FIELD(g_eeGeneral.bluetoothName, "Radio");
    EXPECT_FIELD(g_eeGeneral.ownerRegistrationID, "EFGH");
    EXPECT_EQ(1, g_eeGeneral.radioGFDisabled);
    EXPECT_EQ(0, g_eeGeneral.radioTrainerDisabled);
    EXPECT_EQ(1, g_eeGeneral.modelFMDisabled);
    EXPECT_EQ(1, g_eeGeneral.modelGVDisabled);
    EXPECT_EQ(1, g_eeGeneral.modelTelemetryDisabled);
    EXPECT_EQ(1, g_eeGeneral.disablePwrOnOffHaptic);
    EXPECT_EQ(1, g_eeGeneral.modelQuickSelect);
    EXPECT_EQ(0, g_eeGeneral.oneLogPerDay);
    EXPECT_EQ(1, g_eeGeneral.keyLockEnabled);
#if LCD_W == 128
    EXPECT_EQ(1, g_eeGeneral.invertLCD);
#endif
#if defined(COLORLCD)
    EXPECT_EQ(0, g_eeGeneral.labelSingleSelect);
    EXPECT_EQ(1, g_eeGeneral.labelMultiMode);
    EXPECT_EQ(2, g_eeGeneral.modelSelectLayout);
    EXPECT_EQ(1, g_eeGeneral.radioThemesDisabled);
    EXPECT_EQ(1, g_eeGeneral.trainerTipOnly);
#endif
    EXPECT_EQ(1, g_eeGeneral.view);
    EXPECT_EQ(2, g_eeGeneral.speakerPitch);
    EXPECT_EQ(7 - VOLUME_LEVEL_DEF, g_eeGeneral.speakerVolume);
    EXPECT_EQ(123456u, g_eeGeneral.globalTimer);
    EXPECT_FIELD(g_eeGeneral.ttsLanguage, "de");
    EXPECT_FIELD(g_eeGeneral.uiLanguage, "fr");
    EXPECT_EQ(2, g_eeGeneral.beepVolume);
    EXPECT_EQ(1, g_eeGeneral.wavVolume);
    EXPECT_EQ(-1, g_eeGeneral.varioVolume);
    EXPECT_EQ(-2, g_eeGeneral.backgroundVolume);
#if defined(COLORLCD)
    EXPECT_FIELD(g_eeGeneral.currModelFilename, "model7.yml");
    EXPECT_FIELD(g_eeGeneral.selectedTheme, "Dark");
    EXPECT_EQ(QM_MODEL_MIXES, g_eeGeneral.keyShortcuts[0].shortcut);
    EXPECT_EQ(QM_APP, g_eeGeneral.keyShortcuts[1].shortcut);
    EXPECT_EQ("Tool A", g_eeGeneral.getKeyToolName(
                            g_eeGeneral.getKeyShortcutEvent(1)));
    EXPECT_EQ(QM_MODEL_INPUTS, g_eeGeneral.qmFavorites[0].shortcut);
    EXPECT_EQ(QM_APP, g_eeGeneral.qmFavorites[3].shortcut);
    EXPECT_EQ("Tool B", g_eeGeneral.getFavoriteToolName(3));
#endif
  }
};

TEST_F(YamlRoundTripTest, Model)
{
  readYaml(get_modeldata_nodes(), &g_model, modelYaml);
  checkModel();

  auto yaml = writeYaml(get_modeldata_nodes(), &g_model);
  static ModelData first;
  memcpy(&first, &g_model, sizeof(first));

  clear();
  readYaml(get_modeldata_nodes(), &g_model, yaml);
  checkModel();
  EXPECT_EQ(0, memcmp(&first, &g_model, sizeof(first)));
}

TEST_F(YamlRoundTripTest, Radio)
{
  readYaml(get_radiodata_nodes(), &g_eeGeneral, radioYaml);
  checkRadio();

  auto yaml = writeYaml(get_radiodata_nodes(), &g_eeGeneral);
  static RadioData first;
  memcpy(&first, &g_eeGeneral, sizeof(first));

  clear();
  readYaml(get_radiodata_nodes(), &g_eeGeneral, yaml);
  checkRadio();
  EXPECT_EQ(0, memcmp(&first, &g_eeGeneral, sizeof(first)));
}
