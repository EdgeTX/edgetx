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
#include "crc.h"
#include "mixes.h"
#include "storage/rtc_backup.h"

class StorageTest : public EdgeTxTest
{
 protected:
  void SetUp() override
  {
    EdgeTxTest::SetUp();
    clear();
  }

  void TearDown() override { clear(); }

  static void clear()
  {
    memclear(&g_model, sizeof(g_model));
    memclear(&g_eeGeneral, sizeof(g_eeGeneral));
    updateMixCount();
  }

  template <class T>
  static std::string bytes(const T& data)
  {
    return std::string((const char*)&data, sizeof(data));
  }

  static void updateCrc()
  {
    uint16_t sizes[] = {ramBackup->modelSize, ramBackup->radioSize};
    ramBackup->crc =
        crc16(CRC_1021, ramBackup->data, sizes[0] + sizes[1],
              crc16(CRC_1021, (const uint8_t*)sizes, sizeof(sizes)));
  }

  // The defaults of the settings for the display, which are not in the backup
  static void expectDisplayDefaults()
  {
    const RadioData radio = g_eeGeneral;
    generalDefault();
#if defined(LCD_CONTRAST_DEFAULT)
    EXPECT_NE(0, radio.contrast);
    EXPECT_EQ(g_eeGeneral.contrast, radio.contrast);
#endif
#if defined(COLORLCD)
    EXPECT_EQ(g_eeGeneral.blOffBright, radio.blOffBright);
#endif
    EXPECT_NE(e_backlight_mode_off, radio.backlightMode);
    EXPECT_EQ(g_eeGeneral.backlightMode, radio.backlightMode);
    EXPECT_EQ(g_eeGeneral.backlightBright, radio.backlightBright);
    EXPECT_EQ(g_eeGeneral.lightAutoOff, radio.lightAutoOff);
    g_eeGeneral = radio;
  }

  // All is empty after a refused backup, but for the display
  static void expectRefused()
  {
    g_model.mixData[0].weight = 1;
    g_eeGeneral.vBatWarn = 2;
    EXPECT_FALSE(rambackupRestore());
    EXPECT_TRUE(is_memclear(&g_model, sizeof(g_model)));
    EXPECT_EQ(0, getMixCount());
    expectDisplayDefaults();

    auto radio = bytes<RadioData>(g_eeGeneral);
    clear();
    generalDefaultDisplay();
    EXPECT_EQ(bytes<RadioData>(g_eeGeneral), radio);
  }
};

TEST_F(StorageTest, BackupAndRestore)
{
  g_model.mixData[0].weight = 41;
  g_model.mixData[1].weight = 42;
  g_model.telemetrySensors[MAX_TELEMETRY_SENSORS - 1].init("Last");
  g_model.switchWarning = 5;
  g_model.thrTraceSrc = 2;
  g_model.trainerData.channelsStart = 3;
  g_model.view = 1;
  g_eeGeneral.internalModule = MODULE_TYPE_CROSSFIRE;
  g_eeGeneral.backlightMode = e_backlight_mode_off;
  g_eeGeneral.backlightBright = 100;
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
  EXPECT_EQ(2, getMixCount());
  EXPECT_EQ(0, g_model.view);
  EXPECT_EQ(0u, g_model.switchWarning);
  EXPECT_EQ(0u, g_eeGeneral.globalTimer);
  expectDisplayDefaults();
}

TEST_F(StorageTest, BackupRefused)
{
  rambackupWrite();
  const RamBackup backup = *ramBackup;
  ASSERT_NE(0, backup.modelSize);
  ASSERT_NE(0, backup.radioSize);

  ramBackup->modelSize = 0;
  expectRefused();

  *ramBackup = backup;
  ramBackup->radioSize = 0;
  expectRefused();

  *ramBackup = backup;
  ramBackup->radioSize = sizeof(ramBackup->data) - backup.modelSize + 1;
  expectRefused();

  // Another layout with the same sizes
  *ramBackup = backup;
  ramBackup->layoutId ^= 1;
  expectRefused();

  // One bit changed in the first and the last byte and in the CRC
  for (uint8_t* byte :
       {ramBackup->data,
        ramBackup->data + backup.modelSize + backup.radioSize - 1,
        (uint8_t*)&ramBackup->crc}) {
    *ramBackup = backup;
    *byte ^= 1;
    expectRefused();
  }

  // Other sizes with the same sum
  *ramBackup = backup;
  ramBackup->modelSize -= 1;
  ramBackup->radioSize += 1;
  expectRefused();

  // Invalid data in the model and in the radio settings
  *ramBackup = backup;
  ramBackup->data[0] = 0;
  updateCrc();
  expectRefused();

  *ramBackup = backup;
  ramBackup->data[backup.modelSize] = 0;
  updateCrc();
  expectRefused();

  // Valid data of structures with other sizes
  static const uint8_t other[100] = {1};
  *ramBackup = backup;
  ramBackup->modelSize = compress(ramBackup->data, sizeof(ramBackup->data),
                                  other, sizeof(other));
  ramBackup->radioSize = compress(ramBackup->data + ramBackup->modelSize, 100,
                                  other, sizeof(other));
  updateCrc();
  expectRefused();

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
  expectRefused();
}
#endif
