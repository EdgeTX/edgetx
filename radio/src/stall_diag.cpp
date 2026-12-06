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

#include "stall_diag.h"

#if defined(STALL_DIAG) && !defined(SIMU) && !defined(BOOT)

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <FreeRTOS/include/FreeRTOS.h>
#include <FreeRTOS/include/task.h>

#include "stm32_hal_ll.h"
#include "hal.h"
#include "mixer_scheduler.h"
#include "telemetry/telemetry.h"
#include "timers_driver.h"
#include "debug.h"
#include "ff.h"
#include "stamp.h"
#include "os/async.h"
#include "os/task.h"

#if !defined(STM32F4)
  #error "STALL_DIAG: memory ranges only defined for STM32F4"
#endif

#if configUSE_TRACE_FACILITY != 1 || configRECORD_STACK_HIGH_ADDRESS != 1
  #error "STALL_DIAG needs configUSE_TRACE_FACILITY and configRECORD_STACK_HIGH_ADDRESS"
#endif

// The timer task advances g_tmr10ms in per10ms() every 10 ms: when it has not
// moved for STALL_TIMEOUT_MS while the mixer still runs, the timer task is
// stalled. Long enough to never trip on legitimate SD card waits (FatFs lock
// timeout is 1 s, opening a log file in a large LOGS/ folder can take a while).
#define STALL_TIMEOUT_MS   5000
static uint32_t _stall_timeout_ms = STALL_TIMEOUT_MS;

void stallDiagSetTimeout(uint32_t ms)
{
  _stall_timeout_ms = ms < 1500 ? 1500 : ms;
}
// CPU usage per task is measured from this point to the capture
#define STALL_SNAPSHOT_MS  500

#define STALL_DIAG_MAGIC   0x4C4C5453  // "STLL"
#define STALL_DIAG_VERSION 5

#define STALL_REASON_TIMER_TASK     1
#define STALL_REASON_STACK_OVERFLOW 2

#define STALL_MAX_TASKS    7
#define STALL_MIXER_RUNS   64
#define STALL_SYNC_UPDATES 32
#define STALL_STACK_WORDS  40
#define STALL_QUEUE_WORDS  16

struct StallTask {
  char name[12];
  uint32_t handle;
  uint32_t state;           // eTaskState: 0 running, 1 ready, 2 blocked,
                            // 3 suspended, 4 deleted
  uint32_t prio_cur;        // may be inherited
  uint32_t prio_base;
  uint32_t cpu_us;          // run time over the observation window
  uint32_t stack_base;      // lowest address
  uint32_t stack_end;       // highest address (last word)
  uint32_t stack_free;      // high water mark, in words (0 = overflowed)
  uint32_t sp;              // saved top of stack (pxTopOfStack)
  uint32_t state_list;      // list holding the task (ready / delayed / ...)
  uint32_t event_list;      // list of the queue / mutex it waits on
  uint32_t exc_return;
  uint32_t r4_r11[8];
  uint32_t hw[8];           // r0 r1 r2 r3 r12 lr pc xpsr
  uint32_t frame_end;       // caller stack starts here
  uint32_t n_stack;
  uint32_t stack[STALL_STACK_WORDS];
  uint32_t queue_addr;      // event_list - 36 (Queue_t if waiting to receive)
  uint32_t queue[STALL_QUEUE_WORDS];
};

// SD card state at the capture: why does the SDIO stop answering?
struct StallSd {
  uint32_t sdio[13];  // POWER CLKCR ARG CMD RESPCMD RESP1 DTIMER DLEN DCTRL
                      // DCOUNT STA MASK FIFOCNT
  uint32_t dma[6];    // SD DMA stream CR NDTR PAR M0AR FCR, controller LISR
  uint32_t usart[4];  // telemetry (S.Port / external CRSF) USART SR CR1 CR3 BRR
  uint32_t hal[5];    // hsd State ErrorCode Context, ReadStatus WriteStatus
  StallDiagSdCounters counters;
};

