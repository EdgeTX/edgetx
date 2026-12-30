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

// Writes to the flash slots: when, and what is left after an interruption

#include "store_test.h"

constexpr uint8_t HANG = 4;  // FlashEmuConfig::Fault
constexpr uint8_t ERROR = 1, WRONG_BIT = 2, POWER_OFF = 3;
constexpr int ALL_OPS = StoreTest::MODEL_OPS + StoreTest::RADIO_OPS;

struct RtWrite : StoreTest {
  void countOps() { l->call(TestCall::FLASH_FAULT); }
  uint32_t ops() const { return l->rt.out.flashOps; }
  int modelCrc() { return l->images.readImages().modelCrc; }

  // Changes both images and switches
  void switchTo(uint32_t modelId, int weight)
  {
    l->weight(weight);
    EXPECT_EQ(l->push(TARGET_MODEL, modelId), SYNC_OK);
  }

  uint32_t seqOf(uint8_t target) const
  {
    const Bytes f = flash();
    uint32_t seq = 0;
    for (int i : {0, 1}) {
      const uint32_t n = word(f, slotAddress(target, i) + SLOT_SEQ);
      if (n != ~0u) seq = std::max(seq, n);
    }
    return seq;
  }

  // What the next power-on loads
  void expectLoaded(uint32_t modelId)
  {
    losePower();
    EXPECT_EQ(model(), modelId);
  }
};

// ---- When a write begins

TEST_F(RtWrite, TwoSecondsAfterThePush)
{
  start(STEP_POWER_ON, "basic");
  l->connectUi();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  countOps();
  l->line.run(1900);
  EXPECT_EQ(ops(), 0u);
  l->line.run(300);
  EXPECT_EQ(ops(), 0u + ALL_OPS);
  l->line.run(5000);
  EXPECT_EQ(ops(), 0u + ALL_OPS);
  const auto images = l->readImages();
  expectLoaded(MODEL_A);
  EXPECT_EQ(l->readImages(), images);
  EXPECT_TRUE(l->untilRf(true));
}

TEST_F(RtWrite, NotWithoutBothImages)
{
  start(STEP_POWER_ON);
  l->connectUi();
  countOps();
  EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
  l->line.run(5000);
  EXPECT_EQ(ops(), 0u);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  l->line.run(2500);
  EXPECT_EQ(ops(), 2u + ALL_OPS);  // the empty slots get the word superseded
  expectLoaded(MODEL_A);
}

TEST_F(RtWrite, NotForTheSameModel)
{
  startWritten();
  const int weight = modelCrc();
  const Bytes before = flash();
  switchTo(MODEL_A, 40);
  l->images.set(FIELD_BATTERY_WARNING, 0, 70);
  EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
  l->call(TestCall::SET_TRIM, 0, 0, 50);
  l->call(TestCall::PATCH, TARGET_MODEL, 4, 100);
  l->line.run((STEP_INTERVAL_S + 3) * 1000);
  EXPECT_EQ(flash(), before);
  // The block has the new images
  restart(STEP_WATCHDOG);
  expectFastPath();
  EXPECT_NE((int)l->readImages().modelCrc, weight);
  EXPECT_EQ(l->rt.out.trim, 50);
  expectLoaded(MODEL_A);
  EXPECT_EQ((int)l->readImages().modelCrc, weight);
}

TEST_F(RtWrite, AfterAReset)
{
  startNew();
  end();
  Bytes b = noInit();
  endInterval(b);
  setNoInit(b);
  start(STEP_WATCHDOG);
  expectFastPath();
  EXPECT_EQ(model(), MODEL_A);
  waitForWrite();
  expectLoaded(MODEL_A);
}

