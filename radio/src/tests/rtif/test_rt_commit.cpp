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

// Images from the UI for the radio settings and for the active model

#include "port_test.h"

constexpr int MODE_MIRROR = 1;  // UART_MODE_TELEMETRY_MIRROR
static constexpr uint8_t TARGETS[] = {TARGET_RADIO, TARGET_MODEL};

static void call(RtLink& l, uint8_t type, uint8_t index, int32_t value)
{
  l.rt.calls.push_back({type, index, 0, value, {}});
}

// Changes a field that has no further effect
static void edit(RtLink& l, uint8_t target, int value)
{
  if (target == TARGET_MODEL)
    l.images.set(FIELD_MIX_WEIGHT, 3, value);
  else
    l.images.set(FIELD_BATTERY_WARNING, 0, value);
}

static const std::vector<uint8_t>& imageOf(const RtProcess::Images& images,
                                           uint8_t target)
{
  return target == TARGET_MODEL ? images.model : images.radio;
}

// Returns the place of the bad value
static size_t setInvalid(RtLink& l, uint8_t target)
{
  const std::vector<uint8_t> before = imageOf(l.images.readImages(), target);
  if (target == TARGET_MODEL)
    l.images.set(FIELD_FAILSAFE_MODE, 1, 15);
  else
    l.images.set(FIELD_FLEX_INPUT, 2, 200);
  const std::vector<uint8_t>& after = imageOf(l.images.readImages(), target);
  return std::mismatch(before.begin(), before.end(), after.begin()).first -
         before.begin();
}

// ---- One push step by step

struct ManualPush : RtLink {
  std::vector<uint8_t> image;
  uint8_t target = TARGET_MODEL;
  uint16_t txn = 100;

  ManualPush() : RtLink("basic")
  {
    connectUi();
    edit(*this, target, 50);
    image = images.readImages().model;
  }

  SyncBegin beginMsg()
  {
    return {++txn, target, TEST_MODEL_ID, 0, (uint16_t)image.size(),
            stubCrc32(image.data(), image.size())};
  }

  void send(uint8_t type, const Bytes& payload)
  {
    while (!ui.link.send(type, payload.data(), payload.size())) line.step();
  }

  void begin(const SyncBegin& b) { send(MSG_SYNC_BEGIN, bytesOf(b)); }

  void data()
  {
    for (size_t pos = 0; pos < image.size();) {
      const size_t n = std::min<size_t>(200, image.size() - pos);
      const SyncData head = {txn, (uint16_t)pos};
      send(MSG_SYNC_DATA,
           bytesOf(head) + Bytes(&image[pos], &image[pos] + n));
      pos += n;
    }
  }

  // The answer, -1: none
  int commit()
  {
    const size_t before = all(MSG_SYNC_ACK).size();
    send(MSG_SYNC_COMMIT, bytesOf(SyncCommit{txn}));
    line.run(200);
    return lastAck(before);
  }
};

TEST(RtCommit, EndsAfterOneSecond)
{
  for (uint32_t ms : {0, 700, 1100}) {
    ManualPush l;
    const RtProcess::Images before = l.readImages();
    l.begin(l.beginMsg());
    l.data();
    l.line.run(ms);
    EXPECT_EQ(l.readImages().model, before.model);
    EXPECT_EQ(l.commit(), ms < 1000 ? SYNC_OK : -1) << ms;
    EXPECT_EQ(l.readImages().modelCrc != before.modelCrc, ms < 1000);
    EXPECT_EQ(l.readImages().radio, before.radio);
    // A commit ends the transaction
    EXPECT_EQ(l.commit(), -1);
  }
}

TEST(RtCommit, WrongCrc)
{
  ManualPush l;
  const RtProcess::Images before = l.readImages();
  SyncBegin b = l.beginMsg();
  b.crc32 ^= 1;
  l.begin(b);
  l.data();
  EXPECT_EQ(l.commit(), SYNC_CRC);
  EXPECT_EQ(+l.ack.crc, before.modelCrc);
  EXPECT_EQ(l.readImages(), before);
}

