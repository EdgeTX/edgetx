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

// The RT for the AX12: the internal module and the bay have a port only for
// Crossfire, which passes few frames (targets/ax12/rt_module.cpp). Both have the
// same UART, and the program fails if both have supply. A start
// (targets/ax12/rt_boot.cpp) of its own. The first block of a firmware for the
// bootloader resets it (targets/ax12/rt_ui.cpp)

#include "multi_module.h"
#include "port_test.h"
#include "targets/ax12/tests/step_ax12.h"

constexpr int INTERNAL = 0;
constexpr int BAY = 1;
constexpr int NO_MODULE = 0;      // MODULE_TYPE_NONE
constexpr int DSM2 = 4;           // MODULE_TYPE_DSM2
constexpr int MULTI = TYPE_MULTI;
constexpr int MODULE_TYPES = 18;  // MODULE_TYPE_COUNT
constexpr uint8_t RANGECHECK = 7;  // MODULE_MODE_RANGECHECK
constexpr uint8_t BIND = 5;       // MODULE_MODE_BIND
// Of the simulated module, the real one needs about 2.3 s
constexpr uint32_t BOOT_MS = 1000;
constexpr int TRAINER_SBUS_BAY = 3;  // TRAINER_MODE_MASTER_SBUS_EXTERNAL_MODULE
constexpr int TRAINER_CPPM_BAY = 4;  // TRAINER_MODE_MASTER_CPPM_EXTERNAL_MODULE
constexpr int TRAINER_MULTI = 8;     // TRAINER_MODE_MULTI
constexpr int PERIOD_US = 4000;  // of the host program, whatever it is told
constexpr uint8_t CRSF_TIMING = 0x3A;
constexpr uint8_t CRSF_COMMAND = 0x32;
constexpr uint8_t CRSF_PARAMETER_READ = 0x2C;
constexpr uint8_t CRSF_PARAMETER_WRITE = 0x2D;

struct RtAx12 : testing::Test {
  RtMemory memory;
  std::unique_ptr<RtLink> l;
  int active = INTERNAL;    // the bay with the module
  std::vector<Bytes> sent;  // to this module, the channels only once
  Bytes unfinished;         // the start of the next frame
  Bytes channels;           // the last frame with them
  int channelFrames = 0;
  bool answersPing = true;
  int askedPeriodUs = PERIOD_US;
  uint32_t onSince = 0;    // supply of the module, 0: off
  bool hasReported = false;  // since then

  uint32_t droppedFrames() { return ax12Data(l->read()).module.dropped; }

  // As after a power-off and with a new firmware: nothing is stored
  void start()
  {
    eraseSlots();
    start(STEP_POWER_ON);
  }
  void eraseSlots()
  {
    l.reset();
    unlink(memory.flashPath.c_str());
  }

  void start(int cause)
  {
    l.reset();  // writes the no-init block
    l = std::make_unique<RtLink>(nullptr, &memory, cause);
    l->rt.afterStep = [this] { receive(); };
    l->images.set(FIELD_BAUDRATE, 0, 3);
    l->connectUi();
  }

  // What the module does: it starts after BOOT_MS, tells its period when it
  // gets channels, and answers pings.
  void receive()
  {
    if (!module().supply) {
      onSince = 0;
      unfinished.clear();
    }
    if (module().supply && !onSince) {
      onSince = l->line.now;
      hasReported = false;
    }
    const Bytes& bytes = l->rt.moduleTx[active];
    unfinished.insert(unfinished.end(), bytes.begin(), bytes.end());
    while (unfinished.size() > 1 && unfinished.size() >= unfinished[1] + 2u) {
      const auto end = unfinished.begin() + unfinished[1] + 2;
      receiveFrame(Bytes(unfinished.begin(), end));
      unfinished.erase(unfinished.begin(), end);
    }
  }

  void receiveFrame(const Bytes& frame)
  {
    const bool isChannels = frame.size() > 2 && frame[2] == CRSF_CHANNELS;
    if (isChannels) {
      channelFrames++;
      channels = frame;
    }
    if (!isChannels || sent.empty() || sent.back()[2] != CRSF_CHANNELS)
      sent.push_back(frame);
    if (!onSince || l->line.now - onSince < BOOT_MS) return;
    Bytes& answer = l->rt.moduleRx[active];
    if (isChannels && !hasReported) {
      hasReported = true;
      // The period in units of 0.1 us and no offset
      answer = crossfireFrame(
          0xEA, CRSF_TIMING,
          {0xEA, 0xEE, 0x10, 0, 0, (uint8_t)(askedPeriodUs * 10 >> 8),
           (uint8_t)(askedPeriodUs * 10), 0, 0, 0, 0});
    } else if (frame.size() > 2 && frame[2] == CRSF_PING && answersPing) {
      answer = crossfireFrame(
          0xEA, CRSF_DEVICE_INFO,
          {0xEA, 0xEE, 'T', 'X', 0, 'E', 'L', 'R', 'S', 0, 0, 0, 0, 0, 4, 0, 1,
           0, 0});
    }
  }

  // Only one bay has a module. The radio settings name the internal one, too
  int pushModule(int bay, int type, uint32_t modelId = TEST_MODEL_ID)
  {
    for (uint8_t i = 0; i < STEP_MODULES; i++)
      l->images.calls.push_back(
          {TestCall::MODULE_TYPE, i, 0, i == bay ? type : NO_MODULE, {}});
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
    return l->push(TARGET_MODEL, modelId);
  }

  void startCrossfire(uint32_t modelId = TEST_MODEL_ID)
  {
    sent.clear();
    EXPECT_EQ(pushModule(active, TEST_CROSSFIRE, modelId), SYNC_OK);
    l->line.run(500);
  }

  // With the start of the module
  void runCrossfire(uint32_t modelId = TEST_MODEL_ID)
  {
    startCrossfire(modelId);
    l->line.run(BOOT_MS);
  }

  // The complete start of the module, and nothing else: channels until it
  // speaks, then the ID of the model and pings, and channels again after its
  // answer. The driver may send the ID more than once.
  void expectStart(uint8_t receiver = 0)
  {
    // A command has a second CRC over its type and data
    const Bytes data = {CRSF_COMMAND, 0xEE, 0xEA, 0x10, 5, receiver};
    const Bytes id = crossfireFrame(
        0xC8, CRSF_COMMAND,
        {0xEE, 0xEA, 0x10, 5, receiver, crc8_BA(data.data(), data.size())});
    const Bytes ping = crossfireFrame(0xC8, CRSF_PING, {0, 0xEA});
    ASSERT_GE(sent.size(), 4u);
    EXPECT_EQ(sent[0][2], CRSF_CHANNELS);
    EXPECT_EQ(sent[1], id);
    int pings = 0;
    for (size_t i = 2; i + 1 < sent.size(); i++) {
      EXPECT_TRUE(sent[i] == id || sent[i] == ping) << i;
      pings += sent[i] == ping;
    }
    EXPECT_GE(pings, 1);
    EXPECT_EQ(sent.back()[2], CRSF_CHANNELS);
    EXPECT_EQ(sent.back().size(), 27u);
  }

  const StepModule& module() const { return l->rt.out.modules[active]; }

  // The module in the other bay, in the same model or with a new one
  void changeBay(uint32_t modelId)
  {
    l->line.run(100);
    active = INTERNAL + BAY - active;
    onSince = 0;
    unfinished.clear();
    runCrossfire(modelId);
  }

  void pushAll(uint32_t modelId = TEST_MODEL_ID)
  {
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK);
    EXPECT_EQ(l->push(TARGET_MODEL, modelId), SYNC_OK);
    l->line.run(300);
  }

  uint8_t summaryFlags()
  {
    l->ui.summary = {};
    l->ui.cfg.bootId++;
    l->ui.start(l->line.now);
    l->line.run(500);
    return l->ui.summary.flags;
  }

  void expectRfOff(int type)
  {
    for (const StepModule& m : l->rt.out.modules) {
      EXPECT_FALSE(m.supply) << type;
      EXPECT_EQ(m.uarts, 0) << type;
      EXPECT_EQ(m.txLen, 0) << type;
      EXPECT_FALSE(m.bootStrap) << type;
    }
  }
};

TEST_F(RtAx12, InternalCrossfireStarts)
{
  start();
  l->images.set(FIELD_MODULE_ID, INTERNAL, 7);
  runCrossfire();
  EXPECT_TRUE(l->rt.out.pulses);
  EXPECT_TRUE(module().supply);
  EXPECT_FALSE(module().bootStrap);
  EXPECT_EQ(module().uarts, 1);
  EXPECT_EQ(module().baudrate, 1870000u);
  expectStart(7);
  const int before = channelFrames;
  l->line.run(1000);
  EXPECT_NEAR(channelFrames - before, 1000000 / PERIOD_US, 5);
  EXPECT_FALSE(l->rt.out.modules[BAY].supply);
  EXPECT_EQ(l->rt.out.modules[BAY].uarts, 0);
  EXPECT_EQ(droppedFrames(), 0u);
}

