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
#include "storage/yaml/yaml_tree_walker.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_datastructs.h"

#include <string>

class NamesTest : public EdgeTxTest
{
 protected:
  void SetUp() override
  {
    EdgeTxTest::SetUp();
    namesReset();
  }

  static uint16_t storeBytes()
  {
    return g_modelArena.sectionCount(ARENA_NAMES);
  }
};

TEST_F(NamesTest, UnnamedObjectsCostNothing)
{
  EXPECT_STREQ(nameGet(NAME_INPUT, 3), "");
  EXPECT_FALSE(nameIsSet(NAME_INPUT, 3));
  EXPECT_EQ(storeBytes(), 0);
}

TEST_F(NamesTest, SetGetReplace)
{
  EXPECT_TRUE(nameSet(NAME_INPUT, 3, "Ail"));
  EXPECT_TRUE(nameSet(NAME_INPUT, 0, "Ele"));
  EXPECT_STREQ(nameGet(NAME_INPUT, 3), "Ail");
  EXPECT_STREQ(nameGet(NAME_INPUT, 0), "Ele");
  EXPECT_EQ(storeBytes(), 2 * (3 + 3));

  // Longer, then shorter: the entry grows and shrinks in place
  EXPECT_TRUE(nameSet(NAME_INPUT, 0, "Elevator"));
  EXPECT_STREQ(nameGet(NAME_INPUT, 0), "Elevator");
  EXPECT_STREQ(nameGet(NAME_INPUT, 3), "Ail");
  EXPECT_TRUE(nameSet(NAME_INPUT, 0, "E"));
  EXPECT_STREQ(nameGet(NAME_INPUT, 0), "E");
  EXPECT_STREQ(nameGet(NAME_INPUT, 3), "Ail");
  EXPECT_EQ(storeBytes(), (3 + 1) + (3 + 3));
  EXPECT_TRUE(namesConsistent());
}

TEST_F(NamesTest, EmptyOrBlankRemoves)
{
  EXPECT_TRUE(nameSet(NAME_INPUT, 1, "Ail"));
  EXPECT_TRUE(nameSet(NAME_INPUT, 1, "   "));
  EXPECT_FALSE(nameIsSet(NAME_INPUT, 1));
  EXPECT_TRUE(nameSet(NAME_INPUT, 1, ""));
  EXPECT_TRUE(nameSet(NAME_INPUT, 1, nullptr));
  EXPECT_EQ(storeBytes(), 0);
}

TEST_F(NamesTest, TrailingSpacesAndLengthLimits)
{
  EXPECT_TRUE(nameSet(NAME_INPUT, 1, "Thr   "));
  EXPECT_STREQ(nameGet(NAME_INPUT, 1), "Thr");

  // Limit given by the editor
  EXPECT_TRUE(nameSet(NAME_INPUT, 1, "Throttle", 4));
  EXPECT_STREQ(nameGet(NAME_INPUT, 1), "Thro");

  // Limit of the store
  char longName[NAME_MAX_LEN + 10];
  memset(longName, 'x', sizeof(longName) - 1);
  longName[sizeof(longName) - 1] = '\0';
  EXPECT_TRUE(nameSet(NAME_INPUT, 1, longName));
  EXPECT_EQ(strlen(nameGet(NAME_INPUT, 1)), (size_t)NAME_MAX_LEN);
}

TEST_F(NamesTest, SetFromOwnStore)
{
  // The source may move while the store changes
  EXPECT_TRUE(nameSet(NAME_INPUT, 5, "Rud"));
  EXPECT_TRUE(nameSet(NAME_INPUT, 2, nameGet(NAME_INPUT, 5)));
  EXPECT_STREQ(nameGet(NAME_INPUT, 2), "Rud");
  EXPECT_STREQ(nameGet(NAME_INPUT, 5), "Rud");
}

TEST_F(NamesTest, InsertRemoveSwapFollowObjects)
{
  nameSet(NAME_INPUT, 0, "A");
  nameSet(NAME_INPUT, 2, "C");
  nameSet(NAME_INPUT, 3, "D");

  // Object inserted at 2: C and D move up
  namesInsert(NAME_INPUT, 2);
  EXPECT_STREQ(nameGet(NAME_INPUT, 0), "A");
  EXPECT_STREQ(nameGet(NAME_INPUT, 2), "");
  EXPECT_STREQ(nameGet(NAME_INPUT, 3), "C");
  EXPECT_STREQ(nameGet(NAME_INPUT, 4), "D");

  // Object 3 deleted: its name goes, D moves down
  namesRemove(NAME_INPUT, 3);
  EXPECT_STREQ(nameGet(NAME_INPUT, 3), "D");
  EXPECT_FALSE(nameIsSet(NAME_INPUT, 4));

  // Swap with an unnamed object, then with a named one
  namesSwap(NAME_INPUT, 3, 1);
  EXPECT_STREQ(nameGet(NAME_INPUT, 1), "D");
  EXPECT_FALSE(nameIsSet(NAME_INPUT, 3));
  namesSwap(NAME_INPUT, 0, 1);
  EXPECT_STREQ(nameGet(NAME_INPUT, 0), "D");
  EXPECT_STREQ(nameGet(NAME_INPUT, 1), "A");
  EXPECT_TRUE(namesConsistent());
}