TEST_F(RtWrite, OnlyWhatHasChanged)
{
  startWritten();
  const uint32_t radio = seqOf(TARGET_RADIO), model = seqOf(TARGET_MODEL);
  l->line.run(STEP_INTERVAL_S * 1000);
  switchTo(MODEL_B, 40);
  waitForWrite();
  EXPECT_EQ(seqOf(TARGET_RADIO), radio);
  EXPECT_EQ(seqOf(TARGET_MODEL), model + 1);
}

TEST_F(RtWrite, NotInsideTheInterval)
{
  startWritten();
  switchTo(MODEL_B, 40);
  switchTo(MODEL_A, 50);
  const Bytes before = flash();
  l->line.run(10000);
  EXPECT_EQ(flash(), before);
  // The interval goes on after resets
  for (int i = 0; i < 3; i++) {
    restart(STEP_WATCHDOG);
    l->connectUi();
    switchTo(i & 1 ? MODEL_A : MODEL_B, 30 + i);
    l->line.run(400);
  }
  EXPECT_EQ(flash(), before);
  losePower();
  EXPECT_EQ(model(), 0u);
}

TEST_F(RtWrite, AfterTheInterval)
{
  startWritten();
  switchTo(MODEL_B, 40);
  switchTo(MODEL_C, 50);
  l->line.run(STEP_INTERVAL_S * 1000);
  expectLoaded(MODEL_C);
}

// A long time of switches: at most one write in each interval, except that one
// which a switch has ended is repeated once
TEST_F(RtWrite, ManySwitches)
{
  startWritten();
  const uint32_t first = seqOf(TARGET_MODEL);
  constexpr int INTERVALS = 4;
  l->call(TestCall::FLASH, 20, 1);
  for (int ms = 0; ms < INTERVALS * STEP_INTERVAL_S * 1000; ms += 5000) {
    const uint32_t startMs = l->line.now;
    switchTo(ms / 5000 % 2 ? MODEL_A : MODEL_B, 1 + ms / 1000);
    while (l->line.now < startMs + 5000) {
      const OwnedValue v = {OWNED_GVAR, 0, (int32_t)(l->line.now % 100)};
      l->ui.ownedWrite(l->ui.summary.modelId, &v, 1);
      l->line.run(300);
    }
  }
  EXPECT_EQ(l->ui.slow.flashErr, 0);
  EXPECT_LE(seqOf(TARGET_MODEL), first + INTERVALS + 1);
  EXPECT_GE(seqOf(TARGET_MODEL), first + INTERVALS - 1);
}

// ---- An operation of the flash that is interrupted. RF is on with model B,
// the write of B and of new radio settings begins 2 s after the start.

struct RtWriteInterrupted : RtWrite {
  Bytes block;
  Bytes slots;
  uint32_t modelA, modelB, radioA, radioB;  // CRC

  void SetUp() override
  {
    startWritten();
    modelA = l->readImages().modelCrc;
    radioA = l->rt.images.radioCrc;
    l->images.set(FIELD_BATTERY_WARNING, 0, 70);
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
    switchTo(MODEL_B, 40);
    EXPECT_TRUE(l->untilRf(true));
    l->line.run(20);
    modelB = l->readImages().modelCrc;
    radioB = l->rt.images.radioCrc;
    end();
    block = noInit();
    endInterval(block);
    slots = flash();
  }

  void again()
  {
    l.reset();
    setNoInit(block);
    RtMemory::write(memory.flashPath, slots);
    start(STEP_WATCHDOG);
    // Only then the numbers of the operations begin at 0
    EXPECT_EQ(l->rt.out.flashOps, 0u);
  }

  // The flash task waits before this operation
  void sleepAtOp(int op, int ms)
  {
    l->call(TestCall::AT_POINT, TestCall::POINT_BEFORE_OP, 0, op + 1);
    l->call(TestCall::SLEEP, 0, 0, ms);
    l->line.step();
  }

  void waitForPoint()
  {
    l->line.runUntil(3000, [&] { return l->rt.out.pointsReached > 0; });
    ASSERT_EQ(l->rt.out.pointsReached, 1u);
  }