// Without its device information the module gets no more channels
TEST_F(RtAx12, NoChannelsWithoutAnswer)
{
  answersPing = false;
  start();
  runCrossfire();
  EXPECT_TRUE(module().supply);
  ASSERT_GT(sent.size(), 10u);
  EXPECT_EQ(sent[0][2], CRSF_CHANNELS);
  EXPECT_EQ(sent[1][2], CRSF_COMMAND);
  for (size_t i = 2; i < sent.size(); i++) EXPECT_NE(sent[i][2], CRSF_CHANNELS);
}

TEST_F(RtAx12, EveryOtherModuleGetsNoSupplyOrData)
{
  start();
  pushAll();
  // In one bay at a time, because modules in both switch off each other.
  // Changed in the running model and with a new model
  for (int bay = 0; bay < STEP_MODULES; bay++) {
    for (int type = 0; type < MODULE_TYPES; type++) {
      if (type == TEST_CROSSFIRE || (bay == BAY && type == MULTI)) continue;
      // Its driver stops the program without a port (an EdgeTX bug). No menu
      // offers it as the internal module.
      if (bay == INTERNAL && type == DSM2) continue;
      const int result = pushModule(bay, type, TEST_MODEL_ID + type % 2);
      EXPECT_TRUE(result == SYNC_OK || result == SYNC_INVALID) << type;
      for (int ms = 0; ms < 700; ms++) {
        l->line.run(1);
        expectRfOff(type);
      }
      if (result == SYNC_OK) {
        EXPECT_TRUE(l->rt.out.pulses) << type;
      }
      for (uint8_t i = 0; i < STEP_MODULES; i++) {
        l->sendCmd(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, i, BIND});
        l->command(CMD_RESTART_MODULE, i);
        l->line.run(300);
        expectRfOff(type);
        l->sendCmd(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, i, 0});
        l->line.run(50);  // the UI never leaves the mode for the next model
      }
    }
  }
  EXPECT_FALSE(l->rt.ended);
}

// Both use the same UART
TEST_F(RtAx12, ModulesInBothBaysGetNoSupply)
{
  for (int bay : {INTERNAL, BAY}) {
    for (uint32_t modelId : {TEST_MODEL_ID, TEST_MODEL_ID + 1}) {
      SCOPED_TRACE(testing::Message() << bay << " " << modelId);
      active = bay;
      start();
      startCrossfire();
      EXPECT_TRUE(module().supply);
      for (uint8_t i = 0; i < STEP_MODULES; i++)
        l->images.calls.push_back(
            {TestCall::MODULE_TYPE, i, 0, TEST_CROSSFIRE, {}});
      EXPECT_EQ(l->push(TARGET_MODEL, modelId), SYNC_OK);
      l->line.run(50);
      for (int ms = 0; ms < 1000; ms++) {
        l->line.step();
        expectRfOff(TEST_CROSSFIRE);
      }
      EXPECT_TRUE(l->rt.out.pulses);
    }
  }
}

TEST_F(RtAx12, NoSupplyDuringAHold)
{
  constexpr int THROTTLE_DOWN = 200;
  start();
  l->images.calls.push_back({TestCall::THROTTLE_WARNING, 0, 0, 1, {}});
  startCrossfire();
  l->line.run(3000);
  EXPECT_EQ(l->rt.out.startupHold, HOLD_THROTTLE);
  expectRfOff(TEST_CROSSFIRE);
  EXPECT_TRUE(sent.empty());
  l->rt.in.analogs[TEST_THROTTLE_INPUT] = THROTTLE_DOWN;
  l->line.run(500 + BOOT_MS);
  EXPECT_TRUE(module().supply);
  expectStart();
}

// With the model without a module, with a new one, and after a start without
// any model
TEST_F(RtAx12, OffAndOnAgain)
{
  start();
  runCrossfire(1);
  uint32_t offMs = 0, longestMs = 0;
  bool wasOn = true;
  const auto receiveAll = l->rt.afterStep;
  l->rt.afterStep = [&] {
    receiveAll();
    const bool on = module().supply;
    if (wasOn && !on) offMs = l->line.now;
    if (!wasOn && on) longestMs = l->line.now - offMs;
    wasOn = on;
  };
  for (int i = 0; i < 3; i++) {
    EXPECT_EQ(pushModule(INTERNAL, NO_MODULE, 2), SYNC_OK);
    l->line.run(10);
    sent.clear();
    l->line.run(500);
    expectRfOff(NO_MODULE);
    EXPECT_TRUE(l->rt.out.pulses);
    EXPECT_TRUE(sent.empty());
    EXPECT_EQ(pushModule(INTERNAL, TEST_CROSSFIRE, 1), SYNC_OK);
    l->line.run(500 + BOOT_MS);
    EXPECT_TRUE(module().supply);
    expectStart();
  }
  // From one model with this module to another one
  sent.clear();
  longestMs = 0;
  EXPECT_EQ(pushModule(INTERNAL, TEST_CROSSFIRE, 3), SYNC_OK);
  l->line.run(500 + BOOT_MS);
  EXPECT_GE(longestMs, 200u);
  EXPECT_LT(longestMs, 300u);
  expectStart();

  start();
  sent.clear();
  l->line.run(1000);
  expectRfOff(NO_MODULE);
  EXPECT_TRUE(sent.empty());
}

// ---- Module bay

struct RtAx12Bay : RtAx12 {
  RtAx12Bay() { active = BAY; }

  // An index in CROSSFIRE_BAUDRATES
  void startBay(int baudrate = 3)
  {
    start();
    l->images.set(FIELD_CRSF_BAUDRATE, BAY, baudrate);
  }
  void send(const Bytes& frame)
  {
    const Bytes payload = Bytes{BAY} + frame;
    ASSERT_TRUE(
        l->ui.link.send(MSG_TUN_TELEM_TX, payload.data(), payload.size()));
    l->line.run(100);
  }
};

TEST_F(RtAx12Bay, CrossfireStarts)
{
  for (int baudrate : {3, 0}) {
    SCOPED_TRACE(baudrate);
    askedPeriodUs = 6000;
    startBay(baudrate);
    l->images.set(FIELD_MODULE_ID, BAY, 7);
    runCrossfire();
    EXPECT_TRUE(l->rt.out.pulses);
    EXPECT_TRUE(module().supply);
    EXPECT_EQ(module().uarts, 1);
    EXPECT_EQ(module().baudrate, baudrate ? 1870000u : 115200u);
    expectStart(7);
    EXPECT_EQ(l->read().askedPeriodUs[BAY], askedPeriodUs);
    EXPECT_EQ(l->read().askedPeriodUs[INTERNAL], 0);
    const int before = channelFrames;
    l->line.run(1000);
    EXPECT_NEAR(channelFrames - before, 1000000 / PERIOD_US, 5);
    EXPECT_FALSE(l->rt.out.modules[INTERNAL].supply);
    EXPECT_EQ(l->rt.out.modules[INTERNAL].uarts, 0);
    EXPECT_EQ(l->rt.out.modules[INTERNAL].frames, 0u);
    EXPECT_EQ(droppedFrames(), 0u);
  }
}

TEST_F(RtAx12Bay, NoSupplyDuringAHold)
{
  startBay();
  l->images.calls.push_back({TestCall::THROTTLE_WARNING, 0, 0, 1, {}});
  startCrossfire();
  l->line.run(3000);
  EXPECT_EQ(l->rt.out.startupHold, HOLD_THROTTLE);
  expectRfOff(TEST_CROSSFIRE);
  EXPECT_TRUE(sent.empty());
  l->rt.in.analogs[TEST_THROTTLE_INPUT] = 200;
  l->line.run(500 + BOOT_MS);
  EXPECT_TRUE(module().supply);
  expectStart();
}

TEST_F(RtAx12Bay, OffWithoutAModule)
{
  startBay();
  for (uint32_t modelId : {1, 2}) {
    runCrossfire(1);
    EXPECT_TRUE(module().supply);
    EXPECT_EQ(pushModule(BAY, NO_MODULE, modelId), SYNC_OK);
    l->line.run(50);
    for (int ms = 0; ms < 1000; ms++) {
      l->line.step();
      expectRfOff(ms);
    }
    EXPECT_TRUE(l->rt.out.pulses);
  }
}

