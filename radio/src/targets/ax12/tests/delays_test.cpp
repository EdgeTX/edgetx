/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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
// Host test: the AT32 delays keep at least the requested time and end, also
// if a debugger switches the cycle counter off before or during the wait.
// Built by run.sh against simulated debug registers.

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <initializer_list>

// Every register access takes some cycles. The counter runs only while both
// enable bits are set.
static constexpr uint32_t ACCESS_CYCLES = 2;
static uint32_t demcr, ctrl, cyccnt;
static uint64_t cycles;     // real time
static uint64_t offAt;      // the debugger disconnects at this time
static uint64_t offPeriod;  // and again after this time, 0: once
static bool cleared;        // the counter is 0 after that
static uint32_t* offRegister;

static constexpr uint32_t CoreDebug_DEMCR_TRCENA_Msk = 1u << 24;
static constexpr uint32_t DWT_CTRL_CYCCNTENA_Msk = 1u;

static void access()
{
  for (uint32_t i = 0; i < ACCESS_CYCLES; i++) {
    cycles++;
    if ((demcr & CoreDebug_DEMCR_TRCENA_Msk) && (ctrl & DWT_CTRL_CYCCNTENA_Msk))
      cyccnt++;
    if (cycles == offAt) {
      *offRegister = 0;
      if (cleared) cyccnt = 0;
      if (offPeriod) offAt += offPeriod;
    }
  }
  if (cycles > 1000000000) {
    printf("FAIL: the delay hangs\n");
    exit(1);
  }
}

struct Register {
  uint32_t& value;
  operator uint32_t() const
  {
    access();
    return value;
  }
  void operator|=(uint32_t bits)
  {
    access();
    access();
    value |= bits;
  }
};
struct {
  Register DEMCR;
} coreDebugStub = {{demcr}};
struct {
  Register CTRL, CYCCNT;
} dwtStub = {{ctrl}, {cyccnt}};
#define CoreDebug (&coreDebugStub)
#define DWT (&dwtStub)

#include "targets/common/arm/at32/delays_driver.cpp"

static int failures;

// extra: cycles allowed above the requested time
static void check(const char* name, void (*delay)(uint32_t), uint32_t count,
                  uint64_t requested, uint64_t extra)
{
  const uint64_t start = cycles;
  delay(count);
  const uint64_t took = cycles - start;
  if (took < requested || took > requested + extra) {
    printf("FAIL %s: %llu cycles, requested %llu\n", name,
           (unsigned long long)took, (unsigned long long)requested);
    failures++;
  }
}

static void run(uint64_t after, uint64_t period, uint32_t* reg, bool zero)
{
  demcr = ctrl = 0;
  cyccnt = zero ? 0x10000 : 0xFFFFFF00;  // the second one wraps
  offAt = 0;
  delaysInit();
  offAt = cycles + after;
  offPeriod = period;
  offRegister = reg;
  cleared = zero;
}

int main()
{
  static constexpr uint32_t US = CPU_FREQ / 1000000;
  static constexpr uint64_t NEVER = 1ull << 60;
  static constexpr uint64_t LOOP = 60;  // cycles for some passes of the loop

  run(NEVER, 0, &demcr, false);
  check("0 us", delay_us, 0, 0, LOOP);
  check("0.1 us", delay_01us, 1, US / 10, LOOP);
  check("2 us", delay_us, 2, 2 * US, LOOP);
  check("3 ms", delay_ms, 3, 3000 * US, 3 * LOOP);

  // switched off at every possible time before, during and after the wait
  for (uint32_t* reg : {&demcr, &ctrl})
    for (bool zero : {false, true})
      for (uint32_t after = 1; after < 3 * US; after++) {
        run(after, 0, reg, zero);
        check("2 us, off once", delay_us, 2, 2 * US, 2 * US + LOOP);
      }

  // again and again, as in a scan of the keys after each other
  run(1, 1000 * US, &demcr, false);
  for (int i = 0; i < 5000; i++)
    check("2 us, off repeatedly", delay_us, 2, 2 * US, 2 * US + LOOP);

  // the timeouts of the other drivers read the counter themselves
  run(1, 0, &demcr, false);
  const uint32_t before = ticksNow();
  delay_us(1);
  if (ticksNow() - before < US) {
    printf("FAIL ticksNow() stands still\n");
    failures++;
  }

  if (failures) return 1;
  printf("delays_test: OK\n");
  return 0;
}