TEST(RtCommit, WrongLengthKeepsTheOlderPush)
{
  ManualPush l;
  l.begin(l.beginMsg());
  SyncBegin wrong = l.beginMsg();
  l.txn--;
  wrong.len--;
  l.begin(wrong);
  wrong.target = TARGET_RADIO;
  wrong.len++;
  l.begin(wrong);
  l.data();
  EXPECT_EQ(l.commit(), SYNC_OK);
  EXPECT_EQ(l.rt.out.messagesDropped, 2u);
  l.expectSameImages();
}

// Data outside of the image, or of another push
TEST(RtCommit, OtherDataIsDropped)
{
  ManualPush l;
  l.begin(l.beginMsg());
  l.data();
  const SyncData outside = {l.txn, (uint16_t)(l.image.size() - 1)};
  l.send(MSG_SYNC_DATA, bytesOf(outside) + Bytes(2, 0xFF));
  const SyncData other = {(uint16_t)(l.txn - 1), 0};
  l.send(MSG_SYNC_DATA, bytesOf(other) + Bytes(10, 0xFF));
  EXPECT_EQ(l.commit(), SYNC_OK);
  EXPECT_EQ(l.rt.out.messagesDropped, 1u);
  l.expectSameImages();
}

TEST(RtCommit, FivePushesInASecond)
{
  ManualPush l;
  l.begin(l.beginMsg());
  l.data();
  for (int i = 0; i < 5; i++) l.begin(l.beginMsg());
  // The sixth was dropped, so this one still waits for its data
  l.txn--;
  l.data();
  l.txn++;
  EXPECT_EQ(l.commit(), -1);
  l.txn--;
  EXPECT_EQ(l.commit(), SYNC_OK);
  l.line.run(1000);
  l.begin(l.beginMsg());
  l.data();
  EXPECT_EQ(l.commit(), SYNC_OK);
}

// ---- Result

TEST(RtCommit, NewImagesWithoutAGapInRf)
{
  PortTest l;
  int longest = 0, gap = 0;
  const auto afterStep = l.rt.afterStep;
  l.rt.afterStep = [&] {
    afterStep();
    gap = l.rt.moduleTx[1].empty() ? gap + 1 : 0;
    longest = std::max(longest, gap);
  };
  l.line.run(200);
  const int normal = longest;
  for (int value : {40, 80}) {
    for (uint8_t target : TARGETS) {
      edit(l, target, value);
      EXPECT_EQ(l.push(target), SYNC_OK);
      const RtProcess::Images& ofUi = l.images.readImages();
      EXPECT_EQ(+l.ack.crc,
                target == TARGET_MODEL ? ofUi.modelCrc : ofUi.radioCrc);
    }
    l.expectSameImages();
  }
  l.rt.in.analogs[3] = 3200;
  l.line.run(500);
  EXPECT_GT(+l.ui.fast.channels[3], 0);
  const int before = l.ui.fast.channels[3];
  edit(l, TARGET_MODEL, 40);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.line.run(100);
  EXPECT_NEAR(+l.ui.fast.channels[3], before / 2, 2);
  EXPECT_LE(longest, normal + 1);
}

TEST(RtCommit, RefusedImageChangesNothing)
{
  for (uint8_t target : TARGETS) {
    PortTest l;
    const RtProcess::Images before = l.readImages();
    const size_t offset = setInvalid(l, target);
    edit(l, target, 30);
    EXPECT_EQ(l.push(target), SYNC_INVALID);
    EXPECT_EQ(+l.ack.badOffset, offset);
    EXPECT_EQ(+l.ack.crc,
              target == TARGET_MODEL ? before.modelCrc : before.radioCrc);
    EXPECT_EQ(l.readImages(), before);
    EXPECT_TRUE(l.rt.out.pulses);
    l.images.set(target == TARGET_MODEL ? FIELD_FAILSAFE_MODE
                                        : FIELD_FLEX_INPUT,
                 target == TARGET_MODEL ? 1 : 2,
                 target == TARGET_MODEL ? 0 : 255);
    EXPECT_EQ(l.push(target), SYNC_OK);
    EXPECT_EQ(+l.ack.badOffset, 0);
    l.expectSameImages();
  }
}