TEST_F(RtAx12Bay, TrainerInTheBayGetsNoSupply)
{
  startBay();
  // A module and a trainer in the same bay: only in an edited file
  for (int type : {NO_MODULE, TEST_CROSSFIRE, MULTI}) {
    for (int mode : {TRAINER_SBUS_BAY, TRAINER_CPPM_BAY}) {
      for (uint32_t modelId : {1, 2}) {
        SCOPED_TRACE(testing::Message() << type << " " << modelId);
        l->images.calls.push_back({TestCall::TRAINER_MODE, 0, 0, mode, {}});
        EXPECT_EQ(pushModule(BAY, type, modelId), SYNC_OK);
        for (int ms = 0; ms < 1000; ms++) {
          l->line.step();
          expectRfOff(mode);
        }
        EXPECT_TRUE(l->rt.out.pulses);
      }
    }
  }
}

// Both types change in one push, in the same model or with a new one
TEST_F(RtAx12Bay, ToTheInternalModuleAndBack)
{
  startBay();
  runCrossfire(1);
  uint32_t offSince = 0, offMs = 0;
  const auto receiveAll = l->rt.afterStep;
  l->rt.afterStep = [&] {
    receiveAll();
    const StepModule* m = l->rt.out.modules;
    EXPECT_FALSE(m[INTERNAL].supply && m[BAY].supply);
    EXPECT_LE(m[INTERNAL].uarts + m[BAY].uarts, 1);
    if (m[INTERNAL].supply || m[BAY].supply) {
      if (offSince) offMs = l->line.now - offSince;
      offSince = 0;
    } else if (!offSince) {
      offSince = l->line.now;
    }
  };
  uint32_t last = 1;
  for (uint32_t modelId : {1, 1, 2, 1}) {
    SCOPED_TRACE(testing::Message() << active << " " << modelId);
    const bool isNew = modelId != last;
    last = modelId;
    offMs = 0;
    changeBay(modelId);
    EXPECT_TRUE(module().supply);
    EXPECT_EQ(module().uarts, 1);
    EXPECT_FALSE(l->rt.out.modules[INTERNAL + BAY - active].supply);
    if (isNew) {
      expectStart();
      EXPECT_GE(offMs, 200u);
    } else {
      const auto has = [](uint8_t type) {
        return [type](const Bytes& f) { return f[2] == type; };
      };
      const auto id = std::find_if(sent.begin(), sent.end(), has(CRSF_COMMAND));
      ASSERT_NE(id, sent.end());
      // In the bay only pings come before the ID of the model
      if (active == BAY) {
        EXPECT_TRUE(std::all_of(sent.begin(), id, has(CRSF_PING)));
      }
      EXPECT_EQ(sent.back()[2], CRSF_CHANNELS);
    }
    const int before = channelFrames;
    l->line.run(500);
    EXPECT_NEAR(channelFrames - before, 500000 / PERIOD_US, 5);
  }
}

TEST_F(RtAx12Bay, SoftwareInterrupt)
{
  start();
  l->rt.calls.push_back({TestCall::BOARD, AX12_SOFT_IRQ, 0, 0, {}});
  l->line.run(10);
  EXPECT_FALSE(l->rt.ended);
}

TEST_F(RtAx12Bay, BindDoesNotPass)
{
  startBay();
  runCrossfire();
  sent.clear();
  EXPECT_EQ(
      l->command(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, BAY, BIND}),
      STATUS_OK);
  l->line.run(200);
  ASSERT_EQ(sent.size(), 1u);
  EXPECT_EQ(sent[0][2], CRSF_CHANNELS);
  EXPECT_EQ(droppedFrames(), 1u);
  send(crossfireFrame(0xEE, CRSF_COMMAND, {0xEE, 0xEA, 0x10, 1, 0}));
  EXPECT_EQ(sent.size(), 1u);
  EXPECT_EQ(droppedFrames(), 2u);
}

// As a Lua script asks for it, and the answer
TEST_F(RtAx12Bay, ParameterOfTheModule)
{
  startBay();
  runCrossfire();
  EXPECT_EQ(l->command(CMD_SUBSCRIBE, SUB_TUN_TELEM_RX), STATUS_OK);
  sent.clear();
  const Bytes read = crossfireFrame(0xEE, CRSF_PARAMETER_READ,
                                    {0xEE, 0xEA, 1, 0});
  send(read);
  EXPECT_EQ(std::count(sent.begin(), sent.end(), read), 1);
  l->received.clear();
  const Bytes entry =
      crossfireFrame(0xEA, 0x2B, {0xEA, 0xEE, 1, 0, 0, 9, 'P', 0});
  l->rt.moduleRx[BAY] = entry;
  l->line.run(50);
  int answers = 0;
  for (const auto& r : l->all(MSG_TUN_TELEM_RX)) {
    EXPECT_EQ(r.msg.payload[0], BAY);
    const Bytes data(r.msg.payload, r.msg.payload + r.msg.len);
    // Without the address and the CRC
    answers += std::search(data.begin(), data.end(), entry.begin() + 2,
                           entry.end() - 1) != data.end();
  }
  EXPECT_EQ(answers, 1);
}

// ---- Multi module, only in the bay

struct RtAx12Multi : RtAx12Bay {
  enum { FRAME = 27, HEADER = 0, PROTOCOL = 1, SUB_TYPE = 2, FLAGS = 26 };
  enum { STATUS = 1, INPUT_SYNC = 8, RX_CHANNELS = 13 };  // MultiPacketTypes
  enum { SEND_BIND = 0x80, SEND_RANGE = 0x20 };
  enum { NO_TELEMETRY = 0x02, INVERTED = 0x08 };

  std::vector<Bytes> frames;

  void startMulti()
  {
    start();
    runMulti();
  }
  // Past the scan for its protocols, which it does not answer
  void runMulti()
  {
    l->rt.afterStep = [this] { receiveMulti(); };
    EXPECT_EQ(pushModule(BAY, MULTI), SYNC_OK);
    l->line.run(2900);
    EXPECT_EQ(frames.back()[PROTOCOL], 0);
    l->line.run(600);
    const auto isScan = [](const Bytes& f) { return !f[PROTOCOL]; };
    frames.erase(std::remove_if(frames.begin(), frames.end(), isScan),
                 frames.end());
  }
  void receiveMulti()
  {
    const Bytes& bytes = l->rt.moduleTx[BAY];
    unfinished.insert(unfinished.end(), bytes.begin(), bytes.end());
    for (; unfinished.size() >= FRAME;
         unfinished.erase(unfinished.begin(), unfinished.begin() + FRAME))
      frames.emplace_back(unfinished.begin(), unfinished.begin() + FRAME);
  }
  void answer(uint8_t type, const Bytes& data)
  {
    Bytes& rx = l->rt.moduleRx[BAY];
    rx = {'M', 'P', type, (uint8_t)data.size()};
    rx.insert(rx.end(), data.begin(), data.end());
    l->line.run(100);
  }
  // The last frame after a change of the mode of the module
  Bytes withMode(uint8_t mode)
  {
    EXPECT_EQ(l->command(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, BAY, mode}),
              STATUS_OK);
    l->line.run(100);
    return frames.back();
  }
  void expectRuns()
  {
    const StepModule* m = l->rt.out.modules;
    EXPECT_TRUE(m[BAY].supply);
    EXPECT_EQ(m[BAY].uarts, 2);
    EXPECT_EQ(m[BAY].baudrate, 100000u);
    EXPECT_FALSE(m[INTERNAL].supply);
    EXPECT_EQ(m[INTERNAL].uarts, 0);
  }
};

TEST_F(RtAx12Multi, Starts)
{
  start();
  l->images.set(FIELD_MODULE_ID, BAY, 7);
  runMulti();
  EXPECT_TRUE(l->rt.out.pulses);
  expectRuns();
  const size_t before = frames.size();
  l->line.run(1000);
  EXPECT_NEAR(frames.size() - before, 1000000 / PERIOD_US, 5);
  for (const Bytes& f : frames) {
    EXPECT_EQ(f[HEADER], 0x55);
    EXPECT_EQ(f[PROTOCOL], 1);
    EXPECT_EQ(f[SUB_TYPE], 7);
    EXPECT_EQ(f[FLAGS] & (NO_TELEMETRY | INVERTED), 0);
  }
  EXPECT_EQ(droppedFrames(), 0u);
}

