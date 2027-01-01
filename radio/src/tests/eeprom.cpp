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

#if defined(RTC_BACKUP_RAM)
#include "storage/rtc_backup.h"

class StorageTest : public EdgeTxTest
{
 protected:
  static void clear()
  {
    memclear(&g_model, sizeof(g_model));
    memclear(&g_eeGeneral, sizeof(g_eeGeneral));
  }

  template <class T>
  static std::string bytes(const T& data)
  {
    return std::string((const char*)&data, sizeof(data));
  }

  // The backup is refused before or after the settings are cleared
  static void expectRefused(bool cleared)
  {
    g_model.mixData[0].weight = 1;
    g_eeGeneral.vBatWarn = 2;
    EXPECT_FALSE(rambackupRestore());
    EXPECT_EQ(cleared ? 0 : 1, g_model.mixData[0].weight);
    EXPECT_EQ(cleared ? 0 : 2, g_eeGeneral.vBatWarn);
    EXPECT_EQ(cleared, is_memclear(&g_model, sizeof(g_model)));
    EXPECT_EQ(cleared, is_memclear(&g_eeGeneral, sizeof(g_eeGeneral)));
  }
};

TEST_F(StorageTest, BackupAndRestore)
{
  g_model.mixData[1].weight = 42;
  g_model.telemetrySensors[MAX_TELEMETRY_SENSORS - 1].init("Last");
  g_model.switchWarning = 5;
  g_model.trainerData.channelsStart = 3;
  g_model.view = 1;
  g_eeGeneral.internalModule = MODULE_TYPE_CROSSFIRE;
  g_eeGeneral.beepMode = e_mode_alarms;
  g_eeGeneral.trainer.mix[3].studWeight = 50;
  g_eeGeneral.serialPort = 6;
  g_eeGeneral.globalTimer = 1234;

  auto model = bytes<ModelCoreData>(g_model);
  auto radio = bytes<RadioCoreData>(g_eeGeneral);
  rambackupWrite();

  clear();
  ASSERT_TRUE(rambackupRestore());

  EXPECT_EQ(model, bytes<ModelCoreData>(g_model));
  EXPECT_EQ(radio, bytes<RadioCoreData>(g_eeGeneral));
  EXPECT_EQ(e_mode_alarms, g_eeGeneral.beepMode);
  EXPECT_EQ(0, g_model.view);
  EXPECT_EQ(0u, g_eeGeneral.globalTimer);
}

TEST_F(StorageTest, BackupRefused)
{
  rambackupWrite();
  const RamBackup backup = *ramBackup;
  ASSERT_NE(0, backup.modelSize);
  ASSERT_NE(0, backup.radioSize);

  ramBackup->modelSize = 0;
  expectRefused(false);

  *ramBackup = backup;
  ramBackup->radioSize = 0;
  expectRefused(false);

  *ramBackup = backup;
  ramBackup->radioSize = sizeof(ramBackup->data) - backup.modelSize + 1;
  expectRefused(false);

  // Invalid data in the model and in the radio settings
  *ramBackup = backup;
  ramBackup->data[0] = 0;
  expectRefused(true);

  *ramBackup = backup;
  ramBackup->data[backup.modelSize] = 0;
  expectRefused(true);

  // Valid data of structures with other sizes
  static const uint8_t other[100] = {1};
  *ramBackup = backup;
  ramBackup->modelSize = compress(ramBackup->data, sizeof(ramBackup->data),
                                  other, sizeof(other));
  expectRefused(true);

  *ramBackup = backup;
  EXPECT_TRUE(rambackupRestore());
}

TEST_F(StorageTest, BackupWithoutSensors)
{
  // Bytes that cannot be compressed, as many as fit without the sensors
  memset(g_model.expoData, 0x55, sizeof(g_model.expoData));
  memset(g_model.logicalSw, 0x55, sizeof(g_model.logicalSw));
  memset(g_model.customFn, 0x55, sizeof(g_model.customFn));
  memset(g_eeGeneral.customFn, 0x55, sizeof(g_eeGeneral.customFn));
  g_model.modelSFDisabled = 1;
  for (auto& mix : g_model.mixData) {
    memset(&mix, 0x55, sizeof(mix));
    rambackupWrite();
    if (ramBackup->modelSize == 0) {
      memclear(&mix, sizeof(mix));
      break;
    }
  }

  memset(g_model.telemetrySensors, 0x55, sizeof(g_model.telemetrySensors));
  rambackupWrite();
  ASSERT_NE(0, ramBackup->modelSize);

  memclear(g_model.telemetrySensors, sizeof(g_model.telemetrySensors));
  auto model = bytes<ModelCoreData>(g_model);
  auto radio = bytes<RadioCoreData>(g_eeGeneral);

  memset(&g_model, 0x55, sizeof(g_model));
  memset(&g_eeGeneral, 0x55, sizeof(g_eeGeneral));
  ASSERT_TRUE(rambackupRestore());
  EXPECT_EQ(model, bytes<ModelCoreData>(g_model));
  EXPECT_EQ(radio, bytes<RadioCoreData>(g_eeGeneral));
}

TEST_F(StorageTest, BackupDoesNotFit)
{
  rambackupWrite();

  memset(&g_model, 0x55, sizeof(g_model));
  rambackupWrite();
  EXPECT_EQ(0, ramBackup->modelSize);
  EXPECT_EQ(0, ramBackup->radioSize);

  clear();
  expectRefused(false);
}
#endif
