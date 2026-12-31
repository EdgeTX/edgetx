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

#include "yaml_helpers.h"

#include "mixes.h"

#if defined(COLORLCD)
#include "gui/colorlcd/menus.h"
void copyExpo(uint8_t source, uint8_t dest, uint8_t input);
#else
extern int8_t s_currCh;
void copyExpo(uint8_t idx);
bool swapExpos(uint8_t& idx, uint8_t up);
#endif

#if defined(LUA)
::testing::AssertionResult __luaExecStr(const char* str);
#define luaExecStr(test) EXPECT_TRUE(__luaExecStr(test))
#endif

template <size_t LEN>
static std::string str(const char (&name)[LEN])
{
  return std::string(name, strnlen(name, LEN));
}

// Names with the full length, "a", "b" and so on in the first character
template <size_t N, size_t LEN>
static void fillNames(char (&names)[N][LEN], size_t count = N)
{
  for (size_t i = 0; i < count; i += 1) {
    memset(names[i], '0' + LEN, LEN);
    names[i][0] = 'a' + i % 26;
  }
}

class NamesTest : public EdgeTxTest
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

  // Lines of channel 1 or input 1, one letter per line
  static void addMixes(const char* names)
  {
    for (uint8_t i = 0; names[i]; i += 1) {
      insertMix(i, 0);
      g_model.mixData[i].srcRaw = MIXSRC_FIRST_STICK;
      g_model.mixData[i].weight = names[i];
      g_model.mixNames[i][0] = names[i];
    }
  }

  static void addExpos(const char* names)
  {
    for (uint8_t i = 0; names[i]; i += 1) {
      ExpoData* expo = expoAddress(i);
      expo->mode = 3;
      expo->srcRaw = MIXSRC_FIRST_STICK;
      expo->weight = names[i];
      g_model.expoNames[i][0] = names[i];
    }
  }

  // '-' is a line without a name, the letters are also the weights
  static void checkMixes(const std::string& expected)
  {
    std::string names;
    for (uint8_t i = 0; i < expected.size(); i += 1) {
      char name = g_model.mixNames[i][0];
      names += name ? name : '-';
      if (name) {
        EXPECT_EQ(name, g_model.mixData[i].weight);
      }
    }
    EXPECT_EQ(expected, names);
    EXPECT_TRUE(isMixEmpty(expected.size()));
  }

  static void checkExpos(const std::string& expected)
  {
    std::string names;
    for (uint8_t i = 0; i < expected.size(); i += 1) {
      char name = g_model.expoNames[i][0];
      names += name ? name : '-';
      if (name) {
        EXPECT_EQ(name, g_model.expoData[i].weight);
      }
    }
    EXPECT_EQ(expected, names);
    EXPECT_EQ(0, g_model.expoNames[expected.size()][0]);
  }
};

TEST_F(NamesTest, ModelYaml)
{
  // All elements have only a name
  static ModelData model;
  memclear(&model, sizeof(model));
  fillNames(model.timerNames);
  fillNames(model.mixNames);
  fillNames(model.limitNames);
  fillNames(model.expoNames);
  fillNames(model.curveNames);
  fillNames(model.flightModeNames);
  fillNames(model.gvarNames);
#if defined(FUNCTION_SWITCHES)
  fillNames(model.customSwitchNames);
#endif
  auto yaml = writeYaml(get_modeldata_nodes(), &model);

  static ModelData copy;
  memclear(&copy, sizeof(copy));
  readYaml(get_modeldata_nodes(), &copy, yaml);
  EXPECT_EQ(0, memcmp(&model, &copy, sizeof(model)));
  EXPECT_TRUE(is_memclear(&g_model, sizeof(g_model)));
}

TEST_F(NamesTest, HeaderYaml)
{
  static ModelData model;
  static ModelData copy;

  // The header is written if only one of them is set
  auto check = [](char* field, size_t len) {
    memset(field, 'x', len);
    memclear(&copy, sizeof(copy));
    readYaml(get_modeldata_nodes(), &copy,
             writeYaml(get_modeldata_nodes(), &model));
    EXPECT_EQ(0, memcmp(&model, &copy, sizeof(model)));
    memclear(field, len);
  };

  memclear(&model, sizeof(model));
  check(model.name, LEN_MODEL_NAME);
#if LEN_BITMAP_NAME > 0
  check(model.bitmap, LEN_BITMAP_NAME);
#endif
#if defined(STORAGE_MODELSLIST)
  check(model.labels, LABELS_LENGTH);
#endif
  EXPECT_TRUE(is_memclear(&g_model, sizeof(g_model)));
}