TEST_F(RtAx12Multi, Telemetry)
{
  startMulti();
  EXPECT_EQ(ax12Data(l->read()).module.frames, 0u);
  answer(INPUT_SYNC, {7000 >> 8, 7000 & 0xFF, 0, 0, 0, 0});
  EXPECT_EQ(l->read().askedPeriodUs[BAY], 7000);
  answer(STATUS, {0x07, 1, 3, 4, 0});
  const RtModuleDiag diag = ax12Data(l->read()).module;
  EXPECT_EQ(diag.frames, 2u);
  EXPECT_EQ(diag.crcErrors, 0u);
  EXPECT_GT(diag.firstFrameMs, diag.supplyMs);
  EXPECT_GE(diag.gapUs, (uint32_t)PERIOD_US);
  EXPECT_LE(diag.gapUs, 2u * PERIOD_US);
}

// The answers and the bytes of a script pass the check of the frames
TEST_F(RtAx12Multi, ProtocolsAndBytesOfAScript)
{
  start();
  MultiModule multi(l->rt.moduleTx[BAY], l->rt.moduleRx[BAY]);
  l->rt.afterStep = [&] { multi.step(); };
  EXPECT_EQ(pushModule(BAY, MULTI), SYNC_OK);
  l->line.run(1000);
  EXPECT_EQ(multi.asked, Bytes({0xFF, 0, 1, 2, 3}));
  std::vector<Bytes> list;
  for (const auto& r : l->all(MSG_EV_MULTI_LIST))
    list.emplace_back(r.msg.payload + 1, r.msg.payload + r.msg.len);
  std::vector<Bytes> expected = multi.list;
  expected.push_back({0xFF});
  EXPECT_EQ(list, expected);
  const Bytes message = {BAY, 9, 8, 7};
  ASSERT_TRUE(l->ui.link.send(MSG_TUN_TELEM_TX, message.data(), 4));
  l->line.run(100);
  EXPECT_EQ(multi.additional(), std::vector<Bytes>({{9, 8, 7}}));
  EXPECT_EQ(droppedFrames(), 0u);
}

TEST_F(RtAx12Multi, BindAndRangeCheck)
{
  startMulti();
  EXPECT_EQ(withMode(RANGECHECK)[PROTOCOL], 1 | SEND_RANGE);
  EXPECT_EQ(withMode(0)[PROTOCOL], 1);
  EXPECT_EQ(withMode(BIND)[PROTOCOL], 1 | SEND_BIND);
  EXPECT_TRUE(l->all(MSG_EV_MODULE).empty());
  answer(STATUS, {0x0F, 1, 3, 4, 0});
  answer(STATUS, {0x07, 1, 3, 4, 0});
  const auto events = l->all(MSG_EV_MODULE);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(RtLink::as<EvModule>(events[0]).module, BAY);
  EXPECT_EQ(droppedFrames(), 0u);
}

TEST_F(RtAx12Multi, Failsafe)
{
  start();
  l->images.set(FIELD_FAILSAFE_MODE, BAY, 1);  // FAILSAFE_HOLD
  runMulti();
  EXPECT_EQ(std::count_if(frames.begin(), frames.end(),
                          [](const Bytes& f) { return f[HEADER] == 0x57; }),
            1);
  EXPECT_EQ(droppedFrames(), 0u);
}

TEST_F(RtAx12Multi, TrainerOfTheModule)
{
  start();
  l->images.calls.push_back({TestCall::TRAINER_MODE, 0, 0, TRAINER_MULTI, {}});
  l->rt.afterStep = [this] { receiveMulti(); };
  EXPECT_EQ(pushModule(BAY, MULTI), SYNC_OK);
  l->line.run(500);
  EXPECT_EQ(l->ui.slow.trainerState, 0);
  // Frames per second, RSSI, first channel, channels, 8 of 11 bits
  Bytes channels = {100, 100, 0, 8};
  channels.resize(4 + 11);
  answer(RX_CHANNELS, channels);
  l->line.run(500);
  EXPECT_NE(l->ui.slow.trainerState, 0);
}

TEST_F(RtAx12Multi, NoSupplyDuringAHold)
{
  start();
  l->rt.afterStep = [this] { receiveMulti(); };
  l->images.calls.push_back({TestCall::THROTTLE_WARNING, 0, 0, 1, {}});
  EXPECT_EQ(pushModule(BAY, MULTI), SYNC_OK);
  l->line.run(1000);
  EXPECT_EQ(l->rt.out.startupHold, HOLD_THROTTLE);
  expectRfOff(MULTI);
  EXPECT_TRUE(frames.empty());
  l->rt.in.analogs[TEST_THROTTLE_INPUT] = 200;
  l->line.run(500);
  expectRuns();
  EXPECT_FALSE(frames.empty());
}

// The module changes in the running model and with a new one
TEST_F(RtAx12Multi, ToCrossfireAndBack)
{
  startMulti();
  l->images.set(FIELD_CRSF_BAUDRATE, BAY, 3);
  for (int bay : {BAY, INTERNAL}) {
    for (uint32_t modelId : {TEST_MODEL_ID, TEST_MODEL_ID + 1}) {
      SCOPED_TRACE(testing::Message() << bay << " " << modelId);
      active = bay;
      onSince = 0;
      sent.clear();
      unfinished.clear();
      l->rt.afterStep = [this] {
        const StepModule* m = l->rt.out.modules;
        EXPECT_FALSE(m[INTERNAL].supply && m[BAY].supply);
        if (module().baudrate == 1870000u) receive();
      };
      EXPECT_EQ(pushModule(bay, TEST_CROSSFIRE, modelId), SYNC_OK);
      l->line.run(500 + BOOT_MS);
      EXPECT_TRUE(module().supply);
      EXPECT_EQ(module().uarts, 1);
      EXPECT_EQ(module().baudrate, 1870000u);
      EXPECT_FALSE(l->rt.out.modules[INTERNAL + BAY - bay].supply);
      EXPECT_EQ(l->rt.out.modules[INTERNAL + BAY - bay].uarts, 0);
      ASSERT_FALSE(sent.empty());
      EXPECT_EQ(sent.back()[2], CRSF_CHANNELS);

      frames.clear();
      unfinished.clear();
      l->rt.afterStep = [this] {
        const StepModule* m = l->rt.out.modules;
        EXPECT_FALSE(m[INTERNAL].supply && m[BAY].supply);
        if (m[BAY].baudrate == 100000) receiveMulti();
      };
      EXPECT_EQ(pushModule(BAY, MULTI, modelId), SYNC_OK);
      l->line.run(500);
      expectRuns();
      ASSERT_FALSE(frames.empty());
      EXPECT_EQ(frames.back()[HEADER], 0x55);
    }
  }
  EXPECT_EQ(droppedFrames(), 0u);
}

TEST_F(RtAx12Multi, OnlyItsFramesPass)
{
  startMulti();
  const auto dropped = [&](uint8_t header, uint8_t size) {
    const uint32_t before = droppedFrames();
    l->rt.calls.push_back({TestCall::BOARD, AX12_MULTI_FRAME, size, header, {}});
    l->line.run(1);
    return droppedFrames() - before;
  };
  for (int header = 0; header < 256; header++)
    EXPECT_EQ(dropped(header, 27), header < 0x54 || header > 0x57) << header;
  for (int size = 0; size < 50; size++)
    EXPECT_EQ(dropped(0x55, size), size < 27 || size > 36) << size;
}

// ---- Block in the port

TEST_F(RtAx12, OnlyFiveFramesPass)
{
  start();
  runCrossfire();
  uint32_t dropped = 0;
  const auto sendTunnel = [&](const Bytes& frame) {
    const Bytes payload = Bytes{INTERNAL} + frame;
    ASSERT_TRUE(
        l->ui.link.send(MSG_TUN_TELEM_TX, payload.data(), payload.size()));
    sent.clear();
    l->line.run(100);
  };
  // Bind, to the module and as the RT itself does it
  const Bytes bind = {0xEE, 0xEA, 0x10, 1, 0};
  // Parameters with a wrong length, another command, a new ID with one
  for (const Bytes& frame :
       {crossfireFrame(0xEE, CRSF_COMMAND, bind),
        crossfireFrame(0xEE, CRSF_PARAMETER_READ, {0xEE, 0xEA, 1}),
        crossfireFrame(0xEE, CRSF_PARAMETER_READ, {0xEE, 0xEA, 1, 0, 0}),
        crossfireFrame(0xEE, CRSF_PARAMETER_WRITE, {0xEE, 0xEA, 1}),
        crossfireFrame(0xEE, CRSF_COMMAND, {0xEE, 0xEA, 0x10, 6, 0, 0}),
        crossfireFrame(0xEE, CRSF_COMMAND, {0xEE, 0xEA, 0x11, 5, 0, 0}),
        crossfireFrame(0xEE, CRSF_COMMAND, {0xEE, 0xEA, 0x10, 5, 0}),
        crossfireFrame(0xEE, CRSF_CHANNELS, Bytes(40, 0)),
        crossfireFrame(0xEE, CRSF_PING, {0, 0xEA, 0})}) {
    sendTunnel(frame);
    for (const Bytes& other : sent)
      EXPECT_EQ(other[2], CRSF_CHANNELS) << (int)frame[2];
    EXPECT_EQ(droppedFrames(), ++dropped) << (int)frame[2];
  }
  // Not the same as the driver sends them: they have another address
  for (const Bytes& frame :
       {crossfireFrame(0xEE, CRSF_PING, {0, 0xEA}),
        crossfireFrame(0xEE, CRSF_PARAMETER_READ, {0xEE, 0xEA, 1, 0}),
        crossfireFrame(0xEE, CRSF_PARAMETER_WRITE, {0xEE, 0xEA, 1, 2}),
        crossfireFrame(0xEE, CRSF_PARAMETER_WRITE, {0xEE, 0xEA, 1, 2, 3}),
        crossfireFrame(0xEE, CRSF_COMMAND, {0xEE, 0xEA, 0x10, 5, 0, 0})}) {
    sendTunnel(frame);
    EXPECT_EQ(std::count(sent.begin(), sent.end(), frame), 1);
  }
  EXPECT_EQ(droppedFrames(), dropped);
}

