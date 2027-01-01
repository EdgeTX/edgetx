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

#include <vector>

#include "rt_process.h"

static std::vector<uint32_t> traceOfRun(uint32_t ms)
{
  RtProcess rt;
  std::vector<uint32_t> trace;
  while (ms--) {
    rt.in.analogs[0] = 2048 + ms % 1000;
    rt.step();
    trace.push_back(rt.out.trace);
  }
  return trace;
}

TEST(RtStart, RunsWithoutAModel)
{
  RtProcess rt;
  uint32_t trace = 0;
  for (int s = 0; s < 60; s++) {
    rt.run(1000);
    EXPECT_NE(rt.out.trace, trace);  // the tasks run
    EXPECT_FALSE(rt.out.resetRequested);
    EXPECT_FALSE(rt.out.pulses);
    EXPECT_FALSE(rt.out.modules[1].supply);
    trace = rt.out.trace;
  }
  for (uint8_t count : rt.out.patterns) EXPECT_EQ(count, 0);
}

// Blocks a task for ms, returns the time until the watchdog reset or 0
static uint32_t resetAfterBlock(const char* image, uint8_t task, int ms)
{
  RtProcess rt(image);
  rt.run(1000);
  rt.calls.push_back({TestCall::BLOCK_TASK, task, 0, ms, {}});
  for (uint32_t i = 1; i <= 2000; i++) {
    rt.step();
    if (rt.out.watchdogReset) return i;
  }
  return 0;
}

// The RT notices after 200 ms, the watchdog period is 500 ms
TEST(RtStart, BlockedTaskEndsInAReset)
{
  for (uint8_t task : {TestCall::TASK_TIMER, TestCall::TASK_HOUSEKEEPING}) {
    const uint32_t ms = resetAfterBlock("basic", task, 1000);
    EXPECT_GE(ms, 600u) << (int)task;
    EXPECT_LE(ms, 700u) << (int)task;
  }
}

TEST(RtStart, ShortDelaysAreNoReset)
{
  for (const char* image : {"basic", "uncalibrated"})
    for (uint8_t task : {TestCall::TASK_TIMER, TestCall::TASK_HOUSEKEEPING})
      EXPECT_EQ(resetAfterBlock(image, task, 150), 0u) << image << (int)task;
}

TEST(RtStart, TwoRunsAreTheSame)
{
  EXPECT_EQ(traceOfRun(5000), traceOfRun(5000));
}