// Mixer scheduling at the capture: did it run back to back, at what period?
struct StallMixer {
  uint32_t runs;            // mixer runs since boot
  uint32_t overruns;        // runs that ended with the next trigger pending
  uint32_t max_us;          // longest run
  uint32_t ring_next;       // next slot of ring[] to be written
  uint32_t ring[STALL_MIXER_RUNS][3];  // start_us,
                                       // duration_us << 16 | wait_us,
                                       // period_us << 16 | overrun << 15 |
                                       // calc_us
  uint32_t sched_period;    // getMixerSchedulerPeriod()
  uint32_t module_period[2];
  uint32_t tim[5];          // mixer scheduler timer ARR CNT SR DIER PSC
  uint32_t sync[4];         // external module sync: refreshRate, inputLag,
                            // currentLag, lastUpdate
  uint32_t notify;          // mixer task notification value (pending trigger)
};

// Module sync updates (lag reports) before the capture
struct StallSync {
  uint32_t count;           // updates since boot
  uint32_t ring_next;
  uint32_t ring[STALL_SYNC_UPDATES][3];  // us tick, rate << 16 | (u16)lag,
                                         // flags (1 mixer overloaded)
};

struct StallRecord {
  uint32_t magic;
  uint32_t version;
  uint32_t size;
  uint32_t reason;
  uint32_t uptime_ms;
  uint32_t tmr10ms;
  uint32_t stall_ms;
  uint32_t window_ms;
  uint32_t timer_cb;
  uint32_t timer_cb_enter_ms;
  uint32_t timer_cb_last;
  uint32_t async_fn;
  uint32_t async_enter_ms;
  uint32_t current_task;
  uint32_t overflow_task;
  char overflow_name[12];
  uint32_t icsr;
  uint32_t nvic_iser[3];
  uint32_t nvic_ispr[3];
  uint32_t n_tasks;
  StallTask tasks[STALL_MAX_TASKS];
  StallSd sd;
  StallMixer mixer;
  StallSync sync;
  uint32_t checksum;
};

static_assert(sizeof(StallRecord) <= 4096, "keep in the reserved 4 KB");

// Top 4 KB of the main SRAM (see stm32f429_sdram/extra_sections.ld): not
// cleared at boot, and used neither by the firmware nor by the bootloader
static StallRecord _rec __attribute__((section(".stall_diag"), used));

volatile uint32_t stallDiagTimerCb = 0;
volatile uint32_t stallDiagTimerCbEnter = 0;
volatile uint32_t stallDiagTimerCbLast = 0;
volatile uint32_t stallDiagAsyncFn = 0;
volatile uint32_t stallDiagAsyncEnter = 0;

uint32_t stallDiagNowMs() { return timersGetMsTick(); }

StallDiagSdCounters stallDiagSd;

void stallDiagSdError(uint32_t where, uint32_t code, uint32_t sector)
{
  stallDiagSd.last_err_ms = timersGetMsTick();
  stallDiagSd.last_err_code = code;
  stallDiagSd.last_err_where = where;
  stallDiagSd.last_err_sector = sector;
}

static void _capture_sd(StallSd& sd)
{
#if defined(SDIO)
  const uint32_t sdio[13] = {
      SDIO->POWER, SDIO->CLKCR,  SDIO->ARG,   SDIO->CMD, SDIO->RESPCMD,
      SDIO->RESP1, SDIO->DTIMER, SDIO->DLEN,  SDIO->DCTRL, SDIO->DCOUNT,
      SDIO->STA,   SDIO->MASK,   SDIO->FIFOCNT};
  memcpy(sd.sdio, sdio, sizeof(sdio));
#endif
#if defined(SD_SDIO_DMA_STREAM)
  sd.dma[0] = SD_SDIO_DMA_STREAM->CR;
  sd.dma[1] = SD_SDIO_DMA_STREAM->NDTR;
  sd.dma[2] = SD_SDIO_DMA_STREAM->PAR;
  sd.dma[3] = SD_SDIO_DMA_STREAM->M0AR;
  sd.dma[4] = SD_SDIO_DMA_STREAM->FCR;
  sd.dma[5] = SD_SDIO_DMA->LISR;
#endif
#if defined(TELEMETRY_USART)
  sd.usart[0] = TELEMETRY_USART->SR;
  sd.usart[1] = TELEMETRY_USART->CR1;
  sd.usart[2] = TELEMETRY_USART->CR3;
  sd.usart[3] = TELEMETRY_USART->BRR;
#endif
  stallDiagSdHal(sd.hal);
  sd.counters = stallDiagSd;
}

