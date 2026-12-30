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

// The first push of a UI after a start from the flash slots

#include "store_test.h"

struct RtFirstPush : StoreTest {
  // RF on with model A from its slot. The UI still has its settings.
  void startFromSlots()
  {
    startWritten();
    losePower();
  }

  // Returns whether RF was interrupted
  bool pushInterrupts(uint8_t target, int expected = SYNC_OK)
  {
    l->startPush(target, MODEL_A);
    const size_t before = l->all(MSG_SYNC_ACK).size();
    bool off = false;
    l->line.runUntil(2100, [&] {
      off |= !l->rfOn();
      return !l->ui.waiting();
    });
    EXPECT_EQ(l->lastAck(before), expected);
    l->line.run(20);
    return off;
  }

  int loaded()
  {
    l->ui.summary = {};
    l->ui.cfg.bootId++;
    l->ui.start(l->line.now);
    l->line.run(500);
    return l->ui.summary.flags;
  }

  void ownedWrite(uint8_t field, uint8_t idx, int32_t value)
  {
    const OwnedValue v = {field, idx, value};
    EXPECT_TRUE(l->ui.ownedWrite(MODEL_A, &v, 1));
    l->line.run(50);
  }
};

TEST_F(RtFirstPush, OtherModelSettings)
{
  startFromSlots();
  l->connectUi();
  EXPECT_TRUE(l->rfOn());
  EXPECT_EQ(loaded(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  l->call(TestCall::FLASH_FAULT);
  l->weight(40);
  EXPECT_TRUE(pushInterrupts(TARGET_MODEL));
  EXPECT_TRUE(l->rfOn());
  EXPECT_EQ(loaded(), SUMMARY_FLASH_RADIO);
  l->line.run(1000);
  EXPECT_EQ(l->ui.timers.flashLoaded, 0);
  // Only the first one
  l->weight(50);
  EXPECT_FALSE(pushInterrupts(TARGET_MODEL));
  l->line.run(3000);
  EXPECT_EQ(l->rt.out.flashOps, 0u);
}

TEST_F(RtFirstPush, OtherRadioSettings)
{
  startFromSlots();
  l->connectUi();
  l->images.set(FIELD_BATTERY_WARNING, 0, 70);
  EXPECT_TRUE(pushInterrupts(TARGET_RADIO));
  EXPECT_TRUE(l->rfOn());
  EXPECT_EQ(loaded(), SUMMARY_FLASH_MODEL);
  l->images.set(FIELD_BATTERY_WARNING, 0, 75);
  EXPECT_FALSE(pushInterrupts(TARGET_RADIO));
}

TEST_F(RtFirstPush, SameImages)
{
  startFromSlots();
  l->connectUi();
  EXPECT_FALSE(pushInterrupts(TARGET_RADIO));
  EXPECT_FALSE(pushInterrupts(TARGET_MODEL));
  EXPECT_EQ(loaded(), 0);
}

// The checks begin again with the settings of the UI
TEST_F(RtFirstPush, NewCheck)
{
  startFromSlots();
  l->connectUi();
  l->call(TestCall::NO_SENSORS);  // nothing, but keeps the step
  l->images.calls.push_back({TestCall::THROTTLE_WARNING, 0, 0, 1, {}});
  l->rt.in.analogs[TEST_THROTTLE_INPUT] = 2048;
  EXPECT_TRUE(pushInterrupts(TARGET_MODEL));
  l->line.run(1000);
  EXPECT_FALSE(l->rfOn());
  l->rt.in.analogs[TEST_THROTTLE_INPUT] = 0;
  EXPECT_TRUE(l->untilRf(true));
}

// The bits stay after a reset and a push that has no effect
TEST_F(RtFirstPush, BitsStay)
{
  startFromSlots();
  l->line.run(500);
  restart(STEP_WATCHDOG);
  expectFastPath();
  EXPECT_EQ(flags(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  l->connectUi();
  l->line.run(200);
  EXPECT_EQ(l->ui.timers.flashLoaded, 1);
  l->weight(40);
  l->breakModel();
  EXPECT_FALSE(pushInterrupts(TARGET_MODEL, SYNC_INVALID));
  l->breakModel(false);
  l->ui.patchSeqSeen += 5;
  EXPECT_FALSE(pushInterrupts(TARGET_MODEL, SYNC_STALE));
  EXPECT_EQ(loaded(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  EXPECT_TRUE(pushInterrupts(TARGET_MODEL));
  EXPECT_EQ(loaded(), SUMMARY_FLASH_RADIO);
}

// A change of the RT while the modules discharge
TEST_F(RtFirstPush, StaleWhileRfIsOff)
{
  startFromSlots();
  l->connectUi();
  l->weight(40);
  l->startPush(TARGET_MODEL, MODEL_A);
  ASSERT_TRUE(l->untilRf(false));
  l->line.run(50);
  l->call(TestCall::PATCH, TARGET_RADIO, 1, 0);
  const uint32_t crc = l->readImages().modelCrc;
  l->line.runUntil(1000, [&] { return !l->ui.waiting(); });
  EXPECT_EQ(l->lastAck(0), SYNC_STALE);
  l->line.run(30);
  EXPECT_TRUE(l->rfOn());
  EXPECT_EQ(l->readImages().modelCrc, crc);
  EXPECT_EQ(loaded(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  EXPECT_TRUE(pushInterrupts(TARGET_MODEL));
}

// It does not depend on changes of the RT, and marks the old slot
TEST_F(RtFirstPush, OtherModel)
{
  startFromSlots();
  l->connectUi();
  l->weight(40);
  l->images.calls.push_back({TestCall::SET_TRIM, 0, 0, -17, {}});
  l->ui.patchSeqSeen += 5;
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l->line.run(30);
  EXPECT_EQ(l->rt.out.trim, -17);
  EXPECT_EQ(word(flash(), SLOT_SUPERSEDED), 0u);
  EXPECT_EQ(loaded(), SUMMARY_FLASH_RADIO);
  waitForWrite();
  losePower();
  EXPECT_EQ(model(), MODEL_B);
}

// The modules are off for the whole time, also if the push comes at once
TEST_F(RtFirstPush, DuringTheStart)
{
  startFromSlots();
  l->weight(40);
  int offMs = 0;
  bool pushed = false;
  while (!l->rt.out.modules[1].supply && offMs < 1000) {
    if (!pushed && l->ui.link.up() && l->line.now > 40) {
      l->startPush(TARGET_MODEL, MODEL_A);
      pushed = true;
    }
    l->line.step();
    offMs++;
  }
  EXPECT_TRUE(pushed);
  EXPECT_GE(offMs, 200);
  l->line.run(500);
  EXPECT_TRUE(l->rfOn());
  EXPECT_EQ(l->rt.out.modules[1].uarts, 1);
}

TEST_F(RtFirstPush, RestartOfAModuleAfterwards)
{
  startFromSlots();
  l->connectUi();
  l->weight(40);
  EXPECT_TRUE(pushInterrupts(TARGET_MODEL));
  EXPECT_EQ(l->command(CmdOneArg{CMD_RESTART_MODULE, 0, 1}), STATUS_OK);
}

TEST_F(RtFirstPush, PersistentTimer)
{
  startNew();
  l->images.set(FIELD_TIMER, 0, 100);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l->line.run(2500);
  losePower();
  l->line.run(500);
  EXPECT_GE(l->rt.out.timers[0], 100);
  EXPECT_LE(l->rt.out.timers[0], 105);
  l->connectUi();
  l->images.set(FIELD_TIMER, 0, 500);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l->line.run(1000);
  EXPECT_GE(l->rt.out.timers[0], 500);
  EXPECT_LE(l->rt.out.timers[0], 502);
  // Not after a reset with the bit cleared
  l->images.set(FIELD_TIMER, 0, 900);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  l->line.run(500);
  EXPECT_LE(l->rt.out.timers[0], 503);
}

// ---- Owned values

// Loaded values are not newer than those of the UI, changes of the RT are
TEST_F(RtFirstPush, OwnedValues)
{
  startNew();
  l->call(TestCall::SET_TRIM, 0, 0, 25);
  l->line.run(2500);
  losePower();
  l->line.run(1000);
  EXPECT_EQ(l->rt.out.trim, 25);
  losePower();
  l->rt.run(500);  // without a UI
  l->call(TestCall::SET_TRIM, 3, 0, 12);
  l->rt.run(200);
  l->connect(true);  // the UI has not acknowledged a report yet
  ASSERT_TRUE(l->ui.request(MSG_OWNED_DUMP_REQ, nullptr, 0));
  l->line.run(300);
  ASSERT_TRUE(l->ui.dumpComplete);
  for (int i = 0; i < l->ui.dumpCount; i++) {
    const OwnedValue& v = l->ui.dump[i];
    EXPECT_EQ((v.field & OWNED_RT_NEWER) != 0,
              (v.field & ~OWNED_RT_NEWER) == OWNED_TRIM && v.idx == 3)
        << i;
  }
  ownedWrite(OWNED_TRIM, 0, 5);
  ownedWrite(OWNED_FAILSAFE, 2, 321);
  EXPECT_TRUE(pushInterrupts(TARGET_MODEL));
  EXPECT_EQ(l->rt.out.trim, 5);
  EXPECT_EQ(l->read().failsafe[2], 321);
}

TEST_F(RtFirstPush, PatchBeforeAReset)
{
  startFromSlots();
  l->line.run(300);
  l->call(TestCall::SET_BYTE, TARGET_MODEL, 7, 200);
  l->call(TestCall::PATCH, TARGET_MODEL, 1, 200);
  l->line.run(20);
  const auto images = l->readImages();
  restart(STEP_WATCHDOG);
  EXPECT_EQ(flags(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  EXPECT_EQ(l->readImages().model[200], images.model[200]);
}

// ---- Sticky switch: off in the slot, on in the file of the UI

TEST_F(RtFirstPush, StickySwitch)
{
  for (bool persistent : {true, false}) {
    startNew();
    if (persistent) l->images.set(FIELD_STICKY, 0, 0);
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_A), SYNC_OK);
    l->line.run((STEP_INTERVAL_S + 3) * 1000);
    losePower();
    ASSERT_EQ(model(), MODEL_A);
    l->connectUi();
    if (persistent) l->images.set(FIELD_STICKY, 0, 1);
    ownedWrite(OWNED_LS_STATE, TEST_STICKY_SWITCH, 1);
    l->line.run(100);
    EXPECT_EQ(l->ui.fast.lsStates >> TEST_STICKY_SWITCH & 1,
              persistent ? 1u : 0u);
    if (!persistent) continue;
    // Without the bit such a message only changes the value
    EXPECT_FALSE(pushInterrupts(TARGET_MODEL));
    ownedWrite(OWNED_LS_STATE, TEST_STICKY_SWITCH, 0);
    l->line.run(100);
    EXPECT_EQ(l->ui.fast.lsStates >> TEST_STICKY_SWITCH & 1, 1u);
  }
}

// ---- Function switches, with the second board

struct RtFunctionSwitchesFirstPush : RtFirstPush {
  static constexpr int FIRST = 6, GLOBAL = 4, PREVIOUS = 2;
  int states() { return l->read().functionSwitches; }
  void setAll(TestField field, int value)
  {
    for (int i = 0; i < 6; i++) l->images.set(field, i, value);
  }
  void startWith()
  {
    startNew();
    setAll(FIELD_CFS_TYPE, 2);
    setAll(FIELD_CFS_START, PREVIOUS);
  }
  void write()
  {
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
    l->line.run(2500);
    losePower();
    l->connectUi();
    setAll(FIELD_CFS_TYPE, 2);
    setAll(FIELD_CFS_START, PREVIOUS);
  }
};

// The slot has the state of its write, the UI a later one
TEST_F(RtFunctionSwitchesFirstPush, PreviousStates)
{
  startWith();
  l->images.set(FIELD_CFS_STATE, 1, 1);
  write();
  EXPECT_EQ(states(), 0b10);
  l->images.set(FIELD_CFS_STATE, 3, 1);
  l->images.set(FIELD_CFS_START, 4, 1);  // on
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(states(), 0b11000);
}

// The rules for a changed group or type do not apply to the first push
TEST_F(RtFunctionSwitchesFirstPush, OtherGroupInTheModel)
{
  startWith();
  l->images.set(FIELD_CFS_GROUP, 3, 1);
  write();
  for (int i : {1, 3}) l->images.set(FIELD_CFS_STATE, i, 1);
  EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
  EXPECT_EQ(states(), 0b1010);
}

TEST_F(RtFunctionSwitchesFirstPush, OtherTypeInTheRadioSettings)
{
  startWith();
  l->images.set(FIELD_CFS_STATE, 2, 1);
  write();
  EXPECT_EQ(states(), 0b100);
  l->images.set(FIELD_SWITCH_TYPE, FIRST + 2, 1);  // SWITCH_TOGGLE
  EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
  EXPECT_EQ(states(), 0b100);
}

// The start position of a switch with the global type has changed in the radio
// settings, the model is the same
TEST_F(RtFunctionSwitchesFirstPush, NewStartInTheRadioSettings)
{
  for (bool noRadio : {false, true}) {
    SCOPED_TRACE(noRadio);
    startNew();
    const auto setSwitches = [&] {
      setAll(FIELD_CFS_TYPE, GLOBAL);
      l->images.set(FIELD_SWITCH_TYPE, FIRST + 2, 2);
    };
    setSwitches();
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
    EXPECT_EQ(l->push(TARGET_MODEL, MODEL_B), SYNC_OK);
    l->line.run(2500);
    if (noRadio) {
      end();
      Bytes f = flash();
      std::fill_n(&f[slotAddress(TARGET_RADIO, 0)], 2 * SLOT_RADIO_SIZE, 0xFF);
      RtMemory::write(memory.flashPath, f);
    }
    losePower();
    EXPECT_EQ(flags(),
              SUMMARY_FLASH_MODEL |
                  (noRadio ? SUMMARY_NO_RADIO : SUMMARY_FLASH_RADIO));
    l->connectUi();
    EXPECT_EQ(states(), 0);
    setSwitches();
    l->images.set(FIELD_SWITCH_START, FIRST + 2, 1);  // on
    l->startPush(TARGET_RADIO, MODEL_B);
    EXPECT_TRUE(l->untilRf(false));
    EXPECT_TRUE(l->untilRf(true));
    EXPECT_EQ(states(), 0b100);
    l->line.run(100);
    EXPECT_EQ(states(), 0b100);
  }
}
