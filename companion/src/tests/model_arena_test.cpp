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

// Output mapping (srcCh) and the names of outputs (CHn) and mixer
// channels (MXn)

namespace {

ModelData yamlRoundTrip(const ModelData& in, QByteArray& y)
{
  writeModelToYaml(in, y);
  ModelData out;
  out.clear();
  loadModelFromYaml(out, y);
  return out;
}

class OutputMapping : public ::testing::Test
{
 protected:
  void SetUp() override
  {
    Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("tx16smk3"));
  }
};

}  // namespace

TEST_F(OutputMapping, RoundTrip)
{
  ModelData m;
  m.clear();
  m.used = true;
  m.limitData[0].srcCh = 3;
  m.limitData[1].srcCh = -1;
  strcpy(m.limitData[2].name, "Gear");
  strcpy(m.mixChannelNames[2], "Flaps");

  QByteArray y;
  ModelData m2 = yamlRoundTrip(m, y);
  EXPECT_EQ(m2.limitData[0].srcCh, 3);
  EXPECT_EQ(m2.limitData[1].srcCh, -1);
  EXPECT_EQ(m2.limitData[2].srcCh, 0);
  EXPECT_STREQ(m2.limitData[2].name, "Gear");
  EXPECT_STREQ(m2.mixChannelNames[2], "Flaps");

  EXPECT_TRUE(y.contains("outName: Gear")) << y.toStdString();
  EXPECT_FALSE(y.contains(" name: Gear")) << y.toStdString();
  EXPECT_TRUE(y.contains("mixChannelNames:")) << y.toStdString();
}

// As the radio writes it
TEST_F(OutputMapping, RadioWrittenDecodes)
{
  QByteArray y(
      "limitData: \n"
      "   2: \n"
      "      min: 0\n"
      "      max: 0\n"
      "      offset: 0\n"
      "      ppmCenter: 0\n"
      "      symetrical: 0\n"
      "      revert: 0\n"
      "      curve: 0\n"
      "      srcCh: 5\n"
      "      outName: \"Gear\"\n"
      "mixChannelNames: \n"
      "   0: \n"
      "      val: \"Ail\"\n");
  ModelData m;
  m.clear();
  loadModelFromYaml(m, y);
  EXPECT_EQ(m.limitData[2].srcCh, 5);
  EXPECT_STREQ(m.limitData[2].name, "Gear");
  EXPECT_STREQ(m.mixChannelNames[0], "Ail");
  EXPECT_STREQ(m.mixChannelNames[2], "");
}

// The old "name" is the output name and, once, the mixer channel name (as on
// the radio); a mixer channel name in the file wins
TEST_F(OutputMapping, LegacyOutputNameCopiedToMixerChannel)
{
  QByteArray y(
      "limitData:\n"
      "   2:\n"
      "      name: \"Gear\"\n"
      "   3:\n"
      "      name: \"Flap\"\n"
      "mixChannelNames:\n"
      "   3:\n"
      "      val: \"Flp2\"\n");
  ModelData m;
  m.clear();
  loadModelFromYaml(m, y);
  EXPECT_STREQ(m.limitData[2].name, "Gear");
  EXPECT_STREQ(m.mixChannelNames[2], "Gear");
  EXPECT_STREQ(m.limitData[3].name, "Flap");
  EXPECT_STREQ(m.mixChannelNames[3], "Flp2");

  // written back as "outName": no second copy after the user clears it
  m.mixChannelNames[2][0] = '\0';
  QByteArray y2;
  ModelData m2 = yamlRoundTrip(m, y2);
  EXPECT_STREQ(m2.limitData[2].name, "Gear");
  EXPECT_STREQ(m2.mixChannelNames[2], "");
}

// Outputs keep the mixer channel they take, and mixer channel names follow
// their channel, when channels are inserted, deleted or moved
TEST_F(OutputMapping, FollowsChannelEdits)
{
  ModelData m;
  m.clear();
  m.limitData[0].srcCh = 5;   // output 1 takes MX5
  m.limitData[1].srcCh = 3;   // output 2 takes MX3
  strcpy(m.mixChannelNames[4], "Thr");

  m.limitsInsert(3);           // new CH4 / MX4
  EXPECT_EQ(m.limitData[0].srcCh, 6);
  EXPECT_EQ(m.limitData[1].srcCh, 3);
  EXPECT_STREQ(m.mixChannelNames[5], "Thr");
  EXPECT_STREQ(m.mixChannelNames[4], "");

  m.limitsMove(5, -1);         // MX6 <-> MX5
  EXPECT_EQ(m.limitData[0].srcCh, 5);
  EXPECT_STREQ(m.mixChannelNames[4], "Thr");

  m.limitsDelete(2);           // MX3 goes away
  EXPECT_EQ(m.limitData[1].srcCh, -1);
  EXPECT_EQ(m.limitData[0].srcCh, 4);
  EXPECT_STREQ(m.mixChannelNames[3], "Thr");
}

// Labels follow the value: a channel source is a mixer channel (MXn), an
// output is a receiver channel (CHn)
TEST_F(OutputMapping, Labels)
{
  ModelData m;
  m.clear();
  EXPECT_EQ(RawSource(SOURCE_TYPE_CH, 3).toString(&m), "MX3");
  EXPECT_EQ(m.limitData[2].nameToString(2), "CH3");

  strcpy(m.limitData[2].name, "Gear");
  EXPECT_EQ(RawSource(SOURCE_TYPE_CH, 3).toString(&m), "MX3");
  EXPECT_EQ(m.limitData[2].nameToString(2), "CH3:Gear");
  strcpy(m.mixChannelNames[2], "Flap");
  EXPECT_EQ(RawSource(SOURCE_TYPE_CH, 3).toString(&m), "MX3:Flap");

  EXPECT_EQ(m.limitData[2].srcChToString(&m, 2), "MX3:Flap");
  m.limitData[2].srcCh = 5;
  EXPECT_EQ(m.limitData[2].srcChToString(&m, 2), "MX5");
  m.limitData[2].srcCh = -1;
  EXPECT_EQ(m.limitData[2].srcChToString(&m, 2), "---");

  // an override function acts on an output
  EXPECT_EQ(CustomFunctionData::funcToString((AssignFunc)(FuncOverrideCH1 + 2), &m),
            "Override CH3:Gear");
}