//
// Mixer runs
//

static uint32_t _mixer_ring[STALL_MIXER_RUNS][3];
static uint32_t _mixer_ring_next = 0;
static uint32_t _mixer_runs = 0;
static uint32_t _mixer_overruns = 0;
static uint32_t _mixer_max_us = 0;
static uint32_t _mixer_prev_end = 0;

static inline uint32_t _sat16(uint32_t v) { return v > 0xFFFF ? 0xFFFF : v; }

void stallDiagMixerRun(uint32_t start_us, uint32_t duration_us,
                       uint32_t calc_us)
{
  // trigger already given again (the next run starts right away), or a period
  // boundary passed during the run (skipped when the trigger is re-armed)
  bool overrun = ulTaskNotifyValueClear(nullptr, 0) != 0;
#if defined(MIXER_SCHEDULER_TIMER)
  if (MIXER_SCHEDULER_TIMER->SR & TIM_SR_UIF) overrun = true;
#endif
  uint32_t wait_us = _mixer_runs ? start_us - _mixer_prev_end : 0;
  _mixer_prev_end = start_us + duration_us;

  uint32_t* e = _mixer_ring[_mixer_ring_next];
  e[0] = start_us;
  e[1] = _sat16(duration_us) << 16 | _sat16(wait_us);
#if defined(MIXER_SCHEDULER_TIMER)
  uint32_t period = MIXER_SCHEDULER_TIMER->ARR + 1;
#else
  uint32_t period = 0;
#endif
  e[2] = _sat16(period) << 16 | (overrun ? 0x8000 : 0) |
         (calc_us > 0x7FFF ? 0x7FFF : calc_us);
  _mixer_ring_next = (_mixer_ring_next + 1) % STALL_MIXER_RUNS;

  _mixer_runs++;
  if (overrun) _mixer_overruns++;
  if (duration_us > _mixer_max_us) _mixer_max_us = duration_us;
}

static void _capture_mixer(StallMixer& m)
{
  m.runs = _mixer_runs;
  m.overruns = _mixer_overruns;
  m.max_us = _mixer_max_us;
  m.ring_next = _mixer_ring_next;
  memcpy(m.ring, _mixer_ring, sizeof(m.ring));
  m.sched_period = getMixerSchedulerPeriod();
  m.module_period[0] = mixerSchedulerGetPeriod(0);
  m.module_period[1] = mixerSchedulerGetPeriod(1);
#if defined(MIXER_SCHEDULER_TIMER)
  m.tim[0] = MIXER_SCHEDULER_TIMER->ARR;
  m.tim[1] = MIXER_SCHEDULER_TIMER->CNT;
  m.tim[2] = MIXER_SCHEDULER_TIMER->SR;
  m.tim[3] = MIXER_SCHEDULER_TIMER->DIER;
  m.tim[4] = MIXER_SCHEDULER_TIMER->PSC;
#endif
#if defined(HARDWARE_EXTERNAL_MODULE)
  ModuleSyncStatus& s = getModuleSyncStatus(EXTERNAL_MODULE);
  m.sync[0] = s.refreshRate;
  m.sync[1] = (uint32_t)(int32_t)s.inputLag;
  m.sync[2] = (uint32_t)(int32_t)s.currentLag;
  m.sync[3] = s.lastUpdate;
#endif
}

