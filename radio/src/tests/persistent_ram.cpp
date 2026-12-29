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
#include "storage/persistent_ram.h"
#include "tasks/mixer_task.h"
#include "customfn.h"
#include "expos.h"
#include "flightmodes.h"
#include "mixes.h"
#include "names.h"

// ---- Arena layout found in RAM after a reset ----

class ArenaRestoreTest : public testing::Test
{
 protected:
  static constexpr uint32_t SIZE = 1024;
  uint8_t buf[SIZE];
  Arena arena;

  void SetUp() override
  {
    memset(buf, 0, sizeof(buf));
    arena.attach(&modelArenaDesc, buf, SIZE, SIZE);
    uint16_t counts[MODEL_ARENA_NUM_SECTIONS] = {};
    counts[ARENA_MIXES] = 3;
    counts[ARENA_LOGICAL_SW] = 2;
    counts[ARENA_NAMES] = 6;
    arena.layout(counts);
  }
};

TEST_F(ArenaRestoreTest, KeepsConsistentLayout)
{
  uint32_t used = arena.usedBytes();
  EXPECT_TRUE(arena.restore(&modelArenaDesc, buf, SIZE));
  EXPECT_EQ(arena.sectionCount(ARENA_MIXES), 3);
  EXPECT_EQ(arena.sectionCount(ARENA_LOGICAL_SW), 2);
  EXPECT_EQ(arena.usedBytes(), used);
  EXPECT_EQ(arena.desc(), &modelArenaDesc);
}

TEST_F(ArenaRestoreTest, RejectsOtherBuffer)
{
  uint8_t other[SIZE];
  EXPECT_FALSE(arena.restore(&modelArenaDesc, other, SIZE));
  EXPECT_FALSE(arena.restore(&modelArenaDesc, buf, SIZE / 2));
}

TEST_F(ArenaRestoreTest, RejectsInconsistentLayout)
{
  // counts no longer match the offsets of the following sections
  uint16_t counts[MODEL_ARENA_NUM_SECTIONS];
  memcpy(counts, arena.counts(), sizeof(counts));
  Arena copy = arena;
  const_cast<uint16_t*>(copy.counts())[ARENA_MIXES] = 4;
  EXPECT_FALSE(copy.restore(&modelArenaDesc, buf, SIZE));

  // a used size beyond the buffer
  counts[ARENA_POINTS] = SIZE;
  arena.layout(counts);
  EXPECT_FALSE(arena.restore(&modelArenaDesc, buf, SIZE));
}

// ---- Header: complete, no change in progress ----

class PersistentRamTest : public EdgeTxTest {};

TEST_F(PersistentRamTest, ValidOnlyBetweenLoads)
{
  persistentRamValidate();
  EXPECT_TRUE(persistentRamHeaderValid());

  persistentRamInvalidate();
  EXPECT_FALSE(persistentRamHeaderValid());

  persistentRamValidate();
  EXPECT_TRUE(persistentRamHeaderValid());
}

TEST_F(PersistentRamTest, NotValidDuringArenaChange)
{
  persistentRamValidate();
  {
    MixerPause pause;
    EXPECT_FALSE(persistentRamHeaderValid());
    {
      MixerPause nested;
      EXPECT_FALSE(persistentRamHeaderValid());
    }
    EXPECT_FALSE(persistentRamHeaderValid());
  }
  EXPECT_TRUE(persistentRamHeaderValid());
}

TEST_F(PersistentRamTest, ModelLoadInvalidatesUntilDone)
{
  persistentRamValidate();
  preModelLoad();
  EXPECT_FALSE(persistentRamHeaderValid());
  postModelLoad(false);
  EXPECT_TRUE(persistentRamHeaderValid());
}

// ---- Data the mixer will use ----

TEST_F(PersistentRamTest, ConsistentAfterEdits)
{
  ASSERT_NE(lswAllocAt(39), nullptr);
  ASSERT_NE(lswAllocAt(0), nullptr);
  ASSERT_NE(customFnAllocAt(60), nullptr);
  ASSERT_NE(globalFnAllocAt(5), nullptr);
  ASSERT_NE(mixAllocAt(0), nullptr);
  ASSERT_TRUE(nameSet(NAME_INPUT, 2, "Thr"));
  EXPECT_TRUE(persistentRamDataConsistent());
}

TEST_F(PersistentRamTest, RejectsUnsortedNumbers)
{
  ASSERT_NE(lswAllocAt(3), nullptr);
  ASSERT_NE(lswAllocAt(7), nullptr);
  auto ls = reinterpret_cast<LogicalSwitchData*>(
      g_modelArena.sectionBase(ARENA_LOGICAL_SW));
  ls[1].number = 3;  // duplicate
  EXPECT_FALSE(persistentRamDataConsistent());
  ls[1].number = 2;  // out of order
  EXPECT_FALSE(persistentRamDataConsistent());
}

TEST_F(PersistentRamTest, RejectsNumberOutOfRange)
{
  ASSERT_NE(globalFnAllocAt(1), nullptr);
  auto fn = reinterpret_cast<CustomFunctionData*>(
      g_radioArena.sectionBase(RADIO_ARENA_CUSTOM_FN));
  fn[0].number = MAX_SPECIAL_FUNCTIONS;
  EXPECT_FALSE(persistentRamDataConsistent());
}

TEST_F(PersistentRamTest, FlightModesAndGVarsAsAllocated)
{
  // Only FM0: no GVar
  EXPECT_TRUE(persistentRamDataConsistent());
  ASSERT_NE(gvarValueAllocAt(2, 3), nullptr);  // 4 FMs x 3 GVars
  EXPECT_TRUE(persistentRamDataConsistent());

#if defined(GVARS)
  // Values that do not match FMs x GVars
  uint16_t counts[MODEL_ARENA_NUM_SECTIONS];
  for (int i = 0; i < MODEL_ARENA_NUM_SECTIONS; i++)
    counts[i] = g_modelArena.sectionCount(i);
  counts[ARENA_GVAR_VALUES]--;
  g_modelArena.layout(counts);
  EXPECT_FALSE(persistentRamDataConsistent());
#endif
}

TEST_F(PersistentRamTest, RejectsBrokenNames)
{
  ASSERT_TRUE(nameSet(NAME_INPUT, 0, "Ail"));
  uint8_t* store = NAMES_ARENA.sectionBase(NAMES_SECTION);
  store[NAMES_ARENA.sectionCount(NAMES_SECTION) - 1] = 'x';  // no terminator
  EXPECT_FALSE(persistentRamDataConsistent());
}

TEST_F(PersistentRamTest, RestoreRecomputesLineCounts)
{
  // Mix lines as found in RAM: in the arena, but the line counter (not kept)
  // still at its start-up value
  modelArenaInit();
  updateMixCount();  // empty model: no lines
  ASSERT_TRUE(g_modelArena.ensureSectionCapacity(ARENA_MIXES, 3));
  auto mixes = reinterpret_cast<MixData*>(g_modelArena.sectionBase(ARENA_MIXES));
  for (uint8_t i = 0; i < 3; i++) {
    MixData* mix = &mixes[i];
    mix->destCh = i;
    mix->srcRaw = SourceRef_(SOURCE_TYPE_STICK, i);
    mix->weight.setNumeric(100);
  }
  ASSERT_EQ(getMixCount(), 0);

  postModelRestore();
  EXPECT_EQ(getMixCount(), 3);
}