// The tunnel refuses such frames itself, so this asks the block directly
TEST_F(RtAx12, DamagedFramesDoNotPass)
{
  start();
  const auto dropped = [&](const Bytes& frame) {
    TestCall call = {TestCall::BOARD, AX12_MODULE_FRAME, (uint8_t)frame.size(),
                     0, {}};
    std::copy(frame.begin(), frame.end(), call.text);
    const uint32_t before = droppedFrames();
    l->rt.calls.push_back(call);
    l->line.run(1);
    return droppedFrames() - before;
  };
  const Bytes id =
      crossfireFrame(0xC8, CRSF_COMMAND, {0xEE, 0xEA, 0x10, 5, 0, 0});
  EXPECT_EQ(dropped(id), 0u);
  EXPECT_EQ(dropped({}), 1u);
  for (size_t i = 0; i < id.size(); i++) {
    EXPECT_EQ(dropped(Bytes(id.begin(), id.begin() + i)), 1u) << i;
    Bytes wrong = id;
    wrong[i] ^= 1;
    EXPECT_EQ(dropped(wrong), 1u) << i;
  }
  Bytes longer = id;
  longer.push_back(0);
  EXPECT_EQ(dropped(longer), 1u);
}

TEST_F(RtAx12, BindDoesNotPass)
{
  start();
  runCrossfire();
  for (uint32_t i = 1; i <= 3; i++) {
    sent.clear();
    EXPECT_EQ(l->command(CmdSetModuleMode{CMD_SET_MODULE_MODE, 0, INTERNAL,
                                          BIND}),
              STATUS_OK);
    l->line.run(200);
    ASSERT_EQ(sent.size(), 1u);
    EXPECT_EQ(sent[0][2], CRSF_CHANNELS);
    EXPECT_EQ(droppedFrames(), i);
  }
}

// ---- Counters of the module port

struct RtAx12Diag : RtAx12 {
  RtModuleDiag diag() { return ax12Data(l->read()).module; }

  RtModuleDiag receive(const Bytes& bytes)
  {
    l->rt.moduleRx[INTERNAL] = bytes;
    l->line.run(20);
    return diag();
  }
};

static Bytes linkStatistics(uint8_t quality)
{
  return crossfireFrame(0xEA, 0x14, {90, 90, quality, 5, 0, 7, 3, 80, 99, 5});
}

TEST_F(RtAx12Diag, FramesAndCrcErrors)
{
  start();
  EXPECT_EQ(diag().frames, 0u);
  runCrossfire();
  RtModuleDiag last = diag();
  EXPECT_GE(last.frames, 2u);  // its period and the answer to the ping
  EXPECT_EQ(last.crcErrors, 0u);
  const Bytes good = linkStatistics(0);
  Bytes bad = good;
  bad.back() ^= 1;

  RtModuleDiag now = receive(good);
  EXPECT_EQ(now.frames, last.frames + 1);
  EXPECT_EQ(now.crcErrors, 0u);
  now = receive(bad);
  EXPECT_EQ(now.frames, last.frames + 1);
  EXPECT_EQ(now.crcErrors, 1u);
  // Two frames at once, one in two parts, and one after noise and a wrong one
  Bytes bytes = good;
  bytes.insert(bytes.end(), good.begin(), good.begin() + 5);
  receive(bytes);
  now = receive(Bytes(good.begin() + 5, good.end()));
  EXPECT_EQ(now.frames, last.frames + 3);
  bytes = {0x55, 0xEA, 0xFF, 0xC8, 0x00};
  bytes.insert(bytes.end(), bad.begin(), bad.end());
  bytes.insert(bytes.end(), good.begin(), good.end());
  now = receive(bytes);
  EXPECT_EQ(now.frames, last.frames + 4);
  EXPECT_EQ(now.crcErrors, 2u);
}

TEST_F(RtAx12Diag, HighestUplinkQuality)
{
  start();
  runCrossfire();
  EXPECT_EQ(diag().uplinkMax, 0u);
  EXPECT_EQ(receive(linkStatistics(100)).uplinkMax, 100u);
  Bytes bad = linkStatistics(50);
  bad.back() ^= 1;
  EXPECT_EQ(receive(bad).uplinkMax, 100u);
  EXPECT_EQ(receive(linkStatistics(40)).uplinkMax, 100u);
  EXPECT_EQ(receive(linkStatistics(0)).uplinkMax, 100u);
}

TEST_F(RtAx12Diag, TimesSinceTheStart)
{
  start();
  l->line.run(700);
  EXPECT_EQ(diag().supplyMs, 0u);
  startCrossfire();
  RtModuleDiag now = diag();
  EXPECT_GT(now.supplyMs, 700u);
  EXPECT_LT(now.supplyMs, l->line.now);
  EXPECT_EQ(now.firstFrameMs, 0u);
  l->line.run(BOOT_MS);
  now = diag();
  EXPECT_GE(now.firstFrameMs, now.supplyMs + BOOT_MS);
  EXPECT_LE(now.firstFrameMs, now.supplyMs + BOOT_MS + 20);
  // Only the first time counts
  EXPECT_EQ(pushModule(INTERNAL, NO_MODULE, 2), SYNC_OK);
  runCrossfire(1);
  EXPECT_EQ(diag().supplyMs, now.supplyMs);
  EXPECT_EQ(diag().firstFrameMs, now.firstFrameMs);
}

TEST_F(RtAx12Diag, LongestGapAndModelIds)
{
  start();
  startCrossfire();
  EXPECT_EQ(diag().modelIds, 0u);
  EXPECT_EQ(diag().gapUs, PERIOD_US);
  l->line.run(BOOT_MS);
  // The start of the module is not a gap
  const uint32_t ids = diag().modelIds;
  EXPECT_GE(ids, 1u);
  EXPECT_LE(diag().gapUs, 2u * PERIOD_US);
  l->line.run(1000);
  EXPECT_EQ(diag().modelIds, ids);

  // The mixer waits, and the longest gap stays
  l->rt.calls.push_back({TestCall::MIXER_PERIOD, 0, 0, 50, {}});
  l->line.run(200);
  l->rt.calls.push_back({TestCall::MIXER_PERIOD, 0, 0, PERIOD_US / 1000, {}});
  l->line.run(1000);
  EXPECT_NEAR(diag().gapUs, 50000, 1000);
  EXPECT_EQ(diag().modelIds, ids);

  // A model ID starts it again
  const Bytes id =
      Bytes{INTERNAL} +
      crossfireFrame(0xEE, CRSF_COMMAND, {0xEE, 0xEA, 0x10, 5, 0, 0});
  ASSERT_TRUE(l->ui.link.send(MSG_TUN_TELEM_TX, id.data(), id.size()));
  l->line.run(100);
  EXPECT_EQ(diag().modelIds, ids + 1);
  EXPECT_EQ(diag().gapUs, PERIOD_US);

  // It starts again with the supply
  EXPECT_EQ(pushModule(INTERNAL, NO_MODULE, 2), SYNC_OK);
  l->line.run(500);
  startCrossfire(1);
  EXPECT_LE(diag().gapUs, 2u * PERIOD_US);
}

// ---- Settings that Android hides