  void expectSlots(int completeOps)
  {
    start(STEP_POWER_ON);
    l->call(TestCall::READ_IMAGES);
    l->rt.step();
    const auto& images = l->rt.images;
    const bool noModel = images.model == Bytes(STEP_MODEL_SIZE, 0);
    EXPECT_EQ(noModel, completeOps < MODEL_OPS);
    if (!noModel) {
      EXPECT_EQ(images.modelCrc, modelB);
    }
    EXPECT_EQ(images.radioCrc, completeOps < ALL_OPS ? radioA : radioB);
  }
};

TEST_F(RtWriteInterrupted, LossOfSupplyBetweenOperations)
{
  for (int op = 0; op <= ALL_OPS; op++) {
    SCOPED_TRACE(op);
    again();
    if (op < ALL_OPS)
      l->call(TestCall::AT_POINT, TestCall::POINT_BEFORE_OP, 0, op + 1);
    else
      l->call(TestCall::AT_POINT, TestCall::POINT_FLASH_END, 0, 1);
    l->call(TestCall::RESET);
    for (int ms = 0; ms < 2500 && !l->rt.ended; ms++) l->rt.step();
    ASSERT_TRUE(l->rt.ended);
    expectSlots(op);
  }
}

TEST_F(RtWriteInterrupted, LossOfSupplyDuringAnOperation)
{
  for (int op = 0; op < ALL_OPS; op++) {
    SCOPED_TRACE(op);
    again();
    l->rt.mayLosePower = true;
    l->call(TestCall::FLASH_FAULT, POWER_OFF, op);
    for (int ms = 0; ms < 2500 && !l->rt.ended; ms++) l->rt.step();
    ASSERT_TRUE(l->rt.ended);
    // The first half of a unit of 8 bytes is the whole CRC
    const bool isCrc = SLOT_SUPERSEDED - SLOT_CRC == 8 &&
                       (op == MODEL_OPS - 1 || op == ALL_OPS - 1);
    expectSlots(op + isCrc);
  }
}

// Not all operations: those that program a block of the image are equal
const std::vector<int> CRITICAL_OPS = {0,  1,  2,  3,  50, 93, 94, 95,
                                       96, 97, 98, 111, 112, 113};

// The switch begins during this operation. RF with C, then never A or B.
TEST_F(RtWriteInterrupted, SwitchDuringAnOperation)
{
  for (int op : CRITICAL_OPS) {
    for (bool refused : {false, true}) {
      SCOPED_TRACE(op * 10 + refused);
      again();
      l->connectUi();
      l->images.set(FIELD_BATTERY_WARNING, 0, 70);
      sleepAtOp(op, 200);
      waitForPoint();
      l->weight(50);
      l->breakModel(refused);
      EXPECT_EQ(l->push(TARGET_MODEL, MODEL_C),
                refused ? SYNC_INVALID : SYNC_OK);
      EXPECT_EQ(l->untilRf(true), !refused);
      l->line.run(30);
      EXPECT_EQ(l->ui.slow.flashErr, 0);
      expectLoaded(0);
    }
  }
}

// The task has finished the write, but housekeeping does not know it yet
TEST_F(RtWriteInterrupted, SwitchAtTheEndOfTheWrite)
{
  again();
  l->connectUi();
  l->call(TestCall::AT_POINT, TestCall::POINT_FLASH_END, 0, 1);
  l->call(TestCall::SLEEP, 0, 0, 300);
  waitForPoint();
  ASSERT_EQ(ops(), (uint32_t)ALL_OPS);
  switchTo(MODEL_C, 50);
  EXPECT_TRUE(l->untilRf(true));
  l->line.run(30);
  expectLoaded(0);
}

