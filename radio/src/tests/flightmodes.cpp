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
#include "flightmodes.h"
#include "names.h"
#include "model_arena.h"
#include "storage/sdcard_yaml.h"
#include "storage/sdcard_common.h"
#include "location.h"

#include <sys/stat.h>
#include <unistd.h>

class FlightModesTest : public EdgeTxTest {};

TEST_F(FlightModesTest, DefaultModelHasOnlyFM0)
{
  EXPECT_EQ(flightModesAllocated(), 1);
  EXPECT_EQ(gvarsAllocated(), 0);

  // Anything not allocated reads as the defaults
  EXPECT_TRUE(flightModeAddress(5)->swtch.isNone());
  EXPECT_EQ(flightModeAddress(5)->trim[0].mode, 0);  // use FM0
  EXPECT_EQ(gvarDataAddress(3)->min, 0);
  EXPECT_EQ(GVAR_VALUE(3, 0), 0);
  EXPECT_EQ(GVAR_VALUE(3, 4), GVAR_MAX + 1);  // use FM0
  EXPECT_TRUE(isFlightModeEmpty(5));
  EXPECT_TRUE(isGVarEmpty(3));
}

TEST_F(FlightModesTest, GrowKeepsValuesAndFillsDefaults)
{
  int16_t* v = gvarValueAllocAt(1, 1);
  ASSERT_NE(v, nullptr);
  *v = 42;
  EXPECT_EQ(flightModesAllocated(), 2);
  EXPECT_EQ(gvarsAllocated(), 2);

  // Grow both dimensions: the values are re-spread
  ASSERT_NE(gvarValueAllocAt(4, 3), nullptr);
  EXPECT_EQ(flightModesAllocated(), 4);
  EXPECT_EQ(gvarsAllocated(), 5);
  EXPECT_EQ(GVAR_VALUE(1, 1), 42);
  for (uint8_t fm = 0; fm < 4; fm++) {
    for (uint8_t gv = 0; gv < 5; gv++) {
      if (fm == 1 && gv == 1) continue;
      EXPECT_EQ(GVAR_VALUE(gv, fm), fm == 0 ? 0 : GVAR_MAX + 1)
          << "gv " << (int)gv << " fm " << (int)fm;
    }
  }
}

TEST_F(FlightModesTest, TrimTrailingFreesDefaults)
{
  FlightModeData* fm = flightModeAllocAt(3);
  ASSERT_NE(fm, nullptr);
  fm->swtch = SwitchRef_(SWITCH_TYPE_SWITCH, 1);
  *gvarValueAllocAt(2, 3) = 10;
  *gvarValueAllocAt(5, 1) = 20;
  EXPECT_EQ(flightModesAllocated(), 4);
  EXPECT_EQ(gvarsAllocated(), 6);

  // Nothing at the end is empty yet
  flightModesGVarsTrimTrailing();
  EXPECT_EQ(flightModesAllocated(), 4);
  EXPECT_EQ(gvarsAllocated(), 6);

  // Clearing GV6 shrinks the GVars, values of the others move along
  gvarClear(5);
  EXPECT_EQ(gvarsAllocated(), 3);
  EXPECT_EQ(GVAR_VALUE(2, 3), 10);
  EXPECT_EQ(GVAR_VALUE(5, 1), GVAR_MAX + 1);

  // FM3 is kept by its switch and by the GVar value
  fm = flightModeAllocAt(3);
  fm->swtch = SwitchRef{};
  flightModesGVarsTrimTrailing();
  EXPECT_EQ(flightModesAllocated(), 4);

  flightModeClear(3);
  EXPECT_EQ(flightModesAllocated(), 1);
  EXPECT_EQ(gvarsAllocated(), 0);
}

TEST_F(FlightModesTest, SetGVarValueNeedsAllocation)
{
  // The mixer side never allocates
  EXPECT_FALSE(gvarValueStore(2, 0, 5));
  EXPECT_EQ(GVAR_VALUE(2, 0), 0);

  ASSERT_NE(gvarAllocAt(2), nullptr);
  EXPECT_TRUE(gvarValueStore(2, 0, 5));
  EXPECT_EQ(GVAR_VALUE(2, 0), 5);
}

#if defined(GVARS)
TEST_F(FlightModesTest, AdjustedGVarsStayAllocated)
{
  CustomFunctionData* cfn = customFnAllocAt(0);
  ASSERT_NE(cfn, nullptr);
  cfn->swtch = SwitchRef_(SWITCH_TYPE_SWITCH, 1);
  cfn->func = FUNC_ADJUST_GVAR;
  CFN_GVAR_INDEX(cfn) = 4;

  gvarsAllocReferenced();
  EXPECT_EQ(gvarsAllocated(), 5);

  // Left at defaults, but still kept for the function
  flightModesGVarsTrimTrailing();
  EXPECT_EQ(gvarsAllocated(), 5);
  EXPECT_TRUE(gvarValueStore(4, 0, 7));
}
#endif