//
// Module sync updates
//

static uint32_t _sync_ring[STALL_SYNC_UPDATES][3];
static uint32_t _sync_ring_next = 0;
static uint32_t _sync_count = 0;

void stallDiagSyncUpdate(uint16_t rate, int16_t lag)
{
  uint32_t* e = _sync_ring[_sync_ring_next];
  e[0] = timersGetUsTick();
  e[1] = (uint32_t)rate << 16 | (uint16_t)lag;
  e[2] = mixerSchedulerIsOverloaded() ? 1 : 0;
  _sync_ring_next = (_sync_ring_next + 1) % STALL_SYNC_UPDATES;
  _sync_count++;
}

static void _capture_sync(StallSync& s)
{
  s.count = _sync_count;
  s.ring_next = _sync_ring_next;
  memcpy(s.ring, _sync_ring, sizeof(s.ring));
}

void stallDiagSyncPrint(void (*print)(const char* fmt, ...))
{
  print("sync count=%lu now=%lu\r\n", _sync_count, timersGetUsTick());
  for (uint32_t i = 0; i < STALL_SYNC_UPDATES; i++) {
    const uint32_t* e = _sync_ring[(_sync_ring_next + i) % STALL_SYNC_UPDATES];
    if (!e[0]) continue;
    print("sync t=%lu rate=%lu lag=%d ovl=%lu\r\n", e[0], e[1] >> 16,
          (int)(int16_t)(e[1] & 0xFFFF), e[2]);
  }
}

void stallDiagMixerPrint(void (*print)(const char* fmt, ...))
{
  print("mixer runs=%lu overruns=%lu max_us=%lu", _mixer_runs,
        _mixer_overruns, _mixer_max_us);
  print(" period=%u", getMixerSchedulerPeriod());
#if defined(HARDWARE_EXTERNAL_MODULE)
  ModuleSyncStatus& s = getModuleSyncStatus(EXTERNAL_MODULE);
  print(" sync_rate=%u sync_lag=%d cur_lag=%d", s.refreshRate,
        (int)s.inputLag, (int)s.currentLag);
#endif
  print("\r\n");
}

static const char* const _sd_counter_names[] = {
    "reads",         "read_hal_err",  "read_timeout",  "writes",
    "write_hal_err", "write_timeout", "state_timeout", "state_error",
    "error_cb",      "syncs",         "read_max_ms",   "write_max_ms",
    "sync_max_ms",   "last_err_ms",   "last_err_code", "last_err_where",
    "last_err_sector"};

static_assert(sizeof(_sd_counter_names) / sizeof(_sd_counter_names[0]) ==
                  sizeof(StallDiagSdCounters) / 4,
              "one name per counter");

void stallDiagSdPrint(void (*print)(const char* fmt, ...))
{
  StallDiagSdCounters c = stallDiagSd;
  const uint32_t* w = (const uint32_t*)&c;
  print("sd");
  for (unsigned i = 0; i < sizeof(c) / 4; i++)
    print(" %s=%lu", _sd_counter_names[i], w[i]);
  uint32_t hal[5];
  stallDiagSdHal(hal);
  print(" hal_state=%lu hal_error=%lx", hal[0], hal[1]);
#if defined(SDIO)
  print(" sta=%lx", SDIO->STA);
#endif
  print("\r\n");
}

static uint32_t _checksum(const StallRecord* r)
{
  const uint32_t* p = (const uint32_t*)r;
  uint32_t n = offsetof(StallRecord, checksum) / 4;
  uint32_t sum = 0x12345678;
  for (uint32_t i = 0; i < n; i++) sum = (sum << 5 | sum >> 27) ^ p[i];
  return sum;
}