TEST_F(RtAx12, HiddenSettingsHaveNoEffect)
{
  constexpr int SERIAL_PORTS = 4;
  constexpr int SERIAL_BITS = 8;    // SERIAL_CONF_BITS_PER_PORT
  constexpr int SERIAL_MODES = 11;  // UART_MODE_COUNT
  start();
  l->images.set(FIELD_POWER_OFF, 0, 1);
  runCrossfire();
  const auto expectRuns = [&](int value) {
    const int before = channelFrames;
    l->line.run(300);  // the RT takes 5 images per second
    EXPECT_NEAR(channelFrames - before, 300000 / PERIOD_US, 2) << value;
    EXPECT_FALSE(l->rt.ended) << value;
    EXPECT_TRUE(l->rt.out.pulses) << value;
    EXPECT_EQ(l->rt.out.auxBaudrate, 0u) << value;
  };
  for (int mode = 0; mode < 5; mode++) {
    l->images.set(FIELD_USB_MODE, 0, mode);
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK) << mode;
    expectRuns(mode);
  }
  for (int mode = 0; mode < SERIAL_MODES; mode++) {
    uint32_t value = 0;
    for (int i = 0; i < SERIAL_PORTS; i++)
      value |= (uint32_t)mode << i * SERIAL_BITS;
    l->images.set(FIELD_SERIAL_PORT, 0, value);
    EXPECT_EQ(l->push(TARGET_RADIO), SYNC_OK) << mode;
    l->line.run(300);  // the modules start again
    expectRuns(mode);
  }
  l->line.run(130000);  // two minutes without a touch
  expectRuns(-1);
}

// Far away from the sticks of this radio: the RT does not know better
TEST_F(RtAx12, CalibrationOfTheUiStays)
{
  start();
  for (int i = 0; i < 4; i++) l->images.set(FIELD_CALIB_MID, i, 1300 + i);
  l->received.clear();
  pushAll();
  l->line.run(2000);
  const TestData data = l->read();
  for (int i = 0; i < 4; i++) {
    EXPECT_EQ(data.calib[i][0], 1300 + i);
    EXPECT_EQ(data.calib[i][1], testCalib(i).spanNeg);
    EXPECT_EQ(data.calib[i][2], testCalib(i).spanPos);
  }
  EXPECT_TRUE(l->rt.out.pulses);  // so the checksum is right
  EXPECT_TRUE(l->all(MSG_EV_CONFIG_PATCH).empty());
}

// ---- Start under the bootloader. SetUp() has also written the slots.

struct RtAx12Boot : RtAx12 {
  enum { ATTEMPTS = 0, RF_PINS = 8, SAFE_MS = 5000 };

  void SetUp() override
  {
    start();
    runCrossfire();
    l->line.run(SAFE_MS);
    ASSERT_TRUE(module().supply);
    ASSERT_GT(l->rt.out.flashOps, 0u);
  }

  Bytes stop()
  {
    EXPECT_FALSE(l->ui.slow.flashErr);
    l->rt.calls.push_back({TestCall::RESET, 0, 0, 0, {}});
    l->rt.step();
    l.reset();
    return RtMemory::read(memory.noInitPath);
  }
  void setNoInit(const Bytes& b)
  {
    l.reset();  // it writes the file, too
    RtMemory::write(memory.noInitPath, b);
  }

  static uint32_t word(const Bytes& b, size_t pos)
  {
    uint32_t value;
    memcpy(&value, &b.at(pos), sizeof(value));
    return value;
  }
  static void setPair(Bytes& b, size_t pos, uint32_t value)
  {
    const uint32_t pair[] = {value, ~value};
    memcpy(&b.at(pos), pair, sizeof(pair));
  }

  // The model of before, without a push. RF comes back by itself.
  void expectWarm()
  {
    l->line.run(500);
    EXPECT_EQ(summaryFlags(), 0);
    EXPECT_EQ(+l->ui.summary.modelId, TEST_MODEL_ID);
    EXPECT_TRUE(l->rt.out.pulses);
  }
  // Unlike after a push, the ID comes first. The module still starts and misses
  // it, so it has to come again after the first answer.
  void expectStartAfterReset()
  {
    std::vector<uint8_t> order;
    for (const Bytes& frame : sent)
      if (order.empty() || order.back() != frame[2]) order.push_back(frame[2]);
    EXPECT_EQ(order, (std::vector<uint8_t>{CRSF_COMMAND, CRSF_PING,
                                           CRSF_COMMAND, CRSF_CHANNELS}));
  }
  void expectNoModel()
  {
    for (int ms = 0; ms < 1000; ms++) {
      l->line.step();
      expectRfOff(ms);
    }
    EXPECT_EQ(summaryFlags(), SUMMARY_NO_RADIO | SUMMARY_NO_MODEL);
    EXPECT_FALSE(l->rt.out.pulses);
  }
};

TEST_F(RtAx12Boot, WarmStart)
{
  for (int cause : {STEP_WATCHDOG, STEP_SOFTWARE, STEP_PIN}) {
    SCOPED_TRACE(cause);
    stop();
    sent.clear();
    start(cause);
    EXPECT_EQ(l->ui.link.peer().resetCause, cause);
    expectWarm();
    l->line.run(BOOT_MS);
    EXPECT_TRUE(module().supply);
    expectStartAfterReset();
    l->line.run(SAFE_MS);
  }
}

TEST_F(RtAx12Boot, WatchdogWithTheBay)
{
  l->images.set(FIELD_CRSF_BAUDRATE, BAY, 3);
  changeBay(TEST_MODEL_ID + 1);
  EXPECT_TRUE(module().supply);
  l->line.run(SAFE_MS);
  EXPECT_EQ(word(stop(), RF_PINS), 1u << BAY);
  sent.clear();
  onSince = 0;
  start(STEP_WATCHDOG);
  l->line.run(500 + BOOT_MS);
  EXPECT_EQ(l->ui.link.peer().resetCause, STEP_WATCHDOG);
  EXPECT_TRUE(l->rt.out.pulses);
  EXPECT_TRUE(module().supply);
  EXPECT_EQ(module().baudrate, 1870000u);
  EXPECT_FALSE(l->rt.out.modules[INTERNAL].supply);
  expectStartAfterReset();
}

TEST_F(RtAx12Boot, ColdStart)
{
  const Bytes b = stop();
  eraseSlots();
  for (int cause : {STEP_POWER_ON, STEP_POWER_ON | STEP_WATCHDOG | STEP_PIN}) {
    SCOPED_TRACE(cause);
    setNoInit(b);
    start(cause);
    expectNoModel();
    EXPECT_EQ(word(stop(), ATTEMPTS), 1u);
  }
}

// Not known, so as a power-on. But the number of attempts goes on.
TEST_F(RtAx12Boot, NoResetFlag)
{
  Bytes b = stop();
  eraseSlots();
  setPair(b, RF_PINS, 0);
  for (uint32_t attempt = 1; attempt <= 3; attempt++) {
    SCOPED_TRACE(attempt);
    setPair(b, ATTEMPTS, attempt - 1);
    setNoInit(b);
    start(0);
    EXPECT_EQ(l->ui.link.peer().resetCause, STEP_POWER_ON);
    expectNoModel();
    const Bytes after = stop();
    EXPECT_EQ(word(after, ATTEMPTS), attempt);
    EXPECT_EQ(word(after, NOINIT_IGNORE) == 1, attempt == 3);
  }
}

// The same with the slots: the checks come before RF, unlike after a reset
TEST_F(RtAx12Boot, NoResetFlagWithAHold)
{
  start();
  l->images.calls.push_back({TestCall::THROTTLE_WARNING, 0, 0, 1, {}});
  l->rt.in.analogs[TEST_THROTTLE_INPUT] = 200;
  runCrossfire();
  l->line.run(SAFE_MS);
  EXPECT_TRUE(module().supply);
  for (int cause : {STEP_SOFTWARE, 0}) {
    SCOPED_TRACE(cause);
    stop();
    start(cause);
    l->line.run(1000);
    EXPECT_EQ(+l->rt.out.startupHold, cause ? 0 : HOLD_THROTTLE);
    EXPECT_EQ(+module().supply, cause != 0);
  }
}

// It belongs to one start, and counts more than the flags
TEST_F(RtAx12Boot, CauseFromABootloader)
{
  Bytes b = stop();
  setPair(b, NOINIT_CAUSE, STEP_SOFTWARE);
  setNoInit(b);
  start(STEP_POWER_ON);
  expectWarm();
  b = stop();
  EXPECT_NE(word(b, NOINIT_CAUSE), ~word(b, NOINIT_CAUSE + 4));

  setPair(b, NOINIT_CAUSE, STEP_POWER_ON);
  setNoInit(b);
  eraseSlots();
  start(STEP_SOFTWARE);
  expectNoModel();
  runCrossfire();
  stop();
  start(STEP_SOFTWARE);
  expectWarm();
}

