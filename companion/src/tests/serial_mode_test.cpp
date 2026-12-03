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

#include <QByteArray>
#include <memory>

#include "datamodels/compounditemmodels.h"
#include "firmwares/edgetx/edgetxinterface.h"
#include "firmwares/eeprominterface.h"
#include "firmwares/generalsettings.h"
#include "firmwares/modeldata.h"

namespace {

const QByteArray sbusTrainerInvYaml =
    "serialPort:\n"
    "  AUX1:\n"
    "    mode: SBUS_TRAINER_INV\n"
    "    power: 0\n";

void selectFirmware(const char* flavour)
{
  Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour(flavour));
}

bool isSerialModeAvailable(int mode, int context)
{
  std::unique_ptr<AbstractStaticItemModel> mdl(
      GeneralSettings::serialModeItemModel());
  for (int row = 0; row < mdl->rowCount(); row++) {
    auto idx = mdl->index(row, 0);
    if (mdl->data(idx, AbstractItemModel::IMDR_Id).toInt() == mode)
      return mdl->data(idx, AbstractItemModel::IMDR_Available).toBool() &&
             (mdl->data(idx, AbstractItemModel::IMDR_Flags).toInt() & context);
  }
  return false;
}

}  // namespace

// A radio.yml with SBUS_TRAINER_INV must survive a load/save in Companion
TEST(SerialMode, SbusTrainerInvYamlRoundTrip)
{
  selectFirmware("tx16smk3");

  GeneralSettings gs;
  ASSERT_TRUE(loadRadioSettingsFromYaml(gs, "board: tx16smk3\n" + sbusTrainerInvYaml));
  EXPECT_EQ(gs.serialPort[GeneralSettings::SP_AUX1],
            GeneralSettings::AUX_SERIAL_SBUS_TRAINER_INV);

  QByteArray out;
  ASSERT_TRUE(writeRadioSettingsToYaml(gs, out));
  EXPECT_TRUE(out.contains("SBUS_TRAINER_INV")) << out.toStdString();
}

// Only H7/H5 radios can use SBUS_TRAINER_INV, and never on VCP
TEST(SerialMode, SbusTrainerInvAvailability)
{
  const int inv = GeneralSettings::AUX_SERIAL_SBUS_TRAINER_INV;

  selectFirmware("tx16smk3");
  EXPECT_TRUE(isSerialModeAvailable(inv, GeneralSettings::AUX1Context));
  EXPECT_FALSE(isSerialModeAvailable(inv, GeneralSettings::VCPContext));

  selectFirmware("tx16s");
  EXPECT_FALSE(isSerialModeAvailable(inv, GeneralSettings::AUX1Context));
}

TEST(SerialMode, TrainerMasterSerialFollowsSbusTrainerInv)
{
  selectFirmware("tx16smk3");

  GeneralSettings gs;
  gs.serialPort[GeneralSettings::SP_AUX1] =
      GeneralSettings::AUX_SERIAL_SBUS_TRAINER_INV;
  ModelData model;

  EXPECT_TRUE(model.isTrainerModeAvailable(gs, getCurrentFirmware(),
                                           TRAINER_MODE_MASTER_SERIAL));
}