TEST_F(NamesTest, RadioYaml)
{
  static RadioData radio;
  memclear(&radio, sizeof(radio));
  fillNames(radio.switchNames, switchGetMaxAllSwitches());
  auto yaml = writeYaml(get_radiodata_nodes(), &radio);

  static RadioData copy;
  memclear(&copy, sizeof(copy));
  readYaml(get_radiodata_nodes(), &copy, yaml);
  EXPECT_EQ(0, memcmp(radio.switchNames, copy.switchNames,
                      sizeof(radio.switchNames)));
  EXPECT_TRUE(is_memclear(g_eeGeneral.switchNames,
                          sizeof(g_eeGeneral.switchNames)));
}

TEST_F(NamesTest, ModelYamlValues)
{
  readYaml(get_modeldata_nodes(), &g_model,
           "timers: \n"
           "   1:\n"
           "      start: 60\n"
           "      name: \"Ti\"\n"
           "mixData: \n"
           " -\n"
           "   weight: 50\n"
           "   destCh: 0\n"
           "   name: \"Mix1\"\n"
           " -\n"
           "   weight: 60\n"
           "   destCh: 1\n"
           "   name: \"\"\n"
           " -\n"
           "   weight: 70\n"
           "   destCh: 2\n"
           "   name: \"MixTooLong\"\n"
           "limitData: \n"
           "   31:\n"
           "      name: \"Out\"\n"
           "expoData: \n"
           " -\n"
           "   mode: 3\n"
           "   weight: 80\n"
           "   name: \"Exp1\"\n"
           "curves: \n"
           "   2:\n"
           "      smooth: 1\n"
           "      name: \"Cu\"\n"
           "flightModeData: \n"
           "   1:\n"
           "      name: \"FM\"\n"
           "      fadeIn: 5\n"
           "gvars: \n"
           "   3:\n"
           "      name: \"GV\"\n"
           "      prec: 1\n");

  EXPECT_EQ("Ti", str(g_model.timerNames[1]));
  EXPECT_EQ(60u, g_model.timers[1].start);
  EXPECT_EQ("Mix1", str(g_model.mixNames[0]));
  EXPECT_EQ("", str(g_model.mixNames[1]));
  EXPECT_EQ("MixToo", str(g_model.mixNames[2]));
  EXPECT_EQ(70, g_model.mixData[2].weight);
  EXPECT_EQ("Out", str(g_model.limitNames[31]).substr(0, 3));
  EXPECT_EQ("Exp1", str(g_model.expoNames[0]));
  EXPECT_EQ("Cu", str(g_model.curveNames[2]));
  EXPECT_EQ(1, g_model.curves[2].smooth);
  EXPECT_EQ("FM", str(g_model.flightModeNames[1]));
  EXPECT_EQ(5, g_model.flightModeData[1].fadeIn);
  EXPECT_EQ("GV", str(g_model.gvarNames[3]));
  EXPECT_EQ(1, g_model.gvars[3].prec);
}

#if defined(FUNCTION_SWITCHES)
TEST_F(NamesTest, OldNamesOfCustomSwitches)
{
  static ModelData model;
  memclear(&model, sizeof(model));
  readYaml(get_modeldata_nodes(), &model,
           "switchNames: \n"
           "   0:\n"
           "      val: \"AB\"\n"
           "   3:\n"
           "      val: \"CDE\"\n");
  EXPECT_EQ("AB", str(model.customSwitchNames[0]));
  EXPECT_EQ("CDE", str(model.customSwitchNames[3]));
  EXPECT_TRUE(is_memclear(&g_model, sizeof(g_model)));
}
#endif

TEST_F(NamesTest, MixLines)
{
  addMixes("ABC");
  checkMixes("ABC");

  insertMix(1, 0);
  checkMixes("A-BC");
  deleteMix(0);
  checkMixes("-BC");
  copyMix(2, 0, 0);
  checkMixes("C-BC");
  copyMix(0, 4, 0);
  checkMixes("C-BCC");
  EXPECT_EQ(3, moveMix(2, false));
  checkMixes("C-CBC");
  EXPECT_EQ(2, moveMix(3, true));
  checkMixes("C-BCC");
}

