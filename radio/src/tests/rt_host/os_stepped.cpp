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

#include "tests/rt_host/os_stepped.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>

#include <algorithm>
#include <deque>
#include <map>
#include <memory>
#include <vector>

#include "os/async.h"
#include "os/sleep.h"
#include "os/task.h"
#include "os/time.h"
#include "os/timer.h"
#include "tasks.h"

#if defined(__SANITIZE_ADDRESS__)
#include <sanitizer/common_interface_defs.h>
#endif

#if !defined(TASK_STACK_SIZE)
#define TASK_STACK_SIZE (256 * 1024)
#endif
#define STEP_LIMIT_S 5

struct Task {
  ucontext_t context;
  std::unique_ptr<uint8_t[]> stack;
  task_func_t func;
  const char* name;
  unsigned priority;
  uint32_t wakeMs;
  uint32_t blockedMs;  // until this time
  mutex_handle_t* waitFor;
  bool ended;
};

static std::vector<std::unique_ptr<Task>> tasks;  // highest priority first
static std::map<mutex_handle_t*, Task*> locked;
static ucontext_t schedulerContext;
static Task* current;
static uint32_t nowMs;
static uint32_t trace = 2166136261;
static bool running;
static unsigned suspended;

// ---- Switch between the scheduler and a task

// ASan has to know which stack is in use
#if !defined(__SANITIZE_ADDRESS__)
static void __sanitizer_start_switch_fiber(void**, const void*, size_t) {}
static void __sanitizer_finish_switch_fiber(void*, const void**, size_t*) {}
#endif

static const void* schedulerStack;
static size_t schedulerStackSize;

static void toTask(Task& task)
{
  current = &task;
  for (const char* c = task.name; *c; c++) trace = (trace ^ *c) * 16777619;
  trace = (trace ^ nowMs) * 16777619;
  void* fakeStack = nullptr;
  __sanitizer_start_switch_fiber(&fakeStack, task.stack.get(), TASK_STACK_SIZE);
  swapcontext(&schedulerContext, &task.context);
  __sanitizer_finish_switch_fiber(fakeStack, nullptr, nullptr);
  current = nullptr;
}

static void toScheduler()
{
  void* fakeStack = nullptr;
  __sanitizer_start_switch_fiber(&fakeStack, schedulerStack, schedulerStackSize);
  swapcontext(&current->context, &schedulerContext);
  __sanitizer_finish_switch_fiber(fakeStack, &schedulerStack, &schedulerStackSize);
}

static void taskMain()
{
  __sanitizer_finish_switch_fiber(nullptr, &schedulerStack, &schedulerStackSize);
  current->func();
  current->ended = true;
  toScheduler();
}

static Task* newTask(task_func_t func, const char* name, unsigned priority)
{
  auto task = std::make_unique<Task>();
  task->stack = std::make_unique<uint8_t[]>(TASK_STACK_SIZE);
  task->func = func;
  task->name = name;
  task->priority = priority;
  getcontext(&task->context);
  task->context.uc_stack.ss_sp = task->stack.get();
  task->context.uc_stack.ss_size = TASK_STACK_SIZE;
  makecontext(&task->context, taskMain, 0);
  auto pos = std::find_if(tasks.begin(), tasks.end(), [&](auto& other) {
    return other->priority < priority;
  });
  return tasks.insert(pos, std::move(task))->get();
}

void steppedFail(const char* what)
{
  fprintf(stderr, "RT host, %u ms, task %s: %s\n", (unsigned)nowMs,
          current ? current->name : "none", what);
  _exit(3);
}

static void onAlarm(int) { steppedFail("does not sleep"); }

static bool ready(const Task& task)
{
  if (task.ended || nowMs < task.blockedMs) return false;
  if (task.waitFor) return !locked.count(task.waitFor);
  return task.wakeMs <= nowMs;
}

static Task* timers;
static void timerTask();

void steppedRun()
{
  if (!running) {
    running = true;
    signal(SIGALRM, onAlarm);
    timers = newTask(timerTask, "timer", TIMER_TASK_PRIO);
  }
  nowMs++;
  alarm(STEP_LIMIT_S);
  for (;;) {
    auto next = std::find_if(tasks.begin(), tasks.end(),
                             [](auto& task) { return ready(*task); });
    if (next == tasks.end()) break;
    toTask(**next);
  }
  alarm(0);
}

void steppedBlock(const char* name, uint32_t ms)
{
  for (auto& task : tasks)
    if (!strcmp(task->name, name)) {
      task->blockedMs = nowMs + 1 + ms;
      return;
    }
  steppedFail("blocks an unknown task");
}

uint32_t steppedTrace() { return trace; }