// Without pulses the switch does not wait, so its commit can come in the same
// period as the end of the write of the old model
TEST_F(RtWrite, SwitchDirectlyAfterTheWrite)
{
  const auto startWithB = [&] {
    start(STEP_POWER_ON, "checks");
    l->setThrottle(true);
    l->connectUi();
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
    countOps();
  };
  startWithB();
  const int endMs = l->line.runUntil(3000, [&] { return ops() == ALL_OPS; });
  bool before = false, after = false;
  for (int ms = endMs - 80; ms < endMs + 12; ms += 4) {
    SCOPED_TRACE(ms);
    startWithB();
    l->line.run(ms);
    switchTo(MODEL_C, 50);
    EXPECT_FALSE(l->rfOn());
    l->line.run(250);
    // Without operations C came before the write. The radio settings are the
    // same each time.
    EXPECT_TRUE(ops() == 0 || ops() == MODEL_OPS + 1) << ops();
    (ops() ? after : before) = true;
    end();
    const Bytes b = noInit();
    const int s = NOINIT_STATE, next = s + NOINIT_STATE_SIZE;
    const int newest = word(b, s) > word(b, next) ? s : next;
    EXPECT_TRUE(b[newest + STATE_WRITE_PENDING] & 1 << TARGET_MODEL);
  }
  EXPECT_TRUE(before);
  EXPECT_TRUE(after);
}

// The write that the switch has ended is repeated without the interval, once
TEST_F(RtWriteInterrupted, RepeatedOnce)
{
  for (bool twice : {false, true}) {
    again();
    l->connectUi();
    l->call(TestCall::FLASH, 100, 1);
    l->line.runUntil(3000, [&] { return ops() == 1; });
    switchTo(MODEL_C, 50);
    if (twice) {
      l->line.runUntil(3000, [&] { return ops() > 3; });
      l->line.run(300);
      switchTo(MODEL_A, 60);
      l->line.run(10000);
      expectLoaded(0);
      continue;
    }
    l->line.run(3500);
    expectLoaded(MODEL_C);
  }
  // The second switch comes before the repetition begins
  again();
  l->connectUi();
  l->call(TestCall::FLASH, 100, 1);
  l->line.runUntil(3000, [&] { return ops() == 1; });
  switchTo(MODEL_C, 50);
  l->line.run(1000);
  switchTo(MODEL_A, 60);
  l->line.run(3500);
  expectLoaded(MODEL_A);
  // The repetition is interrupted: then at the end of the interval
  again();
  l->connectUi();
  l->call(TestCall::FLASH, 100, 1);
  l->line.runUntil(3000, [&] { return ops() == 1; });
  switchTo(MODEL_C, 50);
  l->line.run(2300);
  switchTo(MODEL_A, 60);
  l->line.run((STEP_INTERVAL_S + 1) * 1000);
  expectLoaded(MODEL_A);
}

// Changes of the images do not end the write. The slot gets the images from its
// start.
TEST_F(RtWriteInterrupted, ChangesDuringTheWrite)
{
  for (int op : CRITICAL_OPS) {
    SCOPED_TRACE(op);
    again();
    l->connectUi();
    l->images.set(FIELD_BATTERY_WARNING, 0, 70);
    l->weight(40);
    sleepAtOp(op, 250);
    waitForPoint();
    l->weight(45);
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
    l->images.set(FIELD_BATTERY_WARNING, 0, 75);
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
    l->call(TestCall::PATCH, TARGET_MODEL, 2, 200);
    const OwnedValue v = {OWNED_GVAR, 1, 77};
    EXPECT_TRUE(l->ui.ownedWrite(MODEL_B, &v, 1));
    l->breakModel();  // refused, without any effect
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_INVALID);
    l->line.run(500);
    EXPECT_EQ(ops(), 0u + ALL_OPS);
    EXPECT_EQ(l->ui.slow.flashErr, 0);
    const uint32_t newModel = l->readImages().modelCrc;
    EXPECT_NE(newModel, modelB);
    restart(STEP_WATCHDOG);
    expectFastPath();
    EXPECT_EQ(l->readImages().modelCrc, newModel);
    expectSlots(ALL_OPS);
  }
}

