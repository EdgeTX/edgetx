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

#include "board.h"
#include "rtif/rtif_owned.h"

// The RT keeps its images and values in a block of RAM that survives a reset,
// and the images also in flash. rtif_rt.h has the functions for other code.

// ---- Interface to the bootloader. A value is valid if inv is its complement.

struct RtNoInitValue {
  uint32_t value;
  uint32_t inv;
  bool valid() const { return value == ~inv; }
  uint32_t get() const { return valid() ? value : 0; }
  void set(uint32_t v)
  {
    value = v;
    inv = ~v;
  }
};

struct RtNoInitBoot {
  RtNoInitValue bootAttempts;
  RtNoInitValue rfPins;  // states of the RF pins, the board knows their order
  RtNoInitValue ignoreNvm;
  RtNoInitValue resetCause;  // RESET_*, not valid: power-on
};
static_assert(sizeof(RtNoInitBoot) == 32, "RtNoInitBoot");

enum RtResetCause : uint32_t {
  RESET_POWER_ON = 1 << 0,  // or the supply was too low
  RESET_WATCHDOG = 1 << 1,
  RESET_SOFTWARE = 1 << 2,
  RESET_PIN = 1 << 3,
};

// ---- The block. Only housekeeping writes it, except boot.

struct RtNoInitImage {
  uint32_t seq;
  uint32_t crc;  // from modelId on
  uint32_t modelId;
  uint8_t model[RTIMG_MODEL_SIZE];
  uint8_t radio[RTIMG_RADIO_SIZE];
};

// flashLoaded and writePending have one bit for each image, 1 << TARGET_*
struct RtNoInitState {
  uint32_t seq;
  uint32_t imageSeq;  // the images that belong to it
  uint32_t crc;       // of everything else
  uint8_t pulsesOn;
  uint8_t flashLoaded;
  uint8_t writePending;
  uint16_t intervalLeftS;  // until the next write to the flash is allowed
  uint16_t owned[rtif::OWNED_COUNT];
  uint32_t rtNewer[(rtif::OWNED_COUNT + 31) / 32];
  int32_t timerVal[MAX_TIMERS];
  uint8_t timerState[MAX_TIMERS];
  uint8_t functionSwitches;
  uint32_t sessionTimer;
  uint32_t timeCumThr;
  uint32_t timeCum16ThrP;
  int16_t luaOut[MAX_SCRIPTS][MAX_SCRIPT_OUTPUTS];
  uint8_t luaState[MAX_SCRIPTS];
};

struct RtNoInit {
  RtNoInitBoot boot;
  uint32_t magic;
  uint8_t buildId[8];
  uint32_t bootId;
  uint32_t hdrCrc;  // from magic on
  RtNoInitImage image;
  RtNoInitState states[2];
};
#define RTIF_NOINIT_SIZE 10240  // also in the linker script
static_assert(sizeof(RtNoInit) <= RTIF_NOINIT_SIZE, "RtNoInit");

extern RtNoInit rtNoInit;

// ---- Flash slots. hal.h has the address and the units of the flash, and the
// minimum time between two writes.

struct RtSlotHeader {
  uint32_t magic;
  uint8_t buildId[8];
  uint32_t modelId;  // 0 for the radio settings
  uint32_t seq;
  uint32_t len;
};

// The word superseded does not move if the size of an image changes
struct RtSlot {
  alignas(RTIF_STORE_PROG_UNIT) RtSlotHeader header;
  alignas(RTIF_STORE_PROG_UNIT) uint32_t crc;  // of header and image
  alignas(RTIF_STORE_PROG_UNIT) uint32_t superseded;
  // the image follows
};

constexpr uint32_t rtSlotSize(uint32_t len)
{
  return (sizeof(RtSlot) + len + RTIF_STORE_ERASE_UNIT - 1) /
         RTIF_STORE_ERASE_UNIT * RTIF_STORE_ERASE_UNIT;
}

// First both slots of the model, then both of the radio settings
constexpr uint32_t rtSlotAddress(uint8_t target, uint8_t slot)
{
  return RTIF_STORE_ADDR +
         (target == rtif::TARGET_MODEL
              ? slot * rtSlotSize(RTIMG_MODEL_SIZE)
              : 2 * rtSlotSize(RTIMG_MODEL_SIZE) +
                    slot * rtSlotSize(RTIMG_RADIO_SIZE));
}

#define RT_NOINIT_MAGIC 0x494E5452  // "RTNI"
#define RT_SLOT_MAGIC 0x4C535452    // "RTSL"

// ---- For the other files of the RT

// Images that come from the flash and were not pushed since then, one bit each
extern volatile uint8_t rtFlashLoaded;
extern volatile bool rtFlashErr;
// The low 24 bits are new at every start. 0 at a power-on: the link task sets
// it when the first byte arrives.
extern volatile uint32_t rtStartCounter;
uint8_t rtResetCause();

// For housekeeping:
void rtStoreEval();   // the last step of each period
void rtStoreState();  // the pulses have stopped
// A model switch begins: marks the slots of the old model
void rtStoreModelSwitch();
// The pulses must not start until this is done
bool rtStoreMarksSlots();
bool rtStoreBusy();
// Before a reset by command: the next start does not continue with RF on
void rtStoreClear();

#if defined(SIMU)
// The program of the tests can do something here
enum RtTestPoint : uint8_t { TEST_POINT_STORE, TEST_POINT_FLASH_END };
void rtTestPoint(RtTestPoint point);
#else
#define rtTestPoint(point)
#endif
