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
#include "names.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_tree_walker.h"

#include <algorithm>
#include <string>

// Models of a split radio, in a build with and without the split layout

class SplitProfileTest : public EdgeTxTest {};

static const char splitModel[] =
    "mixData: \n"
    " -\n"
    "   destCh: 0\n"
    "   srcRaw: Rud\n"
    "   weight: 50\n"
    "   swtch: \"UI_LINK\"\n"
    " -\n"
    "   destCh: 1\n"
    "   srcRaw: Ele\n"
    "   weight: 60\n"
    "   swtch: \"!UI_LINK\"\n"
    " -\n"
    "   destCh: 2\n"
    "   srcRaw: GR4\n"
    "   weight: 70\n"
    "customFn: \n"
    "   0:\n"
    "      swtch: \"ON\"\n"
    "      func: PUSH_CUST_SWITCH\n"
    "      def: \"3,10,1\"\n"
    "splitExt: \n"
    "   scripts: \n"
    "      1:\n"
    "         outputs: \n"
    "            2:\n"
    "               value: -1024\n"
    "               mode: FALLBACK_VALUE\n"
    "radioGFDisabled: ON\n";

static void loadModelStr(const char* str)
{
  // As the reader of model files does
  memclear(&g_model, sizeof(g_model));

  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);

  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  EXPECT_EQ(YamlParser::CONTINUE_PARSING, yp.parse(str, strlen(str)));
}

TEST_F(SplitProfileTest, load)
{
  loadModelStr(splitModel);

  EXPECT_EQ(50, g_model.mixData[0].weight);
  EXPECT_EQ(60, g_model.mixData[1].weight);
  EXPECT_EQ(70, g_model.mixData[2].weight);
  // The field after splitExt is read, even if splitExt is unknown
  EXPECT_EQ(OVERRIDE_ON, g_model.radioGFDisabled);

#if defined(DATA_SPLIT)
  EXPECT_EQ(SWSRC_UI_LINK, g_model.mixData[0].swtch);
  EXPECT_EQ(-SWSRC_UI_LINK, g_model.mixData[1].swtch);
  EXPECT_EQ(MIXSRC_FIRST_CUSTOMSWITCH_GROUP + 3, g_model.mixData[2].srcRaw);

  auto cfn = &g_model.customFn[0];
  EXPECT_EQ(FUNC_PUSH_CUST_SWITCH, CFN_FUNC(cfn));
  EXPECT_EQ(3, CFN_CS_INDEX(cfn));
  EXPECT_EQ(10, CFN_PARAM(cfn));
  EXPECT_TRUE(CFN_ACTIVE(cfn));

  auto& script = g_model.splitExt.scripts[1];
  EXPECT_EQ(LUA_FALLBACK_VALUE, script.outputs[2].mode);
  EXPECT_EQ(-1024, script.outputs[2].value);
  EXPECT_EQ(LUA_FALLBACK_HOLD, script.outputs[1].mode);
#else
  EXPECT_EQ(SWSRC_NONE, g_model.mixData[0].swtch);
  EXPECT_EQ(SWSRC_NONE, g_model.mixData[1].swtch);
#endif
}

#if defined(DATA_SPLIT)
static bool appendStr(void* opaque, const char* str, size_t len)
{
  static_cast<std::string*>(opaque)->append(str, len);
  return true;
}

static std::string saveModelStr()
{
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);

  std::string str;
  EXPECT_TRUE(tree.generate(appendStr, &str));
  return str;
}

TEST_F(SplitProfileTest, saveAndLoad)
{
  loadModelStr(splitModel);
  auto saved = saveModelStr();
  EXPECT_NE(std::string::npos, saved.find("swtch: \"UI_LINK\""));
  EXPECT_NE(std::string::npos, saved.find("swtch: \"!UI_LINK\""));
  EXPECT_NE(std::string::npos, saved.find("srcRaw: \"GR4\"\r\n"));
  EXPECT_NE(std::string::npos, saved.find("splitExt:"));
  EXPECT_NE(std::string::npos, saved.find("func: PUSH_CUST_SWITCH\r\n"));
  EXPECT_NE(std::string::npos, saved.find("def: \"3,10,1\"\r\n"));

  loadModelStr(saved.c_str());
  EXPECT_EQ(LUA_FALLBACK_VALUE, g_model.splitExt.scripts[1].outputs[2].mode);
  EXPECT_EQ(saved, saveModelStr());
}

TEST_F(SplitProfileTest, defaultsAreNotSaved)
{
  auto saved = saveModelStr();
  EXPECT_EQ(std::string::npos, saved.find("splitExt"));
#if !defined(FUNCTION_SWITCHES)
  // no empty entries for function switches that the board does not have
  EXPECT_EQ(std::string::npos, saved.find("customSwitches"));
#endif
}

#if !defined(FUNCTION_SWITCHES)
// Of a model from another board: the fields after them are read
TEST_F(SplitProfileTest, namesOfMissingFunctionSwitches)
{
  loadModelStr(
      "switchNames: \n"
      "   0:\n"
      "      val: \"Old\"\n"
      "customSwitches: \n"
      "   sw1:\n"
      "      name: \"One\"\n"
      "      type: 2POS\n"
      "usbJoystickExtMode: 1\n");
  EXPECT_EQ(1, g_model.usbJoystickExtMode);
  for (int i = 0; i < DATA_FUNCTION_SWITCHES; i++) {
    EXPECT_FALSE(nameIsSet(NAME_FUNC_SWITCH, i)) << i;
    EXPECT_EQ(0, g_model.customSwitches[i].type) << i;
  }

  auto saved = saveModelStr();
  EXPECT_EQ(std::string::npos, saved.find("witchNames"));
  EXPECT_EQ(std::string::npos, saved.find("customSwitches"));
  EXPECT_NE(std::string::npos, saved.find("usbJoystickExtMode: 1"));
}

TEST_F(SplitProfileTest, missingFunctionSwitches)
{
  for (int i = MIXSRC_FIRST_CUSTOMSWITCH_GROUP;
       i <= MIXSRC_LAST_CUSTOMSWITCH_GROUP; i++) {
    bool valid = true;
    EXPECT_EQ(0, getValue(i, &valid));
    EXPECT_FALSE(valid);
  }
  EXPECT_STREQ(CHAR_SWITCH "GR4",
               getSourceString(MIXSRC_FIRST_CUSTOMSWITCH_GROUP + 3));
}
#endif

TEST_F(SplitProfileTest, functionListIsComplete)
{
  int count = FUNC_MAX;
#if !defined(KEYS_LOCK_KEY1) || !defined(KEYS_LOCK_KEY2)
  count -= 1;  // FUNC_DISABLE_KEYS is not in the list
#endif
  for (int f = 0; f < FUNC_MAX; f++) {
    if (count < FUNC_MAX && f == FUNC_DISABLE_KEYS) continue;
    auto end = cfn_sorted + count;
    EXPECT_NE(end, std::find(cfn_sorted, end, f)) << f;
  }
}

TEST_F(SplitProfileTest, uiLinkIsOnWithoutSplit)
{
  EXPECT_TRUE(getSwitch(SWSRC_UI_LINK));
  EXPECT_FALSE(getSwitch(-SWSRC_UI_LINK));
  EXPECT_STREQ("UI", getSwitchPositionName(SWSRC_UI_LINK));
}
#endif