// A change waits for the end of the write when the pulses stop: the block must
// not say any more that RF is on
TEST_F(RtWriteInterrupted, SwitchWhileAChangeWaits)
{
  again();
  l->connectUi();
  l->call(TestCall::FLASH, 200, 200);
  l->line.runUntil(3000, [&] { return ops() == 1; });
  l->weight(45);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(ops(), 1u);
  l->weight(50);
  l->startPush(TARGET_MODEL, MODEL_C);
  ASSERT_TRUE(l->untilRf(false));
  l->line.run(20);
  restart(STEP_WATCHDOG);
  expectColdPath();
}

TEST_F(RtWriteInterrupted, LinkAndMixerKeepTheirPeriods)
{
  again();
  l->connectUi();
  l->call(TestCall::FLASH, 30, 2);
  l->line.run(500);
  const int quiet = l->framesIn(1, 500);
  const uint32_t messages = l->ui.stateCount;
  l->line.runUntil(2000, [&] { return ops() > 0; });
  ASSERT_GT(ops(), 0u);
  const uint32_t before = l->ui.stateCount;
  EXPECT_NEAR(l->framesIn(1, 500), quiet, 2);
  EXPECT_NEAR(l->ui.stateCount - before, (before - messages) * 500 / 1300, 8);
  EXPECT_GT(ops(), 100u);
}

TEST_F(RtWriteInterrupted, ErasesDirectlyAfterTheMixer)
{
  again();
  l->call(TestCall::MIXER_PERIOD, 0, 0, 20);
  l->call(TestCall::FLASH, 7, 0);
  uint32_t last = 0;
  int erases = 0;
  for (int ms = 1; ms < 3000 && erases < 4; ms++) {
    l->rt.step();
    if (ops() == last) continue;
    if (ops() - last == 1) {
      EXPECT_LE(ms % 20, 1) << ops();
      erases++;
    }
    last = ops();
  }
  EXPECT_EQ(erases, 4);
}

// The task waits for the mixer, which does not run
TEST_F(RtWriteInterrupted, SwitchEndsTheWait)
{
  again();
  l->connectUi();
  l->call(TestCall::MIXER_PERIOD, 0, 0, 400);
  l->line.run(1970 - l->line.now + 100);
  l->weight(50);
  l->startPush(TARGET_MODEL, MODEL_C);
  ASSERT_TRUE(l->untilRf(false));
  EXPECT_LE(l->line.runUntil(1000, [&] { return l->rfOn(); }), 240u);
}

// ---- Errors of the flash

TEST_F(RtWriteInterrupted, Errors)
{
  for (uint8_t fault : {ERROR, WRONG_BIT}) {
    for (int op : {1, 40, 94, 95, 97, 112}) {
      if (fault == WRONG_BIT && (op == 1 || op == 97)) continue;
      SCOPED_TRACE(fault * 1000 + op);
      again();
      l->connectUi();
      l->call(TestCall::FLASH_FAULT, fault, op);
      l->line.run(3500);
      EXPECT_EQ(l->ui.slow.flashErr, 1);
      EXPECT_TRUE(l->rfOn());
      EXPECT_EQ(ops(), op + 1u);  // no other one
      expectSlots(op);
    }
  }
}

// The switch has ended a write. After the error, its repetition has to wait for
// the end of the interval, too.
TEST_F(RtWriteInterrupted, ErrorWhileItMarksTheSlots)
{
  again();
  l->connectUi();
  l->call(TestCall::FLASH, 100, 1);
  l->line.runUntil(3000, [&] { return ops() == 1; });
  l->call(TestCall::FLASH_FAULT, ERROR);
  l->weight(50);
  l->startPush(TARGET_MODEL, MODEL_C);
  ASSERT_TRUE(l->untilRf(false));
  EXPECT_TRUE(l->untilRf(true));
  l->line.run(5000);
  EXPECT_EQ(l->ui.slow.flashErr, 1);
  EXPECT_EQ(ops(), 1u);  // the old slot of the model has its mark already
  l->line.run(STEP_INTERVAL_S * 1000);
  expectLoaded(MODEL_C);
}

