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

#include <storage/yaml/yaml_node.h>
#include <storage/yaml/yaml_datastructs.h>
#include <storage/yaml/yaml_parser.h>
#include <storage/yaml/yaml_tree_walker.h>

struct TestStruct {
  uint8_t foo;
  uint8_t bar;

  TestStruct() : foo(0), bar(0) {}
};

static const struct YamlNode struct_TestStruct[] = {
  YAML_UNSIGNED( "foo", 8 ),
  YAML_UNSIGNED( "bar", 8 ),
  YAML_END
};

static const struct YamlNode struct_test[] = {
  YAML_STRUCT("testStruct", sizeof(TestStruct) * 8, struct_TestStruct, NULL),
  YAML_END
};

static const struct YamlNode _root_node = YAML_ROOT( struct_test );
    
TEST(Yaml, SkipBlankLines)
{
  TestStruct t;

  YamlTreeWalker tree;
  tree.reset(&_root_node, (uint8_t*)&t);

  const char chunk_1[] = "testStruct:\n  foo: 12\n";
  const char chunk_2[] = "\n  bar: 34\n\n  fo";
  const char chunk_3[] = "o: 45";
  
  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  EXPECT_EQ(YamlParser::CONTINUE_PARSING, yp.parse(chunk_1, sizeof(chunk_1) - 1));
  EXPECT_EQ(12, t.foo);
  
  EXPECT_EQ(YamlParser::CONTINUE_PARSING, yp.parse(chunk_2, sizeof(chunk_2) - 1));
  EXPECT_EQ(34, t.bar);

  yp.set_eof();
  EXPECT_EQ(YamlParser::CONTINUE_PARSING, yp.parse(chunk_3, sizeof(chunk_3) - 1));
  EXPECT_EQ(45, t.foo);
}

PACK(struct FlagStruct {
  uint8_t flag:1;
  uint8_t other:1;
  uint8_t small:3;
  uint8_t spare:3;
});

static const struct YamlNode struct_FlagStruct[] = {
  YAML_UNSIGNED( "flag", 1 ),
  YAML_UNSIGNED( "other", 1 ),
  YAML_UNSIGNED( "small", 3 ),
  YAML_PADDING( 3 ),
  YAML_END
};

static const struct YamlNode struct_flags[] = {
  YAML_STRUCT("flags", sizeof(FlagStruct) * 8, struct_FlagStruct, NULL),
  YAML_END
};

static const struct YamlNode _flags_root_node = YAML_ROOT( struct_flags );

static void parseFlags(FlagStruct& f, const char* yaml)
{
  memset(&f, 0, sizeof(f));

  YamlTreeWalker tree;
  tree.reset(&_flags_root_node, (uint8_t*)&f);

  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  yp.set_eof();
  EXPECT_EQ(YamlParser::CONTINUE_PARSING, yp.parse(yaml, strlen(yaml)));
}

// Unsigned fields that used to be signed (e.g. the RadioData *Disabled
// flags) may have been saved as negative values by older firmware.
TEST(Yaml, UnsignedReadsLegacyNegativeValues)
{
  FlagStruct f;

  parseFlags(f, "flags:\n  flag: -1\n  other: 0\n  small: -1\n");
  EXPECT_EQ(1, f.flag);
  EXPECT_EQ(0, f.other);
  EXPECT_EQ(7, f.small);

  parseFlags(f, "flags:\n  flag: 1\n  other: 1\n  small: 5\n");
  EXPECT_EQ(1, f.flag);
  EXPECT_EQ(1, f.other);
  EXPECT_EQ(5, f.small);

  parseFlags(f, "flags:\n  flag: 0\n  other: -1\n  small: 0\n");
  EXPECT_EQ(0, f.flag);
  EXPECT_EQ(1, f.other);
  EXPECT_EQ(0, f.small);
}

// "OFF" is never on. It must not become "no switch": a mix or a function
// without a switch is always active.
TEST(Yaml, SwitchOffIsNotNone)
{
  const struct { const char* name; SwitchRef ref; } cases[] = {
    {"OFF", SwitchRef_(SWITCH_TYPE_STATE, STATE_ON, SWITCH_FLAG_INVERTED)},
    {"!ON", SwitchRef_(SWITCH_TYPE_STATE, STATE_ON, SWITCH_FLAG_INVERTED)},
    {"!OFF", SwitchRef_(SWITCH_TYPE_STATE, STATE_ON)},
    {"ON", SwitchRef_(SWITCH_TYPE_STATE, STATE_ON)},
    {"NONE", SwitchRef_(SWITCH_TYPE_NONE, 0)},
  };

  for (const auto& c : cases) {
    SCOPED_TRACE(c.name);
    MODEL_RESET();

    std::string yaml = "timers: \r\n   0: \r\n      swtch: \"" +
                       std::string(c.name) + "\"\r\n";
    YamlTreeWalker tree;
    tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
    YamlParser yp;
    yp.init(YamlTreeWalker::get_parser_calls(), &tree);
    yp.parse(yaml.c_str(), yaml.size());

    EXPECT_EQ(c.ref.type, g_model.timers[0].swtch.type);
    EXPECT_EQ(c.ref.flags, g_model.timers[0].swtch.flags);
  }
}
