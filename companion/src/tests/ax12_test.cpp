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

// The AX12 has no removable storage: its settings are exchanged as a copy of
// the settings folder, which has the structure of an SD card.

#include "gtests.h"

#include <QTemporaryDir>
#include <yaml-cpp/yaml.h>

#include "firmwares/boards.h"
#include "firmwares/customisation_data.h"
#include "firmwares/eeprominterface.h"
#include "location.h"
#include "storage/storage.h"

namespace {

// Expects every value of the first node to be in the second node
void expectContains(const YAML::Node& in, const YAML::Node& out, const std::string& path)
{
  if (in.IsMap()) {
    for (const auto& kv : in) {
      const std::string key = kv.first.Scalar();
      ASSERT_TRUE(out.IsMap() && out[key]) << path << "/" << key;
      expectContains(kv.second, out[key], path + "/" + key);
    }
  }
  else if (in.IsSequence()) {
    ASSERT_TRUE(out.IsSequence() && out.size() == in.size()) << path;
    for (size_t i = 0; i < in.size(); i++)
      expectContains(in[i], out[i], path + "/" + std::to_string(i));
  }
  else if (in.IsScalar()) {
    ASSERT_TRUE(out.IsScalar()) << path;
    EXPECT_EQ(in.Scalar(), out.Scalar()) << path;
  }
}

class Ax12 : public ::testing::Test
{
 protected:
  void SetUp() override
  {
    Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("ax12"));
    ASSERT_EQ(getCurrentBoard(), Board::BOARD_RADIOMASTER_AX12);
  }
};

}  // namespace

TEST_F(Ax12, CapabilitiesMatchFirmware)
{
  const Board::Type board = getCurrentBoard();

  EXPECT_EQ(Boards::getCapability(board, Board::LcdWidth), 1280);
  EXPECT_EQ(Boards::getCapability(board, Board::LcdHeight), 720);
  EXPECT_EQ(Boards::getCapability(board, Board::FunctionSwitches), 6);
  EXPECT_EQ(Boards::getCapability(board, Board::FunctionSwitchGroups), 3);
  EXPECT_FALSE(Boards::getCapability(board, Board::HasIMU));
  EXPECT_FALSE(Boards::getCapability(board, Board::HasVCPSerialMode));
  EXPECT_LT(Boards::getInputIndex("TILT_X", Board::LVT_TAG, board), 0);
  EXPECT_EQ(getCurrentFirmware()->getCapability(Sensors), 99);
  EXPECT_EQ(getCurrentFirmware()->getCapability(Gvars), 15);
  EXPECT_EQ(getCurrentFirmware()->getCapability(TopBarZones), 8);
  EXPECT_TRUE(getCurrentFirmware()->getCapability(LuaScripts));
}

TEST_F(Ax12, OnlyBoardWithoutFirmwareFile)
{
  for (Firmware* firmware : Firmware::getRegisteredFirmwares()) {
    const Board::Type board = firmware->getBoard();
    EXPECT_EQ((bool)Boards::getCapability(board, Board::HasFirmwareFile),
              board != Board::BOARD_RADIOMASTER_AX12) << firmware->getId().toStdString();
  }
}

// There is no firmware to build, so an option could only make Companion
// disagree with the radio
TEST_F(Ax12, NoBuildOptions)
{
  EXPECT_TRUE(getCurrentFirmware()->getFirmwareBase()->optionGroups().empty());
}

TEST_F(Ax12, CrossfireAndMultiInExternalModuleBay)
{
  GeneralSettings settings;

  for (int i = 0; i < PULSES_PROTOCOL_LAST; i++) {
    const bool expected =
        (i == PULSES_OFF || i == PULSES_CROSSFIRE || i == PULSES_MULTIMODULE);
    EXPECT_EQ(ModuleData::isProtocolAvailable(1, i, settings), expected) << i;
    EXPECT_EQ(ModuleData::isAvailable((PulsesProtocol)i, 1), expected) << i;
  }
}

TEST_F(Ax12, NoMultiAsInternalModule)
{
  GeneralSettings settings;
  settings.internalModule = MODULE_TYPE_CROSSFIRE;

  EXPECT_FALSE(ModuleData::isProtocolAvailable(0, PULSES_MULTIMODULE, settings));
  EXPECT_FALSE(ModuleData::isAvailable(PULSES_MULTIMODULE, 0));
  EXPECT_FALSE(Boards::getSupportedInternalModules(getCurrentBoard()).contains(MODULE_TYPE_MULTIMODULE));
}

TEST_F(Ax12, NoTrainerJack)
{
  GeneralSettings settings;
  ModelData model;

  for (int mode : {TRAINER_MODE_MASTER_JACK, TRAINER_MODE_SLAVE_JACK})
    EXPECT_FALSE(model.isTrainerModeAvailable(settings, getCurrentFirmware(), mode)) << mode;
}

TEST_F(Ax12, SettingsFolderRoundTrip)
{
  const QString source(TESTS_PATH "/ax12_settings");
  QTemporaryDir dest;
  ASSERT_TRUE(dest.isValid());

  RadioData radioData;
  Storage input(source);
  ASSERT_TRUE(input.load(radioData)) << input.error().toStdString();
  Storage output(dest.path());
  ASSERT_TRUE(output.write(radioData)) << output.error().toStdString();

  for (const std::string file : {"/RADIO/radio.yml", "/MODELS/model1.yml"}) {
    expectContains(YAML::LoadFile(source.toStdString() + file),
                   YAML::LoadFile(dest.path().toStdString() + file), file);
  }
}