TEST(RtCommit, FirstImagesEndTheStates)
{
  RtLink l;
  l.connectUi();
  EXPECT_EQ(l.ui.summary.flags, SUMMARY_NO_RADIO | SUMMARY_NO_MODEL);
  l.rt.calls.clear();
  l.line.run(500);
  EXPECT_FALSE(l.rt.out.pulses);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  EXPECT_FALSE(l.rt.out.pulses);
  l.selectModel(7);
  l.expectSameImages();
}

// The UI checks the first inputs that it gets after the answer. The next
// message with inputs can be due at any time after the swap.
TEST(RtCommit, InputsAfterTheAnswerBelongToTheImage)
{
  constexpr int RAW = 2300;
  RtLink l("basic");
  l.rt.startsRf = false;
  l.connectUi();
  l.rt.in.analogs[0] = RAW;
  l.line.run(500);
  for (int i = 0; i < 25; i++) {
    const int mid = i % 2 ? testCalib(0).mid : 1100;
    l.images.set(FIELD_CALIB_MID, 0, mid);
    l.line.run(200 + i);
    l.received.clear();
    EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
    l.line.run(50);
    const uint32_t answered = l.all(MSG_SYNC_ACK)[0].ms;
    Inputs first = {};
    for (const RtLink::Received& r : l.all(MSG_ST_INPUTS)) {
      if (r.ms < answered) continue;
      first.read(r.msg.payload);
      break;
    }
    ASSERT_NE(first.n, 0);
    EXPECT_NEAR(first.values[0].calibrated,
                (RAW - 2 * mid) * 512 / testCalib(0).spanPos, 1)
        << i;
  }
}

// The change of the serial port and the new type would close the port
TEST(RtCommit, StaleKeepsThePort)
{
  for (uint8_t target : TARGETS) {
    PortTest l;
    l.open(OP_PASSTHROUGH, 1);
    l.ui.patchSeqSeen++;
    const RtProcess::Images before = l.readImages();
    l.images.set(FIELD_SERIAL_PORT, 0, MODE_MIRROR);
    l.images.calls.push_back({TestCall::MODULE_TYPE, 1, 0, 0, {}});
    EXPECT_EQ(l.push(target), SYNC_STALE);
    EXPECT_EQ(l.readImages(), before);
    EXPECT_EQ(l.module(1).baudrate, BAUD);
    l.ui.patchSeqSeen--;
    EXPECT_EQ(l.push(target), SYNC_OK);
    l.line.run(50);
    EXPECT_NE(l.module(1).baudrate, BAUD);
  }
}

// ---- Order with other messages

static void blockHousekeeping(RtLink& l, int ms)
{
  call(l, TestCall::BLOCK_TASK, TestCall::TASK_HOUSEKEEPING, ms);
}

// The command changes the model, so it shows on which image it worked
static constexpr CmdTrimOp TRIM_TO_OFFSET = {CMD_TRIM_OP, 0,
                                             TRIM_OP_TRIMS_TO_OFFSET, 1};

TEST(RtCommit, AfterACommandOfTheSameBurst)
{
  ManualPush l;
  call(l, TestCall::SET_TRIM, 1, 10);
  l.begin(l.beginMsg());
  l.data();
  l.line.run(100);
  blockHousekeeping(l, 50);
  const uint8_t token = l.sendCmd(TRIM_TO_OFFSET);
  EXPECT_EQ(l.commit(), SYNC_STALE);
  EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_LT(l.all(MSG_CMD_RESULT)[0].ms, l.all(MSG_SYNC_ACK)[0].ms);
}