TEST_F(RtWrite, HangsWhileItMarksTheSlots)
{
  startWritten();
  l->call(TestCall::FLASH_FAULT, HANG, 0, 4000);
  l->weight(40);
  l->startPush(TARGET_MODEL, MODEL_B);
  ASSERT_TRUE(l->untilRf(false));
  const uint32_t ms = l->line.runUntil(2000, [&] { return l->rfOn(); });
  EXPECT_GE(ms, 990u);
  EXPECT_LE(ms, 1050u);
  l->line.run(600);
  EXPECT_EQ(l->ui.slow.flashErr, 1);
  // The next switch does not wait
  l->weight(50);
  l->startPush(TARGET_MODEL, MODEL_C);
  ASSERT_TRUE(l->untilRf(false));
  EXPECT_LE(l->line.runUntil(2000, [&] { return l->rfOn(); }), 240u);
  l->line.run((STEP_INTERVAL_S + 3) * 1000);
  EXPECT_EQ(ops(), 1u);
  const uint32_t crc = l->readImages().modelCrc;
  restart(STEP_WATCHDOG);
  expectFastPath();
  EXPECT_EQ(model(), MODEL_C);
  EXPECT_EQ(l->readImages().modelCrc, crc);
}

TEST_F(RtWriteInterrupted, HangsDuringTheWrite)
{
  for (int op : {0, 30, 95}) {
    again();
    l->connectUi();
    l->call(TestCall::FLASH_FAULT, HANG, op, 6000);
    l->line.runUntil(3000, [&] { return (int)ops() == op + 1; });
    l->weight(45);
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
    l->line.run(1500);
    EXPECT_EQ(l->ui.slow.flashErr, 0);
    l->line.run(2200);
    EXPECT_EQ(l->ui.slow.flashErr, 1);
    EXPECT_TRUE(l->rfOn());
    const uint32_t crc = l->readImages().modelCrc;
    l->line.run(3000);
    EXPECT_EQ((int)ops(), op + 1);
    restart(STEP_WATCHDOG);
    expectFastPath();
    EXPECT_EQ(l->readImages().modelCrc, crc);
  }
}

// The switch does not wait for the longer time of a write
TEST_F(RtWriteInterrupted, SwitchWhileTheWriteHangs)
{
  again();
  l->connectUi();
  l->call(TestCall::FLASH_FAULT, HANG, 0, 6000);
  l->line.runUntil(3000, [&] { return ops() == 1; });
  l->weight(50);
  l->startPush(TARGET_MODEL, MODEL_C);
  ASSERT_TRUE(l->untilRf(false));
  const uint32_t ms = l->line.runUntil(2000, [&] { return l->rfOn(); });
  EXPECT_GE(ms, 990u);
  EXPECT_LE(ms, 1050u);
  l->line.run(600);
  EXPECT_EQ(l->ui.slow.flashErr, 1);
  l->line.run(6000);
  EXPECT_EQ(ops(), 1u);
}

// The longest times that a data sheet allows
TEST_F(RtWriteInterrupted, SlowFlash)
{
  again();
  l->connectUi();
  l->call(TestCall::FLASH, 0, 4, 500);
  const int quiet = l->framesIn(1, 1000);
  l->line.runUntil(3000, [&] { return ops() == 1; });
  EXPECT_NEAR(l->framesIn(1, 2000), 2 * quiet, 4);
  EXPECT_LT(ops(), 0u + ALL_OPS);
  l->line.run(1500);
  EXPECT_EQ(ops(), 0u + ALL_OPS);
  EXPECT_EQ(l->ui.slow.flashErr, 0);
  expectSlots(ALL_OPS);
}