TEST_F(FlightModesTest, TrimWritesFollowTheChain)
{
  // FM2 uses FM0's trims (default): the write lands on FM0
  EXPECT_TRUE(setTrimValue(2, 0, 30));
  EXPECT_EQ(flightModesAllocated(), 1);
  EXPECT_EQ(getRawTrimValue(0, 0).value, 30);

  // FM2 with its own trim
  FlightModeData* fm = flightModeAllocAt(2);
  ASSERT_NE(fm, nullptr);
  fm->trim[0].mode = 2 * 2;  // own value
  EXPECT_TRUE(setTrimValue(2, 0, -12));
  EXPECT_EQ(getRawTrimValue(2, 0).value, -12);
  EXPECT_EQ(getRawTrimValue(0, 0).value, 30);
}

TEST_F(FlightModesTest, YamlRoundTripSparse)
{
  char tmpDir[] = "/tmp/edgetx_test_XXXXXX";
  ASSERT_NE(mkdtemp(tmpDir), nullptr);
  char modelsDir[256];
  snprintf(modelsDir, sizeof(modelsDir), "%s/MODELS", tmpDir);
  mkdir(modelsDir, 0755);
  simuFatfsSetPaths(tmpDir, nullptr);

  FlightModeData* fm = flightModeAllocAt(3);
  ASSERT_NE(fm, nullptr);
  fm->swtch = SwitchRef_(SWITCH_TYPE_SWITCH, 2);
  nameSet(NAME_FLIGHT_MODE, 3, "Land");
  GVarData* gv = gvarAllocAt(1);
  ASSERT_NE(gv, nullptr);
  nameSet(NAME_GVAR, 1, "Rt");
  *gvarValueAllocAt(1, 0) = 25;
  *gvarValueAllocAt(1, 3) = -40;
  uint32_t used = g_modelArena.usedBytes();
  uint16_t counts[MODEL_ARENA_NUM_SECTIONS];
  for (int i = 0; i < MODEL_ARENA_NUM_SECTIONS; i++)
    counts[i] = g_modelArena.sectionCount(i);

  static const char* testFile = "test_fm.yml";
  ASSERT_EQ(writeModelYaml(testFile), nullptr);

  memset(&g_model, 0, sizeof(g_model));
  namesReset();
  uint16_t emptyCounts[MODEL_ARENA_NUM_SECTIONS] = {};
  g_modelArena.layout(emptyCounts);
  g_modelArena.clear();

  ASSERT_EQ(readModelYaml(testFile, (uint8_t*)&g_model, sizeof(g_model)),
            nullptr);

  EXPECT_EQ(flightModesAllocated(), 4);
  EXPECT_EQ(gvarsAllocated(), 2);
  EXPECT_EQ(g_modelArena.usedBytes(), used);
  for (int i = 0; i < MODEL_ARENA_NUM_SECTIONS; i++)
    EXPECT_EQ(g_modelArena.sectionCount(i), counts[i]) << "section " << i;
  EXPECT_EQ(flightModeAddress(3)->swtch, SwitchRef_(SWITCH_TYPE_SWITCH, 2));
  EXPECT_STREQ(nameGet(NAME_FLIGHT_MODE, 3), "Land");
  EXPECT_TRUE(isFlightModeEmpty(1));
  EXPECT_STREQ(nameGet(NAME_GVAR, 1), "Rt");
  EXPECT_EQ(GVAR_VALUE(1, 0), 25);
  EXPECT_EQ(GVAR_VALUE(1, 3), -40);
  EXPECT_EQ(GVAR_VALUE(1, 2), GVAR_MAX + 1);
  EXPECT_EQ(GVAR_VALUE(0, 3), GVAR_MAX + 1);

  simuFatfsSetPaths(TESTS_PATH, nullptr);
  if (!HasFailure()) {
    char filePath[256];
    snprintf(filePath, sizeof(filePath), "%s/MODELS/%s", tmpDir, testFile);
    remove(filePath);
    rmdir(modelsDir);
    rmdir(tmpDir);
  }
}

// A name is a setting: a flight mode or GVar that only has a name keeps it
TEST_F(FlightModesTest, NamedOnlyStaysAllocated)
{
  ASSERT_NE(flightModeAllocAt(2), nullptr);
  ASSERT_TRUE(nameSet(NAME_FLIGHT_MODE, 2, "Cruise"));
  ASSERT_NE(gvarAllocAt(0), nullptr);
  ASSERT_TRUE(nameSet(NAME_GVAR, 0, "Rate"));

  flightModesGVarsTrimTrailing();
  EXPECT_EQ(flightModesAllocated(), 3);
  EXPECT_FALSE(isFlightModeEmpty(2));
  EXPECT_EQ(gvarsAllocated(), 1);
  EXPECT_FALSE(isGVarEmpty(0));

  flightModeClear(2);
  EXPECT_FALSE(nameIsSet(NAME_FLIGHT_MODE, 2));
  EXPECT_EQ(flightModesAllocated(), 1);

  gvarClear(0);
  EXPECT_FALSE(nameIsSet(NAME_GVAR, 0));
  EXPECT_EQ(gvarsAllocated(), 0);
}