TEST_F(RtAx12Boot, DamagedBlock)
{
  const Bytes good = stop();
  eraseSlots();
  for (size_t at : {NOINIT_MAGIC, NOINIT_BUILD_ID, NOINIT_HDR_CRC, NOINIT_MODEL,
                    NOINIT_RADIO + STEP_RADIO_SIZE - 1}) {
    SCOPED_TRACE(at);
    Bytes b = good;
    b[at] ^= 1;
    setNoInit(b);
    start(STEP_SOFTWARE);
    expectNoModel();
  }
  // Erased on purpose
  Bytes b = good;
  memset(&b.at(NOINIT_MAGIC), 0, 4);
  setNoInit(b);
  start(STEP_SOFTWARE);
  expectNoModel();
  // Contents of the RAM after a power-on
  uint32_t random = 1;
  for (uint8_t& byte : b) byte = (random = random * 1103515245 + 12345) >> 16;
  setNoInit(b);
  start(STEP_POWER_ON);
  expectNoModel();
  setNoInit(b);
  start(STEP_SOFTWARE);
  expectNoModel();
  EXPECT_EQ(word(stop(), ATTEMPTS), 1u);
}

TEST_F(RtAx12Boot, AttemptsWithRf)
{
  stop();
  for (uint32_t attempt = 1; attempt <= 7; attempt++) {
    SCOPED_TRACE(attempt);
    start(attempt % 2 ? STEP_WATCHDOG : STEP_SOFTWARE);
    if (attempt < 6)
      expectWarm();
    else
      expectNoModel();
    const Bytes b = stop();
    EXPECT_EQ(word(b, ATTEMPTS), attempt);
    EXPECT_EQ(word(b, RF_PINS), attempt < 6 ? 1u : 0u);
    EXPECT_EQ(word(b, NOINIT_IGNORE) == 1, attempt >= 6);
  }
  // The link works, and after 5 s the RT keeps its model again
  start(STEP_SOFTWARE);
  runCrossfire();
  EXPECT_TRUE(module().supply);
  l->line.run(SAFE_MS);
  const Bytes b = stop();
  EXPECT_EQ(word(b, ATTEMPTS), 0u);
  EXPECT_EQ(word(b, NOINIT_IGNORE), 0u);
  start(STEP_SOFTWARE);
  expectWarm();
}

TEST_F(RtAx12Boot, AttemptsWithoutRf)
{
  EXPECT_EQ(pushModule(INTERNAL, NO_MODULE), SYNC_OK);
  l->line.run(SAFE_MS);
  stop();
  for (uint32_t attempt = 1; attempt <= 7; attempt++) {
    SCOPED_TRACE(attempt);
    start(STEP_WATCHDOG);
    if (attempt < 3)
      expectWarm();
    else
      expectNoModel();
    expectRfOff(NO_MODULE);
    EXPECT_EQ(word(stop(), ATTEMPTS), attempt);
  }
}

// A long run in between, or a power-on: the number starts again
TEST_F(RtAx12Boot, AttemptsStartAgain)
{
  Bytes b = stop();
  eraseSlots();
  setPair(b, ATTEMPTS, 5);
  setNoInit(b);
  start(STEP_POWER_ON);
  expectNoModel();
  EXPECT_EQ(word(stop(), ATTEMPTS), 1u);
  b[ATTEMPTS + 4] ^= 1;  // no pair
  setNoInit(b);
  start(STEP_SOFTWARE);
  expectWarm();
  EXPECT_EQ(word(stop(), ATTEMPTS), 1u);
}

// ---- Slots in the flash

