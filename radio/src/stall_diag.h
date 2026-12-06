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

// Diagnostic build only (STALL_DIAG): detects a stalled RTOS timer task from
// the mixer task, records what every task was doing into RAM that survives a
// software reset, resets, and writes the record to the SD card at the next
// boot (/stall-diag.txt). tools/stall_decode.py turns it into source lines.

#pragma once

#include <stdint.h>

#if defined(STALL_DIAG) && !defined(SIMU) && !defined(BOOT)

// Callback currently running in the timer task (0 when none), when it
// started (ms), and the last one that returned
extern volatile uint32_t stallDiagTimerCb;
extern volatile uint32_t stallDiagTimerCbEnter;
extern volatile uint32_t stallDiagTimerCbLast;

// Same for functions queued with async_call() (also run by the timer task)
extern volatile uint32_t stallDiagAsyncFn;
extern volatile uint32_t stallDiagAsyncEnter;

uint32_t stallDiagNowMs();

struct StallDiagScope {
  volatile uint32_t* _fn;
  volatile uint32_t* _enter;
  volatile uint32_t* _last;
  StallDiagScope(volatile uint32_t* fn, volatile uint32_t* enter,
                 volatile uint32_t* last, const void* f) :
      _fn(fn), _enter(enter), _last(last)
  {
    *_enter = stallDiagNowMs();
    *_fn = (uint32_t)f;
  }
  ~StallDiagScope()
  {
    if (_last) *_last = *_fn;
    *_fn = 0;
  }
};

#define STALL_DIAG_TIMER_CB(f)                                  \
  StallDiagScope _stall_diag_scope(&stallDiagTimerCb,           \
                                   &stallDiagTimerCbEnter,      \
                                   &stallDiagTimerCbLast, (const void*)(f))

#define STALL_DIAG_ASYNC_FN(f)                                  \
  StallDiagScope _stall_diag_scope(&stallDiagAsyncFn,           \
                                   &stallDiagAsyncEnter, nullptr, \
                                   (const void*)(f))

// SD card driver (diskio_sdio.cpp) counters: how often reads, writes and card
// state waits fail or time out, and the longest call, to see whether SD errors
// precede a stall
struct StallDiagSdCounters {
  uint32_t reads;
  uint32_t read_hal_err;    // HAL_SD_ReadBlocks_DMA() refused to start
  uint32_t read_timeout;    // no completion within SD_TIMEOUT
  uint32_t writes;
  uint32_t write_hal_err;
  uint32_t write_timeout;
  uint32_t state_timeout;   // card stayed busy for SD_TIMEOUT
  uint32_t state_error;     // card state query failed
  uint32_t error_cb;        // HAL_SD_ErrorCallback() (read or write)
  uint32_t syncs;
  uint32_t read_max_ms;     // longest sdio_read() call
  uint32_t write_max_ms;
  uint32_t sync_max_ms;
  uint32_t last_err_ms;
  uint32_t last_err_code;   // hsd.ErrorCode at the last failure
  uint32_t last_err_where;  // 1 read start, 2 read timeout, 3 write start,
                            // 4 write timeout, 5 state timeout,
                            // 6 state error, 7 error callback
  uint32_t last_err_sector;
};

extern StallDiagSdCounters stallDiagSd;

// From the SD driver: hsd State, ErrorCode, Context, ReadStatus, WriteStatus
void stallDiagSdHal(uint32_t out[5]);

void stallDiagSdError(uint32_t where, uint32_t code, uint32_t sector);

#define STALL_DIAG_SD_COUNT(field) (stallDiagSd.field++)
#define STALL_DIAG_SD_MAX(field, ms) \
  do { if ((ms) > stallDiagSd.field) stallDiagSd.field = (ms); } while (0)
#define STALL_DIAG_SD_ERROR(where, code, sector) \
  stallDiagSdError(where, code, sector)

// CLI "stalldiag sd": counters and live SDIO state, one line
void stallDiagSdPrint(void (*print)(const char* fmt, ...));

// Mixer task, after each mixer run: start (us tick), duration, and the part
// spent in doMixerCalculations()
void stallDiagMixerRun(uint32_t start_us, uint32_t duration_us,
                       uint32_t calc_us);

// Module sync update received (ModuleSyncStatus::update): refresh rate and
// input lag as reported by the module, in us
void stallDiagSyncUpdate(uint16_t rate, int16_t lag);

// CLI "stalldiag sync": the last sync updates, oldest first
void stallDiagSyncPrint(void (*print)(const char* fmt, ...));

// CLI "stalldiag timeout <ms>": stall detection threshold (default 5000)
void stallDiagSetTimeout(uint32_t ms);

// CLI "stalldiag mixer": run / overrun counters and scheduling, one line
void stallDiagMixerPrint(void (*print)(const char* fmt, ...));

// Called by the mixer task on every loop
void stallDiagCheck();

// Called once at boot, after the SD card is mounted
void stallDiagReport();

// Self-test: "spin" or "mutex" stalls the timer task on purpose
const char* stallDiagTest(const char* mode);

#else

#define STALL_DIAG_TIMER_CB(f)
#define STALL_DIAG_ASYNC_FN(f)
#define STALL_DIAG_SD_COUNT(field)
#define STALL_DIAG_SD_MAX(field, ms)
#define STALL_DIAG_SD_ERROR(where, code, sector)
static inline void stallDiagCheck() {}
static inline void stallDiagMixerRun(uint32_t, uint32_t, uint32_t) {}
static inline void stallDiagSyncUpdate(uint16_t, int16_t) {}
static inline void stallDiagReport() {}

#endif
