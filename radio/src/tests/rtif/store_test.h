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

#pragma once

// An RT that ends and starts again with the same memory

#include <memory>

#include "crossfire_modules.h"
#include "messages.h"
#include "rt_link.h"

using namespace rtif;

constexpr uint32_t MODEL_A = 0xA0A0;
constexpr uint32_t MODEL_B = 0xB0B0;
constexpr uint32_t MODEL_C = 0xC0C0;

struct StoreLink : RtLink {
  CrossfireModules modules{rt};

  explicit StoreLink(const RtMemory& memory, int cause,
                     const char* image = nullptr) :
      RtLink(image, &memory, cause)
  {
    images.calls = rt.calls;  // the types of the modules
    if (!image) rt.calls.clear();
  }

  void call(uint8_t type, uint8_t index = 0, uint8_t part = 0, int value = 0)
  {
    rt.calls.push_back({type, index, part, value, {}});
  }

  void weight(int value) { images.set(FIELD_MIX_WEIGHT, 3, value); }

  // A model that the validator refuses
  void breakModel(bool broken = true)
  {
    images.set(FIELD_TRIM_MODE, 2, broken ? 30 : 0);
  }

  bool rfOn() const { return rt.out.pulses; }
  bool untilRf(bool on, uint32_t limitMs = 1000)
  {
    line.runUntil(limitMs, [&] { return rfOn() == on || rt.ended; });
    return rfOn() == on;
  }

  // Up is not allowed with the image "checks"
  void setThrottle(bool up)
  {
    rt.in.analogs[TEST_THROTTLE_INPUT] = up ? 2048 : 0;
  }

  int framesIn(int module, uint32_t ms)
  {
    const int before = modules.channelFrames[module];
    line.run(ms);
    return modules.channelFrames[module] - before;
  }

  void toggle(uint8_t idx, bool on)
  {
    EXPECT_EQ(command(CmdStickyLs{CMD_STICKY_LS, 0, idx, on}), STATUS_OK);
    line.run(250);  // the timer task executes it
  }
};

struct StoreTest : testing::Test {
  RtMemory memory;
  std::unique_ptr<StoreLink> l;

  StoreLink& start(int cause, const char* image = nullptr)
  {
    l.reset();
    l = std::make_unique<StoreLink>(memory, cause, image);
    return *l;
  }

  // RF on with model A, from a UI
  StoreLink& startNew()
  {
    start(STEP_POWER_ON, "basic");
    l->connectUi();
    l->selectModel(MODEL_A);
    l->line.run(20);
    return *l;
  }

  // As a fault or CMD_REBOOT. Nothing of the next step is executed.
  void end()
  {
    if (l->rt.ended) return;
    l->call(TestCall::RESET);
    l->rt.step();
    EXPECT_TRUE(l->rt.ended);
  }

  StoreLink& restart(int cause = STEP_SOFTWARE)
  {
    end();
    return start(cause);
  }

  StoreLink& losePower() { return start(STEP_POWER_ON); }

  // RF goes on without an interruption. Runs the first steps.
  void expectFastPath()
  {
    StoreLink& s = *l;
    for (int ms = 0; ms < 100; ms++) {
      s.line.step();
      ASSERT_TRUE(s.rt.out.modules[1].supply) << ms;
    }
    EXPECT_TRUE(s.rfOn());
  }

  // Without images, modules and RF off. Runs the first steps.
  void expectEmptyStart()
  {
    StoreLink& s = *l;
    for (int ms = 0; ms < 1000; ms++) {
      s.line.step();
      ASSERT_FALSE(s.rt.out.modules[1].supply) << ms;
      ASSERT_FALSE(s.rfOn()) << ms;
    }
    EXPECT_EQ(flags(), SUMMARY_NO_RADIO | SUMMARY_NO_MODEL);
  }

  // The number of the active model, 0: none
  uint32_t model()
  {
    l->connect();
    l->line.runUntil(500, [&] { return l->ui.summary.imageCrc != 0; });
    EXPECT_NE(+l->ui.summary.imageCrc, 0u);
    return l->ui.summary.flags & SUMMARY_NO_MODEL ? 0
                                                  : +l->ui.summary.modelId;
  }
  int flags()
  {
    model();
    return l->ui.summary.flags;
  }

  // ---- Files

  using Bytes = std::vector<uint8_t>;

  Bytes noInit() const { return RtMemory::read(memory.noInitPath); }
  void setNoInit(const Bytes& bytes)
  {
    RtMemory::write(memory.noInitPath, bytes);
  }

  static uint32_t word(const Bytes& bytes, size_t pos)
  {
    uint32_t value;
    memcpy(&value, &bytes.at(pos), sizeof(value));
    return value;
  }
  static void setWord(Bytes& bytes, size_t pos, uint32_t value)
  {
    memcpy(&bytes.at(pos), &value, sizeof(value));
  }
  static void setPair(Bytes& bytes, size_t pos, uint32_t value)
  {
    setWord(bytes, pos, value);
    setWord(bytes, pos + 4, ~value);
  }
  static uint32_t crc(const Bytes& bytes, size_t from, size_t to)
  {
    return stubCrc32(&bytes.at(from), to - from);
  }
  static void correctImageCrc(Bytes& b)
  {
    setWord(b, NOINIT_IMAGE + 4,
            crc(b, NOINIT_IMAGE + 8, NOINIT_RADIO + STEP_RADIO_SIZE));
  }
  static void correctStateCrc(Bytes& b, int i)
  {
    const size_t s = NOINIT_STATE + i * NOINIT_STATE_SIZE;
    Bytes covered(&b[s], &b[s] + 8);
    covered.insert(covered.end(), &b[s] + 12, &b[s] + NOINIT_STATE_SIZE);
    setWord(b, s + 8, crc(covered, 0, covered.size()));
  }
};
