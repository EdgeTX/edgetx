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

// What the radio's model arena changed for Companion: line limits per radio

#include "gtests.h"

#include <QByteArray>

#include "firmwares/eeprominterface.h"
#include "firmwares/edgetx/edgetxinterface.h"

// F4 radios keep 64 mix and input lines, the others have 128
TEST(ModelArena, LineLimitsPerRadio)
{
  Firmware* f4 = Firmware::getFirmwareForFlavour("tx16s");
  Firmware* h7 = Firmware::getFirmwareForFlavour("tx16smk3");
  ASSERT_NE(f4, nullptr);
  ASSERT_NE(h7, nullptr);
  EXPECT_EQ(f4->getCapability(Mixes), 64);
  EXPECT_EQ(f4->getCapability(Expos), 64);
  EXPECT_EQ(h7->getCapability(Mixes), 128);
  EXPECT_EQ(h7->getCapability(Expos), 128);
}

TEST(ModelArena, MoreThan64LinesRoundTrip)
{
  Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("tx16smk3"));

  ModelData m;
  m.clear();
  m.used = true;
  for (int i = 0; i < 100; i++) {
    m.mixData[i].destCh = i / 8 + 1;
    m.mixData[i].srcRaw = RawSource(SOURCE_TYPE_MAX);
    m.mixData[i].weight = i + 1;
    m.expoData[i].chn = i / 8;
    m.expoData[i].mode = INPUT_MODE_BOTH;
    m.expoData[i].srcRaw = RawSource(SOURCE_TYPE_MAX);
    m.expoData[i].weight = i + 1;
  }

  QByteArray y;
  writeModelToYaml(m, y);
  ModelData m2;
  m2.clear();
  loadModelFromYaml(m2, y);

  for (int i = 0; i < 100; i++) {
    EXPECT_EQ(m2.mixData[i].destCh, m.mixData[i].destCh) << "mix " << i;
    EXPECT_EQ(m2.mixData[i].weight, m.mixData[i].weight) << "mix " << i;
    EXPECT_EQ(m2.expoData[i].chn, m.expoData[i].chn) << "input line " << i;
    EXPECT_EQ(m2.expoData[i].weight, m.expoData[i].weight) << "input line " << i;
  }
  EXPECT_TRUE(m2.mixData[100].isEmpty());
  EXPECT_TRUE(m2.expoData[100].isEmpty());
}