static bool _valid(uint32_t addr, uint32_t len)
{
  if (addr & 3) return false;
  auto in = [=](uint32_t start, uint32_t size) {
    return addr >= start && len <= size && addr - start <= size - len;
  };
  return in(0x10000000, 64 * 1024) ||    // CCM
         in(0x20000000, 192 * 1024) ||   // SRAM
         in(0xD0000000, 8 * 1024 * 1024); // SDRAM
}

static void _commit_and_reset()
{
  _rec.magic = STALL_DIAG_MAGIC;
  _rec.version = STALL_DIAG_VERSION;
  _rec.size = sizeof(StallRecord);
  _rec.checksum = _checksum(&_rec);
  __DSB();

  // With a debugger attached, stop here instead: the live state is worth
  // more than the record (continue from the debugger to reset)
  if (CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk) {
    __asm volatile("bkpt 0x5D");
  }

  NVIC_SystemReset();
}

static void _fill_header(uint32_t reason)
{
  memset(&_rec, 0, sizeof(_rec));
  _rec.reason = reason;
  _rec.uptime_ms = timersGetMsTick();
  _rec.tmr10ms = g_tmr10ms;
  _rec.timer_cb = stallDiagTimerCb;
  _rec.timer_cb_enter_ms = stallDiagTimerCbEnter;
  _rec.timer_cb_last = stallDiagTimerCbLast;
  _rec.async_fn = stallDiagAsyncFn;
  _rec.async_enter_ms = stallDiagAsyncEnter;
  _rec.current_task = (uint32_t)xTaskGetCurrentTaskHandle();
  _rec.icsr = SCB->ICSR;
  for (int i = 0; i < 3; i++) {
    _rec.nvic_iser[i] = NVIC->ISER[i];
    _rec.nvic_ispr[i] = NVIC->ISPR[i];
  }
  _capture_sd(_rec.sd);
}

static void _capture_task(StallTask& t, const TaskStatus_t& s,
                          uint32_t cpu_us)
{
  strncpy(t.name, s.pcTaskName, sizeof(t.name) - 1);
  t.handle = (uint32_t)s.xHandle;
  t.state = s.eCurrentState;
  t.prio_cur = s.uxCurrentPriority;
  t.prio_base = s.uxBasePriority;
  t.cpu_us = cpu_us;
  t.stack_base = (uint32_t)s.pxStackBase;
  t.stack_end = (uint32_t)s.pxEndOfStack;
  t.stack_free = s.usStackHighWaterMark;

  auto tcb = (const StaticTask_t*)s.xHandle;
  t.state_list = (uint32_t)tcb->xDummy3[0].pvDummy3[3];
  t.event_list = (uint32_t)tcb->xDummy3[1].pvDummy3[3];

  if (t.event_list && _valid(t.event_list - 36, STALL_QUEUE_WORDS * 4)) {
    t.queue_addr = t.event_list - 36;
    memcpy(t.queue, (const void*)t.queue_addr, sizeof(t.queue));
  }

  // The running task (the mixer) has no saved context
  if (s.eCurrentState == eRunning) return;

  // Context saved by xPortPendSVHandler (ARM_CM4F port): r4-r11, EXC_RETURN,
  // s16-s31 if the task used the FPU, then the exception frame
  uint32_t sp = (uint32_t)tcb->pxDummy1;
  t.sp = sp;
  if (!_valid(sp, 9 * 4)) return;
  memcpy(t.r4_r11, (const void*)sp, sizeof(t.r4_r11));
  t.exc_return = ((const uint32_t*)sp)[8];
  bool fpu = !(t.exc_return & 0x10);
  sp += 9 * 4;
  if (fpu) sp += 16 * 4;

  if (!_valid(sp, 8 * 4)) return;
  memcpy(t.hw, (const void*)sp, sizeof(t.hw));
  sp += 8 * 4;
  if (fpu) sp += 18 * 4;               // s0-s15, FPSCR, reserved
  if (t.hw[7] & (1 << 9)) sp += 4;     // stack re-alignment
  t.frame_end = sp;

  if (t.stack_end < sp) return;
  uint32_t avail = (t.stack_end + 4 - sp) / 4;
  uint32_t n = avail < STALL_STACK_WORDS ? avail : STALL_STACK_WORDS;
  if (n && _valid(sp, n * 4)) {
    memcpy(t.stack, (const void*)sp, n * 4);
    t.n_stack = n;
  }
}

