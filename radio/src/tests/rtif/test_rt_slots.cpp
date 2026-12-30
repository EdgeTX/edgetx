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

// Start from the flash slots

#include "store_test.h"

struct RtSlots : StoreTest {
  // Images that differ in the weight of a mix
  Bytes image(uint8_t target, int weight)
  {
    RtProcess settings("basic", RtProcess::BUILD);
    settings.set(FIELD_MIX_WEIGHT, 3, weight);
    settings.set(FIELD_BATTERY_WARNING, 0, weight);
    for (uint8_t i : {0, 1})
      settings.calls.push_back(
          {TestCall::MODULE_TYPE, i, 0, TEST_CROSSFIRE, {}});
    const auto images = settings.readImages();
    return target == TARGET_MODEL ? images.model : images.radio;
  }

  Bytes models[2] = {image(TARGET_MODEL, 40), image(TARGET_MODEL, 50)};
  Bytes radio = image(TARGET_RADIO, 60);

  // Model A is older than B
  void setSlots()
  {
    setSlot(TARGET_MODEL, 0, models[0], {4, MODEL_A});
    setSlot(TARGET_MODEL, 1, models[1], {5, MODEL_B});
    setSlot(TARGET_RADIO, 0, radio, {});
  }

  void expectModel(uint32_t modelId)
  {
    losePower();
    expectColdPath();
    EXPECT_EQ(model(), modelId);
    EXPECT_EQ(l->ui.summary.flags,
              SUMMARY_FLASH_RADIO |
                  (modelId ? SUMMARY_FLASH_MODEL : SUMMARY_NO_MODEL));
    l->line.run(200);
    EXPECT_EQ(l->ui.timers.flashLoaded, modelId ? 1 : 0);
    if (modelId) {
      EXPECT_EQ(l->readImages().model, models[modelId == MODEL_B]);
    }
    EXPECT_EQ(l->readImages().radio, radio);
    EXPECT_EQ(l->untilRf(true), modelId != 0);
  }
};

TEST_F(RtSlots, NewestOne)
{
  setSlots();
  expectModel(MODEL_B);
  setSlot(TARGET_MODEL, 0, models[0], {6, MODEL_A});
  expectModel(MODEL_A);
  // The number has started again at 0
  setSlot(TARGET_MODEL, 0, models[0], {0xFFFFFFFF, MODEL_A});
  setSlot(TARGET_MODEL, 1, models[1], {0, MODEL_B});
  expectModel(MODEL_B);
}

TEST_F(RtSlots, DamagedOne)
{
  setSlots();
  const size_t s = slotAddress(TARGET_MODEL, 1);
  const Bytes good = flash();
  for (int offset : {0, SLOT_BUILD_ID + 7, SLOT_MODEL_ID, SLOT_SEQ, SLOT_LEN,
                     SLOT_LEN + 3, SLOT_CRC, SLOT_IMAGE,
                     SLOT_IMAGE + STEP_MODEL_SIZE - 1}) {
    SCOPED_TRACE(offset);
    Bytes f = good;
    f[s + offset] ^= 1;
    RtMemory::write(memory.flashPath, f);
    expectModel(MODEL_A);
    f[offset] ^= 1;
    RtMemory::write(memory.flashPath, f);
    expectModel(0);
  }
}

// The CRC is right, only the length is wrong
TEST_F(RtSlots, OtherLength)
{
  setSlots();
  Bytes f = flash();
  const size_t s = slotAddress(TARGET_MODEL, 1);
  setWord(f, s + SLOT_LEN, STEP_MODEL_SIZE - 4);
  correctSlotCrc(f, s, STEP_MODEL_SIZE - 4);
  RtMemory::write(memory.flashPath, f);
  expectModel(MODEL_A);
}

TEST_F(RtSlots, Superseded)
{
  setSlots();
  setSlot(TARGET_MODEL, 1, models[1], {5, MODEL_B, true});
  expectModel(0);
  Bytes f = flash();
  // Every other value than the erased one counts
  setWord(f, slotAddress(TARGET_MODEL, 1) + SLOT_SUPERSEDED, 0xFFFFFFFE);
  RtMemory::write(memory.flashPath, f);
  expectModel(0);
}

TEST_F(RtSlots, RefusedByTheValidator)
{
  setSlots();
  RtProcess settings("basic", RtProcess::BUILD);
  settings.set(FIELD_TRIM_MODE, 2, 30);
  const Bytes bad = settings.readImages().model;
  setSlot(TARGET_MODEL, 1, bad, {5, MODEL_B});
  expectModel(MODEL_A);
  setSlot(TARGET_MODEL, 0, bad, {4, MODEL_A});
  expectModel(0);
}

TEST_F(RtSlots, OnlyTheModel)
{
  setSlots();
  Bytes f = flash();
  f[slotAddress(TARGET_RADIO, 0)] ^= 1;
  RtMemory::write(memory.flashPath, f);
  losePower();
  EXPECT_EQ(flags(), SUMMARY_NO_RADIO | SUMMARY_FLASH_MODEL);
  l->line.run(1000);
  EXPECT_FALSE(l->rfOn());
}

// ---- The checks before RF starts, without a UI

struct RtSlotsHold : RtSlots {
  void SetUp() override
  {
    RtProcess settings("checks", RtProcess::BUILD);
    for (uint8_t i : {0, 1})
      settings.calls.push_back(
          {TestCall::MODULE_TYPE, i, 0, TEST_CROSSFIRE, {}});
    const auto images = settings.readImages();
    setSlot(TARGET_MODEL, 0, images.model, {1, MODEL_A});
    setSlot(TARGET_RADIO, 0, images.radio, {});
  }
};

TEST_F(RtSlotsHold, UntilTheThrottleIsDown)
{
  start(STEP_POWER_ON);
  l->setThrottle(true);
  for (int ms = 0; ms < 60000; ms++) {
    l->rt.step();
    ASSERT_FALSE(l->rfOn());
    ASSERT_FALSE(l->rt.out.modules[1].supply);
  }
  EXPECT_EQ(l->rt.out.startupHold, HOLD_THROTTLE);
  EXPECT_EQ(l->rt.out.patterns[1], 1);
  end();  // a reset in the hold
  EXPECT_EQ(word(noInit(), 0), 0u);  // attempts
  start(STEP_WATCHDOG);
  l->setThrottle(true);
  l->rt.run(1000);
  EXPECT_FALSE(l->rfOn());
  EXPECT_FALSE(l->rt.out.modules[1].supply);
  l->setThrottle(false);
  l->rt.run(30);
  EXPECT_TRUE(l->rfOn());
}