TEST(RtCommit, MessagesDuringItAreExecutedAfterIt)
{
  ManualPush l;
  l.begin(l.beginMsg());
  l.data();
  l.line.run(100);
  blockHousekeeping(l, 60);
  l.send(MSG_SYNC_COMMIT, bytesOf(SyncCommit{l.txn}));
  // The next push and two commands
  edit(l, TARGET_MODEL, 20);
  l.image = l.images.readImages().model;
  l.begin(l.beginMsg());
  uint8_t tokens[2];
  for (int i = 0; i < 2; i++)
    tokens[i] = l.sendCmd(CmdTimer{CMD_TIMER, 0, TIMER_OP_SET, 1, 700 + i});
  l.data();
  EXPECT_EQ(l.commit(), SYNC_OK);
  const auto acks = l.all(MSG_SYNC_ACK);
  ASSERT_EQ(acks.size(), 2u);
  EXPECT_EQ(RtLink::as<SyncAck>(acks[0]).result, SYNC_OK);
  EXPECT_LT(acks[0].ms, l.all(MSG_CMD_RESULT)[0].ms);
  for (uint8_t token : tokens) EXPECT_EQ(l.result(token), STATUS_OK);
  EXPECT_EQ(+l.ui.timers.timers[1].value, 701);
  l.expectSameImages();
}

TEST(RtCommit, LinkResetBeforeTheAnswer)
{
  RtLink l("basic");
  l.connectUi();
  edit(l, TARGET_MODEL, 33);
  blockHousekeeping(l, 280);
  l.startPush(TARGET_MODEL);
  l.line.run(100);
  l.ui.cfg.bootId++;
  l.ui.start(l.line.now);
  l.line.run(1000);
  ASSERT_TRUE(l.ui.link.up());
  EXPECT_TRUE(l.all(MSG_SYNC_ACK).empty());
  ASSERT_EQ(l.all(MSG_STATE_SUMMARY).size(), 1u);
  EXPECT_EQ(+l.ui.summary.imageCrc, l.images.readImages().modelCrc);
  EXPECT_EQ(+l.ui.summary.radioCrc, l.images.readImages().radioCrc);
  edit(l, TARGET_MODEL, 34);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
}

TEST(RtCommit, LinkResetBeforeTheCommit)
{
  ManualPush l;
  l.begin(l.beginMsg());
  l.data();
  l.line.run(100);
  l.ui.cfg.bootId++;
  l.ui.start(l.line.now);
  l.line.runUntil(1000, [&] { return l.ui.link.up(); });
  EXPECT_EQ(l.commit(), -1);
  EXPECT_NE(l.readImages().modelCrc, l.images.readImages().modelCrc);
}

// ---- Values that the RT changes itself

TEST(RtCommit, KeepsTheTrim)
{
  RtLink l("basic");
  l.connectUi();
  call(l, TestCall::SET_TRIM, 0, 42);
  edit(l, TARGET_MODEL, 33);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  EXPECT_EQ(l.rt.out.trim, 42);
  l.expectSameImages();
}

TEST(RtCommit, DuringACalibration)
{
  constexpr int POT_SLIDER = 3;  // FLEX_SLIDER
  for (bool store : {false, true}) {
    RtLink l("basic");
    l.connectUi();
    const auto step = [&](uint8_t s) {
      EXPECT_EQ(l.command(CMD_CALIB, s), STATUS_OK);
    };
    step(CALIB_STEP_START);
    l.rt.in.analogs[0] = 2100;
    l.line.run(500);
    step(CALIB_STEP_MIDPOINT);
    l.line.run(100);
    step(CALIB_STEP_MOVE_STICKS);
    for (int end : {100, 3900}) {
      l.rt.in.analogs[0] = end;
      l.line.run(300);
    }
    // Also another calibration of a stick: this is the one to go back to
    l.images.set(FIELD_POT_TYPE, 0, POT_SLIDER);
    l.images.set(FIELD_CALIB_MID, 1, 1111);
    EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
    EXPECT_NEAR(l.read().calib[0][0], 1050, 5);
    for (int end : {100, 3900}) {
      l.rt.in.analogs[0] = end;
      l.line.run(300);
    }
    step(store ? CALIB_STEP_STORE : CALIB_STEP_START);
    l.line.run(500);
    l.read();
    if (store) {
      EXPECT_NEAR(l.rt.data.calib[0][0], 1050, 5);
      EXPECT_NE(l.rt.data.calib[1][0], 1111);
    } else {
      l.expectSameImages();
      EXPECT_EQ(l.rt.data.calib[0][0], testCalib(0).mid);
      EXPECT_EQ(l.rt.data.calib[1][0], 1111);
    }
    const std::vector<uint8_t> radio = l.readImages().radio;
    // The type of the pot is in the image of both; nothing else differs
    l.rt.set(FIELD_POT_TYPE, 0, POT_SLIDER);
    EXPECT_EQ(l.readImages().radio, radio);
    EXPECT_TRUE(l.rt.out.pulses);
  }
}