TEST_F(NamesTest, ClearKind)
{
  nameSet(NAME_INPUT, 0, "A");
  nameSet(NAME_INPUT, 7, "B");
  namesClearKind(NAME_INPUT);
  EXPECT_EQ(storeBytes(), 0);
}

TEST_F(NamesTest, FullArenaKeepsOldName)
{
  EXPECT_TRUE(nameSet(NAME_INPUT, 2, "Ele"));

  // Use up all free space with curve points
  uint16_t points = g_modelArena.sectionCount(ARENA_POINTS);
  ASSERT_TRUE(g_modelArena.ensureSectionCapacity(
      ARENA_POINTS, points + g_modelArena.freeBytes()));
  ASSERT_EQ(g_modelArena.freeBytes(), (uint32_t)0);

  EXPECT_FALSE(nameSet(NAME_INPUT, 2, "Elevator"));
  EXPECT_STREQ(nameGet(NAME_INPUT, 2), "Ele");
  EXPECT_FALSE(nameSet(NAME_INPUT, 3, "Thr"));
  EXPECT_TRUE(nameSet(NAME_INPUT, 2, "E"));  // shorter: no space needed
  EXPECT_TRUE(nameSet(NAME_INPUT, 2, ""));   // removing never needs space

  g_modelArena.trimSectionTo(ARENA_POINTS, points);
  EXPECT_TRUE(nameSet(NAME_INPUT, 3, "Thr"));
}

TEST_F(NamesTest, NamesDoNotMoveOtherSections)
{
  ASSERT_TRUE(g_modelArena.ensureSectionCapacity(ARENA_MIXES, 2));
  uint32_t mixesOffset = g_modelArena.sectionOffset(ARENA_MIXES);
  uint32_t lsOffset = g_modelArena.sectionOffset(ARENA_LOGICAL_SW);
  nameSet(NAME_INPUT, 1, "Ail");
  EXPECT_EQ(g_modelArena.sectionOffset(ARENA_MIXES), mixesOffset);
  EXPECT_EQ(g_modelArena.sectionOffset(ARENA_LOGICAL_SW), lsOffset);
}

TEST_F(NamesTest, ConsistencyCheck)
{
  nameSet(NAME_INPUT, 1, "Ail");
  nameSet(NAME_INPUT, 4, "Thr");
  ASSERT_TRUE(namesConsistent());

  uint8_t* store = g_modelArena.sectionBase(ARENA_NAMES);

  store[1 + 6] = 1;  // second entry: same index as the first
  EXPECT_FALSE(namesConsistent());
  store[1 + 6] = 4;

  store[0] = NAME_KIND_COUNT;  // unknown kind
  EXPECT_FALSE(namesConsistent());
  store[0] = NAME_INPUT;

  store[storeBytes() - 1] = 'x';  // last entry not terminated
  EXPECT_FALSE(namesConsistent());
  store[storeBytes() - 1] = '\0';

  EXPECT_TRUE(namesConsistent());
}

// ---- YAML: same format as when names were in ModelData ----

static std::string writeModelYaml()
{
  std::string result;
  auto writer = [](void* opaque, const char* str, size_t len) -> bool {
    reinterpret_cast<std::string*>(opaque)->append(str, len);
    return true;
  };
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
  tree.generate(writer, &result);
  return result;
}

static void readModelYaml(const std::string& yaml)
{
  memclear(&g_model, sizeof(g_model));
  modelArenaInit();
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  yp.parse(yaml.c_str(), yaml.size());
}

TEST_F(NamesTest, InputNamesYaml)
{
  readModelYaml(
      "inputNames:\n"
      "   1:\n"
      "      val: \"Ail\"\n"
      "   10:\n"
      "      val: \"Throttle\"\n");
  EXPECT_STREQ(nameGet(NAME_INPUT, 1), "Ail");
  EXPECT_STREQ(nameGet(NAME_INPUT, 10), "Throttle");  // longer than before
  EXPECT_FALSE(nameIsSet(NAME_INPUT, 0));

  std::string yaml = writeModelYaml();
  EXPECT_NE(yaml.find("inputNames: \r\n"
                      "   1:\r\n"
                      "      val: \"Ail\"\r\n"
                      "   10:\r\n"
                      "      val: \"Throttle\"\r\n"),
            std::string::npos)
      << yaml;

  readModelYaml(yaml);
  EXPECT_STREQ(nameGet(NAME_INPUT, 1), "Ail");
  EXPECT_STREQ(nameGet(NAME_INPUT, 10), "Throttle");
  EXPECT_TRUE(namesConsistent());
}