TEST_F(RtAx12Boot, ModelFromItsSlot)
{
  stop();
  sent.clear();
  start(STEP_POWER_ON);
  uint32_t offMs = 0;
  while (!module().supply && ++offMs < 1000) l->line.step();
  EXPECT_LT(offMs, 1000u);
  l->line.run(1500 + BOOT_MS);
  EXPECT_EQ(summaryFlags(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  EXPECT_EQ(+l->ui.summary.modelId, TEST_MODEL_ID);
  EXPECT_TRUE(l->rt.out.pulses);
  EXPECT_EQ(l->rt.out.flashOps, 0u);
  expectStartAfterReset();
}

// Inside the interval, so NONE is not written, but CRSF must not come back
TEST_F(RtAx12Boot, NoneAfterCrossfire)
{
  EXPECT_EQ(pushModule(INTERNAL, NO_MODULE, TEST_MODEL_ID + 1), SYNC_OK);
  l->line.run(100);
  stop();
  start(STEP_POWER_ON);
  for (int ms = 0; ms < 1000; ms++) {
    l->line.step();
    expectRfOff(ms);
  }
  EXPECT_EQ(summaryFlags(), SUMMARY_NO_MODEL | SUMMARY_FLASH_RADIO);
}

TEST_F(RtAx12Boot, ChannelsDuringAWrite)
{
  l->line.run(20000);  // the interval
  l->rt.calls.push_back({TestCall::FLASH, 20, 1, 0, {}});  // ms, about as the radio
  EXPECT_EQ(pushModule(INTERNAL, TEST_CROSSFIRE, TEST_MODEL_ID + 1), SYNC_OK);
  l->line.run(1900);
  const uint32_t ops = l->rt.out.flashOps;
  const int before = channelFrames;
  l->line.run(1000);
  EXPECT_GT(l->rt.out.flashOps, ops);
  EXPECT_NEAR(channelFrames - before, 1000000 / PERIOD_US, 3);
}

// ---- Firmware for the bootloader, and the heartbeats

struct RtAx12Match : RtAx12Boot {
  static constexpr uint32_t NEVER = UINT32_MAX;
  static constexpr uint32_t OTHER_MODEL = TEST_MODEL_ID + 1;
  enum { LEFT_VERTICAL = 1 };

  // The first frame of an update for the bootloader: a block at offset 0
  const Bytes block = {0xA6, 0x12, 0xC5, 0x04, 0x02, 0x01, 0, 0, 0,
                       0,    0,    0,    0,    0,    0,    0, 0, 0x29};
  RtDiag diag = {};  // after the last step

  void noUi()
  {
    l->line.startMs[UI_TO_RT] = NEVER;
    l->line.runUntil(3000, [this] { return !l->rt.out.uiLink; });
    ASSERT_FALSE(l->rt.out.uiLink);
  }
  void send(const Bytes& bytes)
  {
    l->line.pipe[UI_TO_RT].send(bytes.data(), bytes.size(),
                                l->line.now * 1000ull);
  }
  void step()
  {
    l->rt.calls.push_back({TestCall::READ, 0, 0, 0, {}});
    l->line.step();
    diag = ax12Data(l->rt.data).rt;
  }
  // The time until the reset, or limitMs
  uint32_t untilReset(uint32_t limitMs, uint32_t blockPeriodMs = NEVER)
  {
    uint32_t ms = 0;
    for (; ms < limitMs && !l->rt.ended; ms++) {
      if (ms % blockPeriodMs == 0) send(block);
      step();
    }
    return ms;
  }

  // Another model, and the UI goes before the RT writes it. Until the first
  // operation of the write.
  void startWrite(int eraseMs)
  {
    l->line.run(20000);  // the interval
    EXPECT_EQ(pushModule(INTERNAL, TEST_CROSSFIRE, OTHER_MODEL), SYNC_OK);
    noUi();
    l->rt.calls.push_back({TestCall::FLASH, 0, 1, eraseMs, {}});
    l->line.step();
    const uint32_t before = l->rt.out.flashOps;
    l->line.runUntil(4000, [&] { return l->rt.out.flashOps > before; });
    ASSERT_EQ(l->rt.out.flashOps, before + 1);
  }
};

TEST_F(RtAx12Match, Resets)
{
  noUi();
  EXPECT_LE(untilReset(2000), 400u);
  EXPECT_TRUE(l->rt.out.resetRequested);
  EXPECT_EQ(diag.matches, 1u);
  EXPECT_EQ(diag.matchReboots, 1u);
  EXPECT_EQ(diag.matchWriting, 0u);
  // As with the confirmed reboot, the model comes from its slot
  start(STEP_SOFTWARE);
  EXPECT_EQ(summaryFlags(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  EXPECT_EQ(+l->ui.summary.modelId, TEST_MODEL_ID);
}

TEST_F(RtAx12Match, OnlyWithTheStickUp)
{
  noUi();
  uint32_t matches = 0;
  for (int stick : {0, 563, 700, 750}) {
    l->rt.in.analogs[LEFT_VERTICAL] = stick;
    l->line.run(100);
    EXPECT_EQ(untilReset(1500), 1500u) << stick;
    EXPECT_EQ(diag.matches, ++matches) << stick;
    EXPECT_EQ(diag.matchReboots, 0u) << stick;
  }
  l->rt.in.analogs[LEFT_VERTICAL] = 760;
  l->line.run(100);
  EXPECT_LE(untilReset(1500), 400u);
  EXPECT_EQ(diag.matches, matches + 1);
  EXPECT_EQ(diag.matchReboots, 1u);
}

TEST_F(RtAx12Match, NotWithAUi)
{
  l->line.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  l->line.run(30);  // no frame of the UI inside of the block
  EXPECT_TRUE(l->rt.out.uiLink);
  EXPECT_EQ(untilReset(30), 30u);
  l->line.lose = nullptr;
  l->line.run(1500);
  EXPECT_FALSE(l->rt.ended);
  EXPECT_TRUE(l->rt.out.uiLink);
  step();
  EXPECT_EQ(diag.matches, 1u);
  EXPECT_EQ(diag.matchReboots, 0u);
}

TEST_F(RtAx12Match, NotWithAFrameOfTheUiInside)
{
  noUi();
  const UiHeartbeat h = {UI_RUNNING, 0, 1};
  uint8_t msg[MAX_MSG], wire[MAX_WIRE];
  const size_t len =
      l->ui.link.unreliable(MSG_UI_HEARTBEAT, &h, sizeof(h), msg);
  ASSERT_GT(len, 0u);
  const Bytes frame(wire, wire + encodeFrame(msg, len, wire));
  for (size_t i = 1; i <= block.size(); i++) {
    send(Bytes(block.begin(), block.begin() + i));
    send(frame);
    send(Bytes(block.begin() + i, block.end()));
    for (int ms = 0; ms < 10; ms++) step();
    EXPECT_EQ(diag.matches, i == block.size() ? 1u : 0u) << i;
  }
}

// The blocks come again, as an app sends them. The first one counts.
TEST_F(RtAx12Match, WaitsForAWrite)
{
  startWrite(150);
  const uint32_t ms = untilReset(3000, 500);
  EXPECT_GT(ms, 500u);
  EXPECT_LT(ms, 900u);
  EXPECT_EQ(diag.matches, 2u);
  EXPECT_EQ(diag.matchReboots, 1u);
  EXPECT_EQ(diag.matchWriting, 1u);
  start(STEP_SOFTWARE);
  EXPECT_EQ(summaryFlags(), SUMMARY_FLASH_RADIO | SUMMARY_FLASH_MODEL);
  EXPECT_EQ(+l->ui.summary.modelId, OTHER_MODEL);
}

// The old model is superseded and the new one is not complete
TEST_F(RtAx12Match, CutsOffALongWrite)
{
  startWrite(512);
  EXPECT_NEAR(untilReset(3000, 500), 955, 15);
  EXPECT_EQ(diag.matches, 2u);
  EXPECT_EQ(diag.matchReboots, 1u);
  EXPECT_EQ(diag.matchWriting, 1u);
  start(STEP_SOFTWARE);
  EXPECT_EQ(summaryFlags(), SUMMARY_FLASH_RADIO | SUMMARY_NO_MODEL);
  l->line.run(1000);
  expectRfOff(TEST_CROSSFIRE);
}

// ---- Requests of the original app

struct RtAx12Original : RtAx12Match {
  // The payload does not matter
  const Bytes info = bootFrame(0x0D, 0x04, 0x02, Bytes(12, 0));

  static Bytes bootFrame(uint8_t cmd, uint8_t src, uint8_t dst,
                     const Bytes& payload)
  {
    Bytes f = {0xA6, (uint8_t)(payload.size() + 6), cmd, src, dst};
    f.insert(f.end(), payload.begin(), payload.end());
    uint8_t crc = 0;
    for (size_t i = 1; i < f.size(); i++) {
      crc ^= f[i];
      for (int bit = 0; bit < 8; bit++) crc = crc >> 1 ^ (crc & 1 ? 0x8C : 0);
    }
    f.push_back(crc);
    return f;
  }
  // The made-up pages of rt-host, from 0x0803D800 on
  static uint8_t original(uint32_t i) { return i * 7 + i / 251; }

  // Sends a request and returns the frame that comes within 20 ms
  Bytes ask(const Bytes& request, bool uartIdle = true)
  {
    Bytes got;
    for (int ms = 0; ms < 20; ms++) {
      l->rt.step(ms ? Bytes() : request, uartIdle || ms > 5);
      const auto& tx = l->rt.tx;
      if (tx.empty() || tx[0] != 0xA6) continue;
      EXPECT_TRUE(got.empty()) << "a second answer";
      got.assign(tx.begin(), tx.end());
    }
    return got;
  }
  // Until the UART has nothing to send and the next frame is some time away
  void quiet()
  {
    for (int ms = 0, idle = 0; ms < 1000 && idle < 3; ms++) {
      l->rt.step();
      idle = l->rt.tx.empty() ? idle + 1 : 0;
    }
  }
};

TEST_F(RtAx12Original, Info)
{
  noUi();
  Bytes payload(0x60);
  for (size_t i = 0; i < payload.size(); i++) payload[i] = original(0x1000 + i);
  const uint8_t sysId[] = {0x26, 0x02, 0x23, 0};
  std::copy(sysId, sysId + 4, payload.begin());
  std::fill_n(payload.begin() + 0x0C, 4, 0);  // the pages have another one
  const Bytes expected = bootFrame(0x0D, 0x02, 0x04, payload);
  quiet();
  EXPECT_EQ(ask(info), expected);
  quiet();
  EXPECT_EQ(ask(bootFrame(0x0D, 0x04, 0x02, {})), expected);
  EXPECT_FALSE(l->rt.ended);
}

TEST_F(RtAx12Original, Configurations)
{
  noUi();
  quiet();
  Bytes payload(208);
  const uint8_t head[] = {2, 6, 0x4C, 0x03, 0x20, 0x03, 44, 0};  // 844, 800
  std::copy(head, head + 8, payload.begin());
  for (int i = 0; i < 44; i++) payload[8 + i] = original(800 + i);
  EXPECT_EQ(ask(bootFrame(0x10, 0x04, 0x02, {2, 6, 0, 0, 0x20, 0x03, 0, 0})),
            bootFrame(0x10, 0x02, 0x04, payload));
  quiet();
  payload.assign(208, 0);
  const uint8_t mixes[] = {2, 4, 0xF7, 0x01, 0x90, 0x01, 103, 0};  // 503, 400
  std::copy(mixes, mixes + 8, payload.begin());
  for (int i = 0; i < 103; i++) payload[8 + i] = original(0x800 + 400 + i);
  EXPECT_EQ(ask(bootFrame(0x10, 0x04, 0x02, {2, 4, 0, 0, 0x90, 0x01, 0, 0})),
            bootFrame(0x10, 0x02, 0x04, payload));
}

TEST_F(RtAx12Original, NotWithAUi)
{
  // No frame of the UI for some ms, but the RT still has its connection
  l->line.lose = [](Direction dir, uint8_t) { return dir == UI_TO_RT; };
  l->line.run(30);
  EXPECT_TRUE(l->rt.out.uiLink);
  EXPECT_EQ(ask(info), Bytes());
  EXPECT_TRUE(l->rt.out.uiLink);
}

// It is dropped and not sent later. The app asks again.
TEST_F(RtAx12Original, NotWhileTheUartSends)
{
  noUi();
  quiet();
  EXPECT_EQ(ask(info, false), Bytes());
  quiet();
  Bytes two = info;
  two.insert(two.end(), info.begin(), info.end());
  EXPECT_FALSE(ask(two).empty());  // ask() checks that there is only one
}

TEST_F(RtAx12Match, GapsOfTheUi)
{
  l->line.run(2000);
  step();
  EXPECT_NEAR(diag.heartbeatGapMs, 50, 3);
  EXPECT_NEAR(diag.loopGapMs, 50, 3);
  EXPECT_EQ(diag.linkResets, 0u);

  int lost = 0;
  l->line.lose = [&](Direction, uint8_t type) {
    return type == MSG_UI_HEARTBEAT && lost++ < 3;
  };
  l->line.run(1000);
  step();
  EXPECT_NEAR(diag.heartbeatGapMs, 200, 3);
  EXPECT_NEAR(diag.loopGapMs, 200, 3);

  l->ui.loopRuns = false;
  l->line.run(400);
  l->ui.loopRuns = true;
  l->line.run(1000);
  step();
  EXPECT_NEAR(diag.heartbeatGapMs, 200, 3);  // it stays
  EXPECT_NEAR(diag.loopGapMs, 400, 53);

  l->ui.cfg.bootId++;
  l->ui.start(l->line.now);
  l->line.run(500);
  step();
  EXPECT_EQ(diag.linkResets, 1u);
}