// ---- What a change does

TEST(RtCommit, FlexSwitch)
{
  constexpr int POT_SWITCH = 7;  // FLEX_SWITCH
  constexpr int SW = 10;         // behind the other switches
  RtLink l("basic");
  l.connectUi();
  const auto position = [&](int pot, int raw) {
    l.rt.in.analogs[TEST_POT_1 + pot] = raw;
    l.line.run(300);
    return (int)(l.ui.inputs.switches >> 2 * SW & 3);
  };
  l.images.set(FIELD_POT_TYPE, 0, POT_SWITCH);
  l.images.set(FIELD_SWITCH_TYPE, SW, 3);
  l.rt.set(FIELD_FLEX_INPUT, TEST_FLEX_SWITCH, 255);
  EXPECT_EQ(position(0, 4000), 0);
  l.images.set(FIELD_FLEX_INPUT, TEST_FLEX_SWITCH, 0);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  EXPECT_EQ(position(0, 4000), 2);
  EXPECT_EQ(position(0, 2048), 1);
  EXPECT_EQ(position(0, 100), 0);
  // Another UI has the same image
  l.ui.cfg.bootId++;
  l.ui.start(l.line.now);
  l.line.run(1000);
  EXPECT_EQ(+l.ui.summary.radioCrc, l.images.readImages().radioCrc);
  // Pot 3 instead, then none
  l.images.set(FIELD_POT_TYPE, 0, 1);
  l.images.set(FIELD_POT_TYPE, 2, POT_SWITCH);
  l.images.set(FIELD_FLEX_INPUT, TEST_FLEX_SWITCH, 2);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  EXPECT_EQ(position(0, 4000), 1);
  EXPECT_EQ(position(2, 4000), 2);
  l.images.set(FIELD_FLEX_INPUT, TEST_FLEX_SWITCH, 255);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  EXPECT_EQ(position(2, 4000), 0);
}

constexpr int TYPE_SBUS = 13, TYPE_XJT_LITE = 14;

static void setModule(RtLink& l, uint8_t module, int type)
{
  call(l, TestCall::MODULE_TYPE, module, type);
  l.images.calls = l.rt.calls;
}

// Until the first frame with failsafe values to the internal module
static uint32_t untilFailsafe(RtLink& l, uint32_t limitMs)
{
  bool sent = false;
  l.rt.afterStep = [&] {
    // Start, length, type, number, flags
    const std::vector<uint8_t>& frame = l.rt.moduleTx[0];
    sent |= frame.size() > 4 && frame[2] == 1 && frame[3] == 3 &&
            frame[4] & 0x40;
  };
  const uint32_t ms = l.line.runUntil(limitMs, [&] { return sent; });
  l.rt.afterStep = nullptr;
  return ms;
}

TEST(RtCommit, FailsafeMode)
{
  constexpr int HOLD = 1, NO_PULSES = 3;
  RtLink l("basic");
  setModule(l, 0, TYPE_XJT_LITE);
  l.connectUi();
  l.images.set(FIELD_FAILSAFE_MODE, 0, HOLD);
  l.line.run(500);
  l.startPush(TARGET_MODEL);
  EXPECT_LT(untilFailsafe(l, 2000), 300u);
  // Another setting: only the frames that come at their time
  ASSERT_LT(untilFailsafe(l, 20000), 20000u);
  const uint32_t period = untilFailsafe(l, 20000);
  ASSERT_GT(period, 1000u);
  edit(l, TARGET_MODEL, 33);
  l.startPush(TARGET_MODEL);
  EXPECT_NEAR(untilFailsafe(l, 20000), period, 10);
  l.images.set(FIELD_FAILSAFE_MODE, 0, NO_PULSES);
  l.startPush(TARGET_MODEL);
  EXPECT_LT(untilFailsafe(l, 20000), 300u);
}