// With up to 280 ms the slot of the model is complete after less than 1 s, that
// of the radio settings later. The model must not come back after a switch.
TEST_F(RtWriteInterrupted, SwitchAfterASlowWrite)
{
  for (int eraseMs : {230, 250, 280, 500}) {
    SCOPED_TRACE(eraseMs);
    again();
    l->connectUi();
    l->call(TestCall::FLASH, 0, 1, eraseMs);
    l->line.runUntil(3000, [&] { return ops() == 1; });
    l->line.run(3000);
    EXPECT_EQ(ops(), 0u + ALL_OPS);
    EXPECT_EQ(l->ui.slow.flashErr, 0);
    switchTo(MODEL_C, 50);
    EXPECT_TRUE(l->untilRf(true));
    expectLoaded(0);
    l->line.run(500);
    EXPECT_FALSE(l->rfOn());
  }
}

TEST_F(RtWrite, NoFlash)
{
  memory.flashPath = "-";
  startNew();
  l->line.run(1000);
  EXPECT_EQ(l->ui.slow.flashErr, 1);
  switchTo(MODEL_B, 40);
  EXPECT_TRUE(l->untilRf(true));
  l->line.run(3000);
  restart(STEP_WATCHDOG);
  expectFastPath();
  EXPECT_EQ(model(), MODEL_B);
  losePower();
  EXPECT_EQ(flags(), SUMMARY_NO_RADIO | SUMMARY_NO_MODEL);
}

// ---- The word superseded

TEST_F(RtWrite, SwitchWithoutAWrite)
{
  startWritten();
  switchTo(MODEL_B, 40);
  EXPECT_TRUE(l->untilRf(true));
  expectLoaded(0);
  l->line.run(500);
  EXPECT_FALSE(l->rfOn());
}

// A model that is refused: RF stays off after a reset, a loss of the supply and
// a new UI
TEST_F(RtWrite, RefusedModel)
{
  startWritten();
  l->breakModel();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_INVALID);
  l->line.run(100);
  restart(STEP_WATCHDOG);
  EXPECT_EQ(model(), 0u);
  l->line.run(500);
  EXPECT_FALSE(l->rfOn());
  expectLoaded(0);
  l->line.run(500);
  EXPECT_FALSE(l->rfOn());
  l->connectUi();
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
  EXPECT_TRUE(l->untilRf(true));
}

TEST_F(RtWrite, SlotOfAnotherBuild)
{
  startWritten();
  end();
  Bytes f = flash();
  for (int i : {0, 1}) f[slotAddress(TARGET_MODEL, i) + SLOT_BUILD_ID] ^= 1;
  RtMemory::write(memory.flashPath, f);
  start(STEP_WATCHDOG);
  l->connectUi();
  switchTo(MODEL_B, 40);
  l->line.run(20);
  f = flash();
  for (int i : {0, 1})
    EXPECT_EQ(word(f, slotAddress(TARGET_MODEL, i) + SLOT_SUPERSEDED), 0u);
}

// The slot has the calibration to go back to
TEST_F(RtWrite, DuringACalibration)
{
  startNew();
  const TestData calib = l->read();
  EXPECT_EQ(l->command(CMD_CALIB, 1), STATUS_OK);
  EXPECT_EQ(l->command(CMD_CALIB, 2), STATUS_OK);
  for (int i = 0; i < 4; i++) l->rt.in.analogs[i] = 500;
  l->line.run(2500);
  losePower();
  l->line.run(20);
  const TestData after = l->read();
  for (int i = 0; i < 9; i++)
    for (int j = 0; j < 3; j++) EXPECT_EQ(after.calib[i][j], calib.calib[i][j]);
}
