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

// Saving and loading again must not lose radio or model settings. These cover
// data that depends on the board and firmware definitions.

#include "gtests.h"

#include <QByteArray>
#include <QStringList>
#include <map>

#include "boards/board.h"
#include "firmwares/edgetx/edgetxinterface.h"
#include "firmwares/generalsettings.h"
#include "firmwares/modeldata.h"
#include "firmwares/opentx/opentxinterface.h"

namespace {

int inputIndex(const char * tag)
{
  return getCurrentBoard()->getInputYamlIndex(tag, Board::YLT_CONFIG);
}

class RadioDefinitionsYaml : public ::testing::Test
{
 protected:
  void SetUp() override { previous = getCurrentFirmware(); }
  void TearDown() override { if (previous) Firmware::setCurrent(previous); }

  void setRadio(const char * id)
  {
    ASSERT_TRUE(Firmware::setCurrent(Firmware::getFirmware(id)));
    // an unknown id would silently return the fallback firmware
    ASSERT_EQ(getCurrentFirmware()->getId().toStdString(), id);
  }

  Firmware * previous = nullptr;
};

}  // namespace

TEST_F(RadioDefinitionsYaml, CalibrationSurvivesSaveAndLoad)
{
  // lost inputs, and the radios losing them
  std::map<QString, QStringList> lost;

  for (Firmware * fw : Firmware::getRegisteredFirmwares(false, true)) {
    SCOPED_TRACE(fw->getId().toStdString());
    ASSERT_TRUE(Firmware::setCurrent(fw));
    Board * board = getCurrentBoard();
    const int inputs = board->getCapability(Inputs);

    GeneralSettings in;
    in.init();
    for (int i = 0; i < inputs; i++) {
      in.inputConfig[i].calib.mid = 1000 + i;
      in.inputConfig[i].calib.spanNeg = 500 + i;
      in.inputConfig[i].calib.spanPos = 600 + i;
    }

    QByteArray yaml;
    ASSERT_TRUE(writeRadioSettingsToYaml(in, yaml));
    GeneralSettings out;
    out.init();
    ASSERT_TRUE(loadRadioSettingsFromYaml(out, yaml));

    QStringList tags;
    for (int i = 0; i < inputs; i++) {
      const auto & calib = out.inputConfig[i].calib;
      if (board->isInputCalibrated(i) &&
          (calib.mid != 1000 + i || calib.spanNeg != 500 + i || calib.spanPos != 600 + i))
        tags << board->getInputTag(i);
    }
    if (!tags.isEmpty())
      lost[tags.join(" ")] << fw->getId();
  }

  for (auto & item : lost) {
    item.second.sort();
    ADD_FAILURE() << "calibration lost: " << item.first.toStdString()
                  << "\n  radios: " << item.second.join(" ").toStdString();
  }
}

// Tilt inputs are not in most hardware definitions, Companion has to add them
TEST_F(RadioDefinitionsYaml, TiltSourcesAreLoaded)
{
  for (const char * id : {"tx16s", "x10", "x12s", "t15", "tx16smk3"}) {
    SCOPED_TRACE(id);
    ASSERT_NO_FATAL_FAILURE(setRadio(id));

    ModelData model;
    model.clear();
    ASSERT_TRUE(loadModelFromYaml(model, QByteArray(
      "semver: 3.0.0\n"
      "header:\n"
      "  name: Tilt\n"
      "mixData:\n"
      " - destCh: 0\n"
      "   srcRaw: TILT_X\n"
      "   weight: 100\n"
      " - destCh: 1\n"
      "   srcRaw: TILT_Y\n"
      "   weight: 100\n")));

    EXPECT_GE(inputIndex("TILT_X"), 0);
    EXPECT_EQ(model.mixData[0].srcRaw.type, SOURCE_TYPE_INPUT);
    EXPECT_EQ(model.mixData[1].srcRaw.type, SOURCE_TYPE_INPUT);
  }
}

// The widget in the last zone was dropped when the zone count was too low
TEST_F(RadioDefinitionsYaml, AllTopBarWidgetsSurviveSaveAndLoad)
{
  const struct { const char * id; int zones; } radios[] = {
    {"tx16smk3", 7}, {"tx16s", 6}, {"gx10", 5}, {"nv14", 4},
  };

  for (const auto & radio : radios) {
    SCOPED_TRACE(radio.id);
    ASSERT_NO_FATAL_FAILURE(setRadio(radio.id));

    ModelData in;
    in.clear();
    in.used = true;
    in.name = "TopBar";
    for (int i = 0; i < MAX_TOPBAR_ZONES; i++) {
      in.topbarWidgetWidth[i] = (i < radio.zones ? 1 : 0);
      in.topBarData.zones[i].clear();
      if (i < radio.zones)
        in.topBarData.zones[i].widgetName = "Widget" + std::to_string(i);
    }

    QByteArray yaml;
    ASSERT_TRUE(writeModelToYaml(in, yaml));
    ModelData out;
    out.clear();
    ASSERT_TRUE(loadModelFromYaml(out, yaml));

    for (int i = 0; i < radio.zones; i++) {
      EXPECT_EQ(out.topBarData.zones[i].widgetName, "Widget" + std::to_string(i));
      EXPECT_EQ(out.topbarWidgetWidth[i], 1) << "zone " << i;
    }
  }
}

// Before 2.10 the radio and model files used different names for pots and sliders
TEST_F(RadioDefinitionsYaml, NamesFromBefore210AreLoaded)
{
  const struct { const char * id; const char * oldName; const char * tag; } names[] = {
    {"zorro", "POT1", "P1"},        {"zorro", "POT2", "P2"},
    {"x7access", "POT1", "P1"},     {"x7access", "POT2", "P2"},
    {"boxer", "POT3", "P3"},        {"tx12mk2", "POT2", "P2"},
    {"nv14", "POT1", "P1"},         {"pocket", "P1", "P1"},
    {"x9d+2019", "SLIDER2", "SL2"}, {"x9e", "SLIDER4", "SL4"},
    {"x12s", "S2", "P3"},           {"x10", "LS", "SL1"},
    {"tx16s", "6POS", "P2"},        {"tx16s", "RS", "SL2"},
  };

  for (const auto & name : names) {
    SCOPED_TRACE(std::string(name.id) + " " + name.oldName);
    ASSERT_NO_FATAL_FAILURE(setRadio(name.id));
    const int index = inputIndex(name.tag);
    ASSERT_GE(index, 0);

    GeneralSettings settings;
    ASSERT_TRUE(loadRadioSettingsFromYaml(settings, QString(
      "semver: 2.8.0\n"
      "board: %1\n"
      "calib:\n"
      "  %2:\n"
      "    mid: 1005\n"
      "    spanNeg: 900\n"
      "    spanPos: 901\n").arg(name.id, name.oldName).toUtf8()));
    EXPECT_EQ(settings.inputConfig[index].calib.mid, 1005);

    ModelData model;
    model.clear();
    ASSERT_TRUE(loadModelFromYaml(model, QString(
      "semver: 2.8.0\n"
      "header:\n"
      "  name: Old\n"
      "mixData:\n"
      " - destCh: 0\n"
      "   srcRaw: %1\n"
      "   weight: 100\n").arg(name.oldName).toUtf8()));
    EXPECT_EQ(model.mixData[0].srcRaw.type, SOURCE_TYPE_INPUT);
    // source indexes start at 1
    EXPECT_EQ(model.mixData[0].srcRaw.index, index + 1);
  }
}