TEST(RtCommit, ModelIdOfACrossfireModule)
{
  PortTest l;
  for (uint8_t id : {5, 9}) {
    l.images.set(FIELD_MODULE_ID, 1, id);
    EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
    l.line.run(20);
    // Command 5 of the Crossfire subcommands selects the model
    const Bytes frame = {0xC8, 0x08, 0x32, 0xEE, 0xEA, 0x10, 0x05, id};
    EXPECT_TRUE(l.modules.other[0].empty());
    ASSERT_EQ(l.modules.other[1].size(), frame.size() + 2);  // and two CRC
    EXPECT_TRUE(
        std::equal(frame.begin(), frame.end(), l.modules.other[1].begin()));
    l.modules.other[1].clear();
  }
  edit(l, TARGET_MODEL, 33);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.line.run(20);
  EXPECT_TRUE(l.modules.other[1].empty());
}

// SBUS opens a second UART for the telemetry
TEST(RtCommit, SubtypeOfAModule)
{
  RtLink l("basic");
  setModule(l, 1, TYPE_SBUS);
  l.connectUi();
  l.line.run(300);
  for (int subType : {0, 1, 0}) {
    l.images.set(FIELD_SUB_TYPE, 1, subType);
    EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
    l.line.run(50);
    EXPECT_EQ(l.rt.out.modules[1].uarts, 1 + subType);
  }
}

TEST(RtCommit, SerialPort)
{
  RtLink l("basic");
  l.connectUi();
  EXPECT_EQ(l.rt.out.auxBaudrate, 0u);
  l.images.set(FIELD_SERIAL_PORT, 0, MODE_MIRROR);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  EXPECT_NE(l.rt.out.auxBaudrate, 0u);
  l.images.set(FIELD_SERIAL_PORT, 0, 0);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  EXPECT_EQ(l.rt.out.auxBaudrate, 0u);
}

TEST(RtCommit, TrainerContacts)
{
  RtLink l("uncalibrated");
  l.rt.calls.push_back({TestCall::TEST_STATE, 0, 0, 0, {}});
  l.connectUi();
  edit(l, TARGET_RADIO, 70);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  l.line.run(200);
  EXPECT_EQ(l.ui.slow.trainerState, TEST_TRAINER_STATE);
  l.images.set(FIELD_TRAINER_CONTACTS, 0, 1);
  EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
  l.line.run(200);
  EXPECT_EQ(l.ui.slow.trainerState, 0);
}

TEST(RtCommit, SensorValues)
{
  RtLink l("basic");
  l.connectUi();
  l.images.set(FIELD_SENSOR_CONSUMPTION, 3, 100);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  for (uint8_t i = 1; i <= 3; i++) call(l, TestCall::TELEM_VALUE, i, 50 + i);
  l.line.run(300);
  const auto hasValue = [&](int i) { return l.ui.telem[i].item.timeout != -2; };
  l.images.set(FIELD_SENSOR_CONSUMPTION, 3, 200);
  l.images.set(FIELD_SENSOR_ID, 1, 0x1234);
  l.images.set(FIELD_SENSOR_LABEL, 2, 'X');
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.line.run(300);
  EXPECT_FALSE(hasValue(1));
  EXPECT_TRUE(hasValue(2));
  EXPECT_TRUE(hasValue(3));
}

// ---- Ports of the modules

TEST(RtCommit, NewProtocolClosesThePort)
{
  PortTest l;
  l.open(OP_PASSTHROUGH, 1);
  edit(l, TARGET_MODEL, 33);
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.line.run(300);
  EXPECT_EQ(l.module(1).baudrate, BAUD);
  l.images.calls.push_back({TestCall::MODULE_TYPE, 1, 0, TYPE_SBUS, {}});
  EXPECT_EQ(l.push(TARGET_MODEL), SYNC_OK);
  l.line.run(500);
  EXPECT_EQ(l.module(1).baudrate, 100000u);
  EXPECT_TRUE(l.module(1).supply);
  EXPECT_EQ(l.refused(OP_PASSTHROUGH, 1), -1);  // free
}

