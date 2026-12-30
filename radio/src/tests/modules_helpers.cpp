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

#include <vector>

#include "gtests.h"

class ModulesHelpersTest : public EdgeTxTest {};

#if defined(MULTIMODULE) && defined(HARDWARE_INTERNAL_MODULE)

// 'multi.rfProtocol' shares storage with other module types' data. An
// AFHDS2A module whose bound receiver ID starts with a FrSky Multi protocol
// number must not be treated as D16/R9 (it would open the FrSky bind menu
// instead of binding).
TEST_F(ModulesHelpersTest, multiProtocolChecksIgnoreOtherModuleTypes)
{
  const uint8_t frskyProtocols[] = {
      MODULE_SUBTYPE_MULTI_FRSKYX,
      MODULE_SUBTYPE_MULTI_FRSKYX2,
      MODULE_SUBTYPE_MULTI_FRSKY_R9,
  };

  for (auto proto : frskyProtocols) {
    setModuleType(INTERNAL_MODULE, MODULE_TYPE_FLYSKY_AFHDS2A);
    g_model.moduleData[INTERNAL_MODULE].flysky.rx_id[0] = proto;

    EXPECT_FALSE(isModuleD16(INTERNAL_MODULE)) << "rx_id[0]=" << (int)proto;
    EXPECT_FALSE(IS_D16_MULTI(INTERNAL_MODULE)) << "rx_id[0]=" << (int)proto;
    EXPECT_FALSE(IS_R9_MULTI(INTERNAL_MODULE)) << "rx_id[0]=" << (int)proto;
  }
}

TEST_F(ModulesHelpersTest, multiProtocolChecksMatchMultimodule)
{
  setModuleType(INTERNAL_MODULE, MODULE_TYPE_MULTIMODULE);

  g_model.moduleData[INTERNAL_MODULE].multi.rfProtocol =
      MODULE_SUBTYPE_MULTI_FRSKYX;
  EXPECT_TRUE(isModuleD16(INTERNAL_MODULE));
  EXPECT_FALSE(IS_R9_MULTI(INTERNAL_MODULE));

  g_model.moduleData[INTERNAL_MODULE].multi.rfProtocol =
      MODULE_SUBTYPE_MULTI_FRSKYX2;
  EXPECT_TRUE(isModuleD16(INTERNAL_MODULE));

  g_model.moduleData[INTERNAL_MODULE].multi.rfProtocol =
      MODULE_SUBTYPE_MULTI_FRSKY_R9;
  EXPECT_FALSE(isModuleD16(INTERNAL_MODULE));
  EXPECT_TRUE(IS_R9_MULTI(INTERNAL_MODULE));
}

#endif

#if defined(HARDWARE_EXTERNAL_MODULE)

// AFHDS2A is only supported by the internal module driver
TEST_F(ModulesHelpersTest, afhds2aNotAvailableAsExternalModule)
{
  EXPECT_FALSE(isExternalModuleAvailable(MODULE_TYPE_FLYSKY_AFHDS2A));
}

#endif

#if defined(PCBAX12)

// What the menu of a bay offers, as in gui/colorlcd/module/module_setup.cpp
static std::vector<int> offeredTypes(int module)
{
  std::vector<int> types;
  for (int type = 0; type < MODULE_TYPE_COUNT; type++)
    if (type == MODULE_TYPE_NONE ||
        (module == INTERNAL_MODULE ? isInternalModuleAvailable(type)
                                   : isExternalModuleAvailable(type)))
      types.push_back(type);
  return types;
}

TEST_F(ModulesHelpersTest, ax12ModulesOnlyInOneBay)
{
  const std::vector<int> none = {MODULE_TYPE_NONE};
  const std::vector<int> crossfire = {MODULE_TYPE_NONE, MODULE_TYPE_CROSSFIRE};
  const std::vector<int> external = {MODULE_TYPE_NONE, MODULE_TYPE_CROSSFIRE,
                                     MODULE_TYPE_MULTIMODULE};
  g_eeGeneral.internalModule = MODULE_TYPE_CROSSFIRE;

  EXPECT_EQ(offeredTypes(INTERNAL_MODULE), crossfire);
  EXPECT_EQ(offeredTypes(EXTERNAL_MODULE), external);

  setModuleType(INTERNAL_MODULE, MODULE_TYPE_CROSSFIRE);
  EXPECT_EQ(offeredTypes(INTERNAL_MODULE), crossfire);
  EXPECT_EQ(offeredTypes(EXTERNAL_MODULE), none);

  setModuleType(INTERNAL_MODULE, MODULE_TYPE_NONE);
  for (int type : {MODULE_TYPE_CROSSFIRE, MODULE_TYPE_MULTIMODULE}) {
    setModuleType(EXTERNAL_MODULE, type);
    EXPECT_EQ(offeredTypes(INTERNAL_MODULE), none);
    EXPECT_EQ(offeredTypes(EXTERNAL_MODULE), external);
  }
}

TEST_F(ModulesHelpersTest, ax12NoTrainerJack)
{
  EXPECT_TRUE(isTrainerModeAvailable(TRAINER_MODE_OFF));
  EXPECT_FALSE(isTrainerModeAvailable(TRAINER_MODE_MASTER_TRAINER_JACK));
  EXPECT_FALSE(isTrainerModeAvailable(TRAINER_MODE_SLAVE));
}

TEST_F(ModulesHelpersTest, ax12NoTrainerOverTheBay)
{
  for (int type : {MODULE_TYPE_NONE, MODULE_TYPE_CROSSFIRE,
                   MODULE_TYPE_MULTIMODULE}) {
    for (int module : {INTERNAL_MODULE, EXTERNAL_MODULE}) {
      setModuleType(module, type);
      for (int mode : {TRAINER_MODE_MASTER_SBUS_EXTERNAL_MODULE,
                       TRAINER_MODE_MASTER_CPPM_EXTERNAL_MODULE})
        EXPECT_FALSE(isTrainerModeAvailable(mode)) << mode;
      setModuleType(module, MODULE_TYPE_NONE);
    }
  }
}

#endif