static void sleepUntilMs(uint32_t wakeMs)
{
  if (suspended) steppedFail("sleeps while the scheduler is suspended");
  current->wakeMs = wakeMs;
  toScheduler();
}

// ---- os/task.h

void task_create(task_handle_t* h, task_func_t func, const char* name, void*,
                 unsigned stack_size, unsigned priority)
{
  h->_stack_size = stack_size;
  newTask(func, name, priority);
}

unsigned task_get_stack_usage(task_handle_t*) { return 0; }
unsigned task_get_stack_size(task_handle_t* h) { return h->_stack_size * 4; }
int task_get_cpu_load() { return -1; }
bool task_running() { return true; }

bool scheduler_is_running() { return running; }

void scheduler_suspend()
{
  if (running) suspended++;
}

void scheduler_resume()
{
  if (!running) return;
  if (!suspended) steppedFail("resumes a scheduler that is not suspended");
  suspended--;
}

void mutex_create(mutex_handle_t*) {}

bool mutex_lock(mutex_handle_t* h)
{
  if (suspended) steppedFail("locks a mutex while the scheduler is suspended");
  if (locked.count(h)) {
    if (locked[h] == current) steppedFail("locks its own mutex again");
    current->waitFor = h;
    toScheduler();
    current->waitFor = nullptr;
  }
  locked[h] = current;
  return true;
}

bool mutex_trylock(mutex_handle_t* h)
{
  return locked.emplace(h, current).second;
}

void mutex_unlock(mutex_handle_t* h)
{
  if (!locked.count(h) || locked[h] != current)
    steppedFail("unlocks a mutex of another task");
  locked.erase(h);
}

// ---- os/sleep.h, os/time.h

static uint32_t toMs(time_point_t t)
{
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             t.time_since_epoch())
      .count();
}

void sleep_ms(uint32_t ms)
{
  if (ms) sleepUntilMs(nowMs + ms);
}

void sleep_until(time_point_t* tp, uint32_t ts_ms)
{
  *tp += std::chrono::milliseconds(ts_ms);
  if (toMs(*tp) > nowMs) sleepUntilMs(toMs(*tp));
}

uint32_t time_get_ms() { return nowMs; }

time_point_t time_point_now()
{
  return time_point_t(std::chrono::milliseconds(nowMs));
}

// ---- os/timer.h, os/async.h: both run in the timer task

struct AsyncCall {
  async_func_t func;
  void* param1;
  uint32_t param2;
};

static std::vector<timer_handle_t*> handles;
static std::deque<AsyncCall> calls;
static bool timersIdle;

static void wakeTimerTask()
{
  if (timersIdle) timers->wakeMs = nowMs;
}

static void timerTask()
{
  for (;;) {
    while (!calls.empty()) {
      AsyncCall call = calls.front();
      calls.pop_front();
      call.func(call.param1, call.param2);
    }
    for (size_t i = 0; i < handles.size(); i++) {
      timer_handle_t* t = handles[i];
      if (!t->active || toMs(t->next_trigger) > nowMs) continue;
      t->next_trigger += std::chrono::milliseconds(t->period);
      t->active = t->repeat;
      t->func(t);
    }
    if (!calls.empty()) continue;
    uint32_t next = UINT32_MAX;
    for (timer_handle_t* t : handles)
      if (t->active) next = std::min(next, toMs(t->next_trigger));
    timersIdle = true;
    sleepUntilMs(next);
    timersIdle = false;
  }
}

int timer_create(timer_handle_t* h, timer_func_t func, const char* name,
                 unsigned period, bool repeat)
{
  h->func = func;
  h->name = name;
  h->period = period;
  h->repeat = repeat;
  h->active = false;
  handles.push_back(h);
  return 0;
}

bool timer_is_created(timer_handle_t* h) { return h->func; }
bool timer_is_active(timer_handle_t* h) { return h->active; }

int timer_start(timer_handle_t* h)
{
  if (!h->func) return -1;
  h->next_trigger = time_point_now() + std::chrono::milliseconds(h->period);
  h->active = true;
  wakeTimerTask();
  return 0;
}

int timer_stop(timer_handle_t* h)
{
  h->active = false;
  return h->func ? 0 : -1;
}

int timer_set_period(timer_handle_t* h, unsigned period)
{
  h->period = period;
  return timer_start(h);
}

bool async_call(async_func_t func, volatile bool* excl_flag, void* param1,
                uint32_t param2)
{
  if (!running) {
    func(param1, param2);
    return true;
  }
  if (excl_flag && *excl_flag) return false;
  calls.push_back({func, param1, param2});
  if (excl_flag) *excl_flag = true;
  wakeTimerTask();
  return true;
}

bool async_call_isr(async_func_t func, volatile bool* excl_flag, void* param1,
                    uint32_t param2)
{
  return async_call(func, excl_flag, param1, param2);
}
