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

#include "hal/adc_driver.h"
#include "analogs.h"
#include "storage/yaml/yaml_tree_walker.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_bits.h"

static const char _radio_config[] =
    "potsConfig: \n"
    "   P1:\n"
    "      type: without_detent\n"
    "      name: \"\"\n"
    "   P2:\n"
    "      type: multipos_switch\n"
    "      name: \"\"\n"
    "   P3:\n"
    "      type: with_detent\n"
    "      name: \"\"\n"
    "   SL1:\n"
    "      type: slider\n"
    "      name: \"\"\n"
    "   SL2:\n"
    "      type: slider\n"
    "      name: \"\"\n"
    "switchConfig: \n"
    "   SA:\n"
    "      type: 3pos\n"
    "      name: \"\"\n"
    "   SB:\n"
    "      type: 3pos\n"
    "      name: \"\"\n"
    "   SC:\n"
    "      type: 3pos\n"
    "      name: \"\"\n"
    "   SD:\n"
    "      type: 3pos\n"
    "      name: \"\"\n"
    "   SE:\n"
    "      type: 3pos\n"
    "      name: \"\"\n"
    "   SF:\n"
    "      type: 2pos\n"
    "      name: \"\"\n"
    "   SG:\n"
    "      type: 3pos\n"
    "      name: \"\"\n"
    "   SH:\n"
    "      type: toggle\n"
    "      name: \"\"\n";

static void loadRadioYamlStr(const char* str)
{
  YamlTreeWalker tree;
  tree.reset(get_radiodata_nodes(), (uint8_t*)&g_eeGeneral);

  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);

  size_t len = strlen(str);
  yp.parse(str, len);
}

// Up to 2.9, sliders had a section of their own
#if defined(RADIO_X10) || defined(RADIO_X9DP2019)
TEST(Sources, SlidersOfOlderVersions)
{
  const RadioData saved = g_eeGeneral;
  g_eeGeneral.potsConfig = 0;
  g_eeGeneral.stickInvert = 0;

#if defined(RADIO_X10)
  loadRadioYamlStr(
      "potsConfig: \n"
      "   S1:\n"
      "      type: with_detent\n"
      "      name: \"\"\n"
      "   6POS:\n"
      "      type: multipos_switch\n"
      "      name: \"\"\n"
      "   S2:\n"
      "      type: without_detent\n"
      "      name: \"\"\n"
      "slidersConfig: \n"
      "   LS:\n"
      "      type: with_detent\n"
      "      name: \"lft\"\n"
      "   RS:\n"
      "      type: with_detent\n"
      "      name: \"\"\n"
      "   EXT1:\n"
      "      type: none\n"
      "      name: \"\"\n");
  const uint8_t expected[] = {FLEX_POT_CENTER, FLEX_MULTIPOS, FLEX_POT,
                              FLEX_SLIDER, FLEX_SLIDER, FLEX_NONE};
  const uint8_t named = 3;
#else
  loadRadioYamlStr(
      "slidersConfig: \n"
      "   SLIDER1:\n"
      "      type: with_detent\n"
      "      name: \"lft\"\n"
      "   SLIDER2:\n"
      "      type: with_detent\n"
      "      name: \"\"\n"
      "potsConfig: \n"
      "   POT1:\n"
      "      type: with_detent\n"
      "      name: \"\"\n"
      "   POT2:\n"
      "      type: without_detent\n"
      "      name: \"\"\n");
  const uint8_t expected[] = {FLEX_POT_CENTER, FLEX_POT, FLEX_SLIDER,
                              FLEX_SLIDER};
  const uint8_t named = 2;
#endif

  for (uint8_t i = 0; i < DIM(expected); i++)
    EXPECT_EQ(expected[i], getPotType(i)) << (int)i;
  EXPECT_STREQ("lft", analogGetCustomLabel(ADC_INPUT_FLEX, named));
  EXPECT_EQ(0, g_eeGeneral.stickInvert);

  analogSetCustomLabel(ADC_INPUT_FLEX, named, "", 0);
  g_eeGeneral = saved;
}
#endif

TEST(Sources, getSourceString)
{
  loadRadioYamlStr(_radio_config);

#if defined(IMU)
  EXPECT_STREQ(getSourceString(MIXSRC_TILT_X), "TltX");
  EXPECT_STREQ(getSourceString(MIXSRC_TILT_Y), "TltY");
  EXPECT_STREQ(getSourceString(MIXSRC_G_FORCE), "Accl");
#endif

#if defined(PCBHORUS)
  EXPECT_STREQ(getSourceString(MIXSRC_SPACEMOUSE_A), "smA");
  EXPECT_STREQ(getSourceString(MIXSRC_SPACEMOUSE_B), "smB");
  EXPECT_STREQ(getSourceString(MIXSRC_SPACEMOUSE_C), "smC");
  EXPECT_STREQ(getSourceString(MIXSRC_SPACEMOUSE_D), "smD");
  EXPECT_STREQ(getSourceString(MIXSRC_SPACEMOUSE_E), "smE");
  EXPECT_STREQ(getSourceString(MIXSRC_SPACEMOUSE_F), "smF");
#endif

  EXPECT_STREQ(getSourceString(MIXSRC_MIN), STR_MENU_MIN);
  EXPECT_STREQ(getSourceString(MIXSRC_MAX), STR_MENU_MAX);

#if defined(HELI)
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_HELI), "CYC1");
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_HELI + 1), "CYC2");
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_HELI + 2), "CYC3");
#else
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_HELI), "[C1]");
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_HELI + 1), "[C2]");
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_HELI + 2), "[C3]");
#endif
#if defined(SURFACE_RADIO)
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_TRIM), CHAR_TRIM "ST");
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_TRIM + 1), CHAR_TRIM "TH");
#else
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_TRIM), CHAR_TRIM "Rud");
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_TRIM + 1), CHAR_TRIM "Ele");
  EXPECT_STREQ(getSourceString(MIXSRC_FIRST_TRIM + 2), CHAR_TRIM "Thr");
#endif
}
