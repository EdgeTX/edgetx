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

// The stepped scheduler that the RT program runs on

#include <gtest/gtest.h>

#include <string>

#include "os/async.h"
#include "os/sleep.h"
#include "os/task.h"
#include "os/time.h"
#include "os/timer.h"
#include "tasks.h"
#include "tests/rt_host/os_stepped.h"

// The scheduler cannot be set back, so each test runs in a process of its own
// that ends with the message EXPECT_EXIT looks for
#define EXPECT_LOG(statement, log) \
  EXPECT_EXIT({ statement; fprintf(stderr, "log: %s", events.c_str()); _exit(0); }, \
              testing::ExitedWithCode(0), log)

static std::string events;
static task_handle_t handles[3];
static mutex_handle_t mutex;
static timer_handle_t timer;

static void log(const char* what)
{
  events += what + std::to_string(time_get_ms()) + " ";
}

static void create(int i, task_func_t func, unsigned priority)
{
  task_create(&handles[i], func, "test", nullptr, 0, priority);
}

static void run(uint32_t ms)
{
  while (ms--) steppedRun();
}

static void mixer()
{
  for (;;) {
    log("mixer");
    sleep_ms(2);
  }
}

static void housekeeping()
{
  time_point_t next = time_point_now();
  for (;;) {
    log("house");
    sleep_until(&next, 2);
  }
}

static void timerCallback(timer_handle_t*) { log("timer"); }

TEST(RtStepped, HighestPriorityRunsFirst)
{
  EXPECT_LOG(
      {
        create(0, housekeeping, MENUS_TASK_PRIO);
        create(1, mixer, MIXER_TASK_PRIO);
        timer_create(&timer, timerCallback, "timer", 2, true);
        timer_start(&timer);
        run(4);
      },
      "log: mixer1 house1 timer2 mixer3 house3 timer4 $");
}

static void deferred(void*, uint32_t value)
{
  log(value ? "second" : "first");
}

static void caller()
{
  static volatile bool pending;
  if (!async_call(deferred, &pending, nullptr, 0)) log("refused");
  if (!async_call(deferred, &pending, nullptr, 0)) log("refused");
  async_call(deferred, nullptr, nullptr, 1);
  for (;;) sleep_ms(1);
}

TEST(RtStepped, AsyncCallsRunInTheTimerTask)
{
  EXPECT_LOG(
      {
        create(0, caller, MENUS_TASK_PRIO);
        run(2);
      },
      "log: refused1 first1 second1 $");
}

static void holder()
{
  mutex_lock(&mutex);
  log("holds");
  sleep_ms(3);
  log("frees");
  mutex_unlock(&mutex);
  for (;;) sleep_ms(1);
}

static void waiter()
{
  sleep_ms(1);
  if (!mutex_trylock(&mutex)) log("taken");
  mutex_lock(&mutex);
  log("got");
  for (;;) sleep_ms(1);
}

TEST(RtStepped, MutexBlocksWhileItsOwnerSleeps)
{
  EXPECT_LOG(
      {
        create(0, holder, 1);
        create(1, waiter, 2);
        run(6);
      },
      "log: holds1 taken2 frees4 got4 $");
}

static void sleepsSuspended()
{
  scheduler_suspend();
  scheduler_suspend();
  scheduler_resume();
  sleep_ms(1);
}

static void locksSuspended()
{
  scheduler_suspend();
  mutex_lock(&mutex);
}

static void locksTwice()
{
  mutex_lock(&mutex);
  mutex_lock(&mutex);
}

static void unlocksUnlocked() { mutex_unlock(&mutex); }

static void unlocksForeign()
{
  static task_handle_t owner;
  auto lock = [] {
    mutex_lock(&mutex);
    for (;;) sleep_ms(1);
  };
  task_create(&owner, lock, "owner", nullptr, 0, 2);
  sleep_ms(1);
  mutex_unlock(&mutex);
}

static void neverSleeps()
{
  for (volatile unsigned i = 0;;) i = i + 1;
}

TEST(RtStepped, FindsForbiddenCalls)
{
  auto runTask = [](task_func_t func) {
    create(0, func, 1);
    run(2);
  };
  EXPECT_EXIT(runTask(sleepsSuspended), testing::ExitedWithCode(3),
              "task test: sleeps while the scheduler is suspended");
  EXPECT_EXIT(runTask(locksSuspended), testing::ExitedWithCode(3),
              "task test: locks a mutex while the scheduler is suspended");
  EXPECT_EXIT(runTask(locksTwice), testing::ExitedWithCode(3),
              "task test: locks its own mutex again");
  for (task_func_t func : {unlocksUnlocked, unlocksForeign})
    EXPECT_EXIT(runTask(func), testing::ExitedWithCode(3),
                "task test: unlocks a mutex of another task");
}

TEST(RtStepped, FindsATaskThatNeverSleeps)
{
  EXPECT_EXIT(
      {
        create(0, neverSleeps, 1);
        run(1);
      },
      testing::ExitedWithCode(3), "task test: does not sleep");
}