// The external module can use a serial port of the board
TEST(RtCommit, ReleasedPortKeepsRfOff)
{
  constexpr int MODE_EXT_MODULE = 10;
  RtLink l("basic");
  l.rt.startsRf = false;
  l.connectUi();
  for (int mode : {MODE_EXT_MODULE, 0}) {
    l.images.set(FIELD_SERIAL_PORT, 0, mode);
    EXPECT_EQ(l.push(TARGET_RADIO), SYNC_OK);
    l.line.run(300);
    EXPECT_FALSE(l.rt.out.pulses);
  }
}

// ---- Function switches, with the second board

struct RtFunctionSwitches : testing::Test, RtLink {
  static constexpr int TOGGLE = 1, TWO_POS = 2, GLOBAL = 4;
  static constexpr int PREVIOUS = 2;  // position at the start
  static constexpr int FIRST = 6;     // its number among all switches

  RtFunctionSwitches() : RtLink("basic")
  {
    for (int i = 0; i < 6; i++) {
      images.set(FIELD_CFS_TYPE, i, TWO_POS);
      images.set(FIELD_CFS_START, i, PREVIOUS);
    }
  }

  void press(int sw)
  {
    rt.in.switches[FIRST + sw] = 2;
    line.run(50);
    rt.in.switches[FIRST + sw] = 0;
    line.run(50);
  }

  int states() { return read().functionSwitches; }

  // Expects these states after the push, one bit for each switch
  void expectAfter(uint8_t target, int expected)
  {
    EXPECT_EQ(push(target), SYNC_OK);
    EXPECT_EQ(states(), expected);
    line.run(50);
    EXPECT_EQ(states(), expected);
    expectSameImages();
  }

  void begin(int on)
  {
    connectUi();
    expectAfter(TARGET_MODEL, 0);
    for (int i = 0; i < 6; i++)
      if (on & 1 << i) press(i);
    EXPECT_EQ(states(), on);
  }
};

TEST_F(RtFunctionSwitches, KeepTheirState)
{
  begin(0b101);
  edit(*this, TARGET_MODEL, 33);
  images.set(FIELD_CFS_START, 2, 0);
  expectAfter(TARGET_MODEL, 0b101);
  edit(*this, TARGET_RADIO, 70);
  expectAfter(TARGET_RADIO, 0b101);
}

TEST_F(RtFunctionSwitches, NewToggleTypeInTheModel)
{
  begin(0b11);
  images.set(FIELD_CFS_TYPE, 0, TOGGLE);
  expectAfter(TARGET_MODEL, 0b10);
}

TEST_F(RtFunctionSwitches, NewToggleTypeInTheRadioSettings)
{
  begin(0b11);
  images.set(FIELD_SWITCH_TYPE, FIRST, TOGGLE);
  expectAfter(TARGET_RADIO, 0b10);
}

TEST_F(RtFunctionSwitches, NewGlobalType)
{
  images.set(FIELD_SWITCH_TYPE, FIRST, TOGGLE);
  rt.set(FIELD_SWITCH_TYPE, FIRST, TOGGLE);
  begin(0b11);
  images.set(FIELD_CFS_TYPE, 0, GLOBAL);
  expectAfter(TARGET_MODEL, 0b11);
}

TEST_F(RtFunctionSwitches, MovedToAGroupWithOneThatIsOn)
{
  images.set(FIELD_CFS_GROUP, 1, 1);
  begin(0b11);
  images.set(FIELD_CFS_GROUP, 0, 1);
  expectAfter(TARGET_MODEL, 0b10);
}

TEST_F(RtFunctionSwitches, MovedOutOfItsGroup)
{
  images.set(FIELD_CFS_GROUP, 0, 1);
  begin(0b11);
  images.set(FIELD_CFS_GROUP, 0, 0);
  expectAfter(TARGET_MODEL, 0b10);
}