struct RunTime {
  uint32_t handle;
  uint32_t counter;
};

static TaskStatus_t _status[STALL_MAX_TASKS];
static RunTime _snapshot[STALL_MAX_TASKS];
static uint32_t _snapshot_n = 0;
static uint32_t _snapshot_ms = 0;

static void _take_snapshot()
{
  vTaskSuspendAll();
  UBaseType_t n = uxTaskGetSystemState(_status, STALL_MAX_TASKS, nullptr);
  for (UBaseType_t i = 0; i < n; i++) {
    _snapshot[i].handle = (uint32_t)_status[i].xHandle;
    _snapshot[i].counter = _status[i].ulRunTimeCounter;
  }
  _snapshot_n = n;
  _snapshot_ms = timersGetMsTick();
  xTaskResumeAll();
}

static uint32_t _cpu_since_snapshot(const TaskStatus_t& s)
{
  for (uint32_t i = 0; i < _snapshot_n; i++) {
    if (_snapshot[i].handle == (uint32_t)s.xHandle)
      return s.ulRunTimeCounter - _snapshot[i].counter;
  }
  return 0xFFFFFFFF;
}

static void _capture_stall(uint32_t stall_ms)
{
  vTaskSuspendAll();

  _fill_header(STALL_REASON_TIMER_TASK);
  _rec.stall_ms = stall_ms;
  _rec.window_ms = timersGetMsTick() - _snapshot_ms;

  UBaseType_t n = uxTaskGetSystemState(_status, STALL_MAX_TASKS, nullptr);
  for (UBaseType_t i = 0; i < n; i++) {
    _capture_task(_rec.tasks[i], _status[i], _cpu_since_snapshot(_status[i]));
  }
  _rec.n_tasks = n;

  _capture_mixer(_rec.mixer);
  _capture_sync(_rec.sync);
  _rec.mixer.notify = ulTaskNotifyValueClear(nullptr, 0);

  _commit_and_reset();
}

void stallDiagCheck()
{
  static uint32_t last_tmr = 0;
  static uint32_t last_change_ms = 0;
  static bool snapshot_taken = false;

  uint32_t now = timersGetMsTick();
  uint32_t tmr = g_tmr10ms;

  if (tmr != last_tmr || last_change_ms == 0) {
    last_tmr = tmr;
    last_change_ms = now ? now : 1;
    snapshot_taken = false;
    return;
  }

  uint32_t age = now - last_change_ms;
  if (!snapshot_taken && age >= STALL_SNAPSHOT_MS) {
    _take_snapshot();
    snapshot_taken = true;
  }

  if (age >= _stall_timeout_ms) {
    _capture_stall(age);
  }
}

// configCHECK_FOR_STACK_OVERFLOW == 2: called from the context switch (PendSV)
// when the last 16 bytes of the outgoing task's stack were overwritten. No
// kernel calls here, just the name and the reset.
extern "C" void vApplicationStackOverflowHook(TaskHandle_t xTask,
                                              char* pcTaskName)
{
  _fill_header(STALL_REASON_STACK_OVERFLOW);
  _rec.overflow_task = (uint32_t)xTask;
  if (pcTaskName)
    strncpy(_rec.overflow_name, pcTaskName, sizeof(_rec.overflow_name) - 1);
  _commit_and_reset();
}

//
// Self-test (CLI "stalldiag"): stall the timer task on purpose to check the
// whole chain (detection, capture, reset, report, decoding)
//

static void _test_spin(void*, uint32_t)
{
  STALL_DIAG_ASYNC_FN(_test_spin);
  for (;;) __NOP();
}