TEST_F(NamesTest, SortedMixLines)
{
  addMixes("ABCD");
  g_model.mixData[0].destCh = 3;
  g_model.mixData[1].destCh = 1;
  g_model.mixData[2].destCh = 2;
  g_model.mixData[3].destCh = 1;
  postModelLoad(false);
  checkMixes("BDCA");
}

TEST_F(NamesTest, InputLines)
{
  addExpos("ABC");
  checkExpos("ABC");

#if defined(COLORLCD)
  insertExpo(1, 0);
  checkExpos("A-BC");
  deleteExpo(0);
  checkExpos("-BC");
  copyExpo(2, 0, 0);
  checkExpos("C-BC");
#else
  s_currCh = 1;
  insertExpo(1);
  checkExpos("A-BC");
  deleteExpo(0);
  checkExpos("-BC");
  copyExpo(1);
  checkExpos("-BBC");
  uint8_t idx = 2;
  EXPECT_TRUE(swapExpos(idx, false));
  EXPECT_EQ(3, idx);
  checkExpos("-BCB");
#endif
}

TEST_F(NamesTest, Curves)
{
  EXPECT_FALSE(isCurveUsed(2));
  g_model.curveNames[2][0] = 'A';
  EXPECT_TRUE(isCurveUsed(2));
  curveClear(2);
  EXPECT_EQ("", str(g_model.curveNames[2]));
  EXPECT_FALSE(isCurveUsed(2));
}

#if defined(LUA)
TEST_F(NamesTest, LuaLines)
{
  luaExecStr("model.insertMix(0, 0, {name='B', weight=66})");
  luaExecStr("model.insertMix(0, 0, {name='A', weight=65})");
  luaExecStr("model.insertMix(0, 2, {name='C', weight=67})");
  checkMixes("ABC");
  luaExecStr(
      "if model.getMix(0, 2).name ~= 'C' then error('getMix()') end");
  luaExecStr("model.deleteMix(0, 1)");
  checkMixes("AC");
  luaExecStr("model.deleteMixes()");
  checkMixes("");

  luaExecStr("model.insertInput(0, 0, {name='B', weight=66})");
  luaExecStr("model.insertInput(0, 0, {name='A', weight=65})");
  luaExecStr("model.insertInput(0, 2, {name='C', weight=67})");
  checkExpos("ABC");
  luaExecStr(
      "if model.getInput(0, 2).name ~= 'C' then error('getInput()') end");
  luaExecStr("model.deleteInput(0, 1)");
  checkExpos("AC");
  luaExecStr("model.deleteInputs()");
  checkExpos("");
}

TEST_F(NamesTest, LuaOutputs)
{
  luaExecStr("model.setOutput(4, {name='Out', offset=10})");
  EXPECT_EQ("Out", str(g_model.limitNames[4]));
  luaExecStr(
      "if model.getOutput(4).name ~= 'Out' then error('getOutput()') end");
  luaExecStr("model.setOutput(4, {offset=20})");
  EXPECT_EQ("", str(g_model.limitNames[4]));
}

TEST_F(NamesTest, LuaCurves)
{
  loadCurves();
  luaExecStr(
      "if model.setCurve(1, {name='Old', y={0, 1, 2, 3, 4}}) ~= 0 then "
      "error('setCurve()') end");
  EXPECT_EQ("Old", str(g_model.curveNames[1]));

  // The curve and its name stay after an error
  luaExecStr(
      "if model.setCurve(1, {name='New', y={0}}) ~= 1 then "
      "error('setCurve()') end");
  EXPECT_EQ("Old", str(g_model.curveNames[1]));
  luaExecStr(
      "if model.getCurve(1).name ~= 'Old' then error('getCurve()') end");
}

TEST_F(NamesTest, LuaFlightModes)
{
  luaExecStr("model.setFlightMode(2, {name='Fast', fadeIn=3})");
  EXPECT_EQ("Fast", str(g_model.flightModeNames[2]));
  luaExecStr(
      "if model.getFlightMode(2).name ~= 'Fast' then "
      "error('getFlightMode()') end");
  luaExecStr("model.deleteFlightModes()");
  EXPECT_EQ("", str(g_model.flightModeNames[2]));
}
#endif