TEST_F(RtFunctionSwitches, GroupThatIsAlwaysOn)
{
  for (int i : {1, 2, 3}) images.set(FIELD_CFS_GROUP, i, 1);
  for (int i : {4, 5}) images.set(FIELD_CFS_GROUP, i, 2);
  images.set(FIELD_CFS_ALWAYS_ON, 1, 1);
  connectUi();
  // Not all of them off, like a group that has just become so
  expectAfter(TARGET_MODEL, 0b10);
  press(3);
  EXPECT_EQ(states(), 0b1000);
  images.set(FIELD_CFS_GROUP, 3, 0);
  expectAfter(TARGET_MODEL, 0b1010);
  images.set(FIELD_CFS_ALWAYS_ON, 2, 1);
  expectAfter(TARGET_MODEL, 0b11010);
}

TEST_F(RtFunctionSwitches, TwoMovedToAnEmptyGroup)
{
  begin(0b110);
  images.set(FIELD_CFS_GROUP, 1, 1);
  images.set(FIELD_CFS_GROUP, 2, 1);
  expectAfter(TARGET_MODEL, 0b10);
}

// Group 2 is always on, but none of its switches is
TEST_F(RtFunctionSwitches, OtherGroupsStayAsTheyAre)
{
  begin(0b1);
  for (RtProcess* p : {&rt, &images}) {
    p->set(FIELD_CFS_GROUP, 4, 2);
    p->set(FIELD_CFS_GROUP, 5, 2);
    p->set(FIELD_CFS_ALWAYS_ON, 2, 1);
  }
  images.set(FIELD_CFS_GROUP, 0, 1);
  expectAfter(TARGET_MODEL, 0b1);
}

TEST_F(RtFunctionSwitches, GlobalTypeInAGroupThatIsAlwaysOn)
{
  for (int i : {0, 1, 2, 3}) images.set(FIELD_CFS_GROUP, i, 1);
  images.set(FIELD_CFS_ALWAYS_ON, 1, 1);
  images.set(FIELD_SWITCH_TYPE, FIRST, TWO_POS);
  connectUi();
  EXPECT_EQ(push(TARGET_RADIO), SYNC_OK);
  expectAfter(TARGET_MODEL, 0b1);
  images.set(FIELD_CFS_TYPE, 0, GLOBAL);
  expectAfter(TARGET_MODEL, 0b1);
  images.set(FIELD_CFS_GROUP, 3, 0);
  expectAfter(TARGET_MODEL, 0b11);
}

// A special function pushes the switch for some time
TEST_F(RtFunctionSwitches, PushedDuringTheCommit)
{
  for (bool withCommit : {false, true}) {
    images.set(FIELD_CFS_PUSH, 0, 10);
    if (!withCommit) begin(0);
    rt.in.switches[TEST_SW_SOUND] = 2;
    line.run(300);
    const int during = states();
    if (withCommit) {
      for (uint8_t target : TARGETS) {
        edit(*this, target, 33);
        EXPECT_EQ(push(target), SYNC_OK);
        line.run(100);
        EXPECT_EQ(states(), during);
      }
    }
    line.run(2000);
    EXPECT_EQ(states(), during);
    rt.in.switches[TEST_SW_SOUND] = 0;
    line.run(300);
    EXPECT_EQ(states(), during);
  }
}

TEST_F(RtFunctionSwitches, StartPositionsOfANewModel)
{
  begin(0b10101);
  const int starts[6] = {0, 1, PREVIOUS, PREVIOUS, 1, 0};
  for (int i = 0; i < 6; i++) images.set(FIELD_CFS_START, i, starts[i]);
  images.set(FIELD_CFS_STATE, 3, 1);
  images.set(FIELD_CFS_TYPE, 4, TOGGLE);
  // The states of the push function do not belong to the settings
  images.set(FIELD_CFS_PUSH, 5, 10);
  images.set(FIELD_CFS_PUSHED, 5, 0);
  EXPECT_EQ(push(TARGET_MODEL, 2), SYNC_OK);
  EXPECT_EQ(states(), 0b1010);
  line.run(1000);
  EXPECT_EQ(states(), 0b1010);
}