static mutex_handle_t _test_mutex;

static void _test_lock(void*, uint32_t)
{
  STALL_DIAG_ASYNC_FN(_test_lock);
  mutex_lock(&_test_mutex);
}

const char* stallDiagTest(const char* mode)
{
  if (!strcmp(mode, "spin")) {
    // ready but never leaves a busy loop: starves the menus and idle tasks
    async_call(_test_spin, nullptr, nullptr, 0);
    return "timer task spinning, reset in ~5 s";
  }
  if (!strcmp(mode, "mutex")) {
    // blocked on a mutex the calling (CLI) task keeps
    mutex_create(&_test_mutex);
    mutex_lock(&_test_mutex);
    async_call(_test_lock, nullptr, nullptr, 0);
    return "timer task blocked on a mutex held by the CLI task, reset in ~5 s";
  }
  return "usage: stalldiag spin|mutex|sd|mixer|sync|timeout";
}

//
// Boot-time report
//

static FIL _file;

static void _out(const char* fmt, ...)
{
  char buf[200];
  va_list ap;
  va_start(ap, fmt);
  int len = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (len <= 0) return;
  if (len >= (int)sizeof(buf)) len = sizeof(buf) - 1;
  UINT written;
  f_write(&_file, buf, len, &written);
}

static void _out_words(const char* label, uint32_t addr, const uint32_t* w,
                       uint32_t n)
{
  for (uint32_t i = 0; i < n; i += 8) {
    _out("  %s@%08lx:", label, addr + i * 4);
    for (uint32_t j = i; j < n && j < i + 8; j++) _out(" %08lx", w[j]);
    _out("\n");
  }
}

void stallDiagReport()
{
  if (_rec.magic != STALL_DIAG_MAGIC) return;

  bool valid = _rec.version == STALL_DIAG_VERSION &&
               _rec.size == sizeof(StallRecord) &&
               _rec.checksum == _checksum(&_rec);
  _rec.magic = 0;
  if (!valid) return;

  TRACE("stall diagnostic: reason %lu, writing /stall-diag.txt", _rec.reason);

  if (f_open(&_file, "/stall-diag.txt", FA_OPEN_APPEND | FA_WRITE) != FR_OK)
    return;

  _out("=== EdgeTX stall diagnostic v%d ===\n", STALL_DIAG_VERSION);
  _out("firmware: %s %s (%s %s)\n", VERSION, GIT_STR, DATE, TIME);
  _out("reason: %s\n", _rec.reason == STALL_REASON_TIMER_TASK
                           ? "timer-task-stall"
                           : "stack-overflow");
  _out("uptime_ms: %lu\n", _rec.uptime_ms);
  _out("tmr10ms: %lu\n", _rec.tmr10ms);
  _out("stall_ms: %lu\n", _rec.stall_ms);
  _out("window_ms: %lu\n", _rec.window_ms);
  _out("timer_cb: %08lx enter_ms %lu\n", _rec.timer_cb,
       _rec.timer_cb_enter_ms);
  _out("timer_cb_last: %08lx\n", _rec.timer_cb_last);
  _out("async_fn: %08lx enter_ms %lu\n", _rec.async_fn, _rec.async_enter_ms);
  _out("current_task: %08lx\n", _rec.current_task);
  if (_rec.reason == STALL_REASON_STACK_OVERFLOW) {
    _out("overflow_task: %08lx %s\n", _rec.overflow_task, _rec.overflow_name);
  }
  _out("icsr: %08lx\n", _rec.icsr);
  _out("nvic_iser: %08lx %08lx %08lx\n", _rec.nvic_iser[0], _rec.nvic_iser[1],
       _rec.nvic_iser[2]);
  _out("nvic_ispr: %08lx %08lx %08lx\n", _rec.nvic_ispr[0], _rec.nvic_ispr[1],
       _rec.nvic_ispr[2]);

  const StallSd& sd = _rec.sd;
  _out("sdio:");
  for (int i = 0; i < 13; i++) _out(" %08lx", sd.sdio[i]);
  _out("\n");
  _out("sd_dma: %08lx %08lx %08lx %08lx %08lx %08lx\n", sd.dma[0], sd.dma[1],
       sd.dma[2], sd.dma[3], sd.dma[4], sd.dma[5]);
  _out("telem_usart: %08lx %08lx %08lx %08lx\n", sd.usart[0], sd.usart[1],
       sd.usart[2], sd.usart[3]);
  _out("sd_hal: %08lx %08lx %08lx %08lx %08lx\n", sd.hal[0], sd.hal[1],
       sd.hal[2], sd.hal[3], sd.hal[4]);
  _out("sd_counters:");
  const uint32_t* cw = (const uint32_t*)&sd.counters;
  for (unsigned i = 0; i < sizeof(sd.counters) / 4; i++) _out(" %lu", cw[i]);
  _out("\n");

  const StallMixer& m = _rec.mixer;
  _out("mixer: %lu %lu %lu %lu %lu %lu %lu %lu\n", m.runs, m.overruns,
       m.max_us, m.ring_next, m.sched_period, m.module_period[0],
       m.module_period[1], m.notify);
  _out("mixer_tim: %08lx %08lx %08lx %08lx %08lx\n", m.tim[0], m.tim[1],
       m.tim[2], m.tim[3], m.tim[4]);
  _out("mixer_sync: %lu %ld %ld %lu\n", m.sync[0], (int32_t)m.sync[1],
       (int32_t)m.sync[2], m.sync[3]);
  for (uint32_t i = 0; i < STALL_MIXER_RUNS; i++) {
    const uint32_t* e = m.ring[(m.ring_next + i) % STALL_MIXER_RUNS];
    _out("mixer_run: %08lx %08lx %08lx\n", e[0], e[1], e[2]);
  }
  _out("sync: %lu\n", _rec.sync.count);
  for (uint32_t i = 0; i < STALL_SYNC_UPDATES; i++) {
    const uint32_t* e =
        _rec.sync.ring[(_rec.sync.ring_next + i) % STALL_SYNC_UPDATES];
    _out("sync_upd: %08lx %08lx %08lx\n", e[0], e[1], e[2]);
  }

  uint32_t n = _rec.n_tasks <= STALL_MAX_TASKS ? _rec.n_tasks : 0;
  for (uint32_t i = 0; i < n; i++) {
    const StallTask& t = _rec.tasks[i];
    _out("task %s handle=%08lx state=%lu prio=%lu/%lu cpu_us=%lu\n", t.name,
         t.handle, t.state, t.prio_cur, t.prio_base, t.cpu_us);
    _out("  stack=%08lx-%08lx free_words=%lu sp=%08lx frame_end=%08lx\n",
         t.stack_base, t.stack_end, t.stack_free, t.sp, t.frame_end);
    _out("  state_list=%08lx event_list=%08lx exc_return=%08lx\n",
         t.state_list, t.event_list, t.exc_return);
    _out("  r0=%08lx r1=%08lx r2=%08lx r3=%08lx r12=%08lx\n", t.hw[0],
         t.hw[1], t.hw[2], t.hw[3], t.hw[4]);
    _out("  lr=%08lx pc=%08lx xpsr=%08lx\n", t.hw[5], t.hw[6], t.hw[7]);
    _out("  r4-r11:");
    for (int j = 0; j < 8; j++) _out(" %08lx", t.r4_r11[j]);
    _out("\n");
    uint32_t ns = t.n_stack <= STALL_STACK_WORDS ? t.n_stack : 0;
    _out_words("stack", t.frame_end, t.stack, ns);
    if (t.queue_addr) _out_words("queue", t.queue_addr, t.queue,
                                 STALL_QUEUE_WORDS);
  }
  _out("=== end ===\n\n");

  f_close(&_file);
}

#endif
