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

#include "cpu_id.h"
#include "strhelpers.h"
#include "stm32_cmsis.h"

const uint32_t *const cpu_uid = (uint32_t *)UID_BASE;

void getCPUUniqueID(char* s)
{
  char* tmp = strAppendUnsigned(s, cpu_uid[0], 8, 16);
  *tmp = ' ';
  tmp = strAppendUnsigned(tmp + 1, cpu_uid[1], 8, 16);
  *tmp = ' ';
  strAppendUnsigned(tmp + 1, cpu_uid[2], 8, 16);
}

#if !defined(BOOT)

#include <stdio.h>
#include "hal.h"
#include "stm32_gpio.h"

// Device IDs (DBGMCU_IDCODE DEV_ID)
#define DEV_ID_F2       0x411
#define DEV_ID_F40X     0x413
#define DEV_ID_F42X     0x419
#define DEV_ID_F413     0x463
#define DEV_ID_H74X     0x450
#define DEV_ID_H56X     0x484
#define DEV_ID_H7RS     0x485

// STM32F42x/43x silicon revisions (ES0206 table 2)
#define F42X_REV_A      0x1000
#define F42X_REV_Y      0x1003
#define F42X_REV_1      0x1007
#define F42X_REV_3      0x2001
#define F42X_REV_5      0x2003  // also 4 and B

#define FLASH_BANK2_BASE 0x08100000UL

static uint32_t getDevId() { return DBGMCU->IDCODE & 0xFFF; }
static uint32_t getRevId() { return DBGMCU->IDCODE >> 16; }

static const char* getDevName(uint32_t devId)
{
  switch (devId) {
    case DEV_ID_F2:   return "STM32F2xx";
    case DEV_ID_F40X: return "STM32F40x/41x";
    case DEV_ID_F42X: return "STM32F42x/43x";
    case DEV_ID_F413: return "STM32F413/423";
    case DEV_ID_H74X: return "STM32H74x/75x";
    case DEV_ID_H56X: return "STM32H56x/57x";
    case DEV_ID_H7RS: return "STM32H7Rx/7Sx";
    default:          return nullptr;
  }
}

static const char* getF42xRevName(uint32_t revId)
{
  switch (revId) {
    case F42X_REV_A: return "A";
    case F42X_REV_Y: return "Y";
    case F42X_REV_1: return "1";
    case F42X_REV_3: return "3";
    case F42X_REV_5: return "4/5/B";
    default:         return nullptr;
  }
}

void getCPUInfo(char* s, size_t len)
{
  uint32_t devId = getDevId();
  uint32_t revId = getRevId();

  const char* dev = getDevName(devId);
  const char* rev = (devId == DEV_ID_F42X) ? getF42xRevName(revId) : nullptr;

  if (dev && rev) {
    snprintf(s, len, "%s rev %s (0x%04X)", dev, rev, (unsigned)revId);
  } else if (dev) {
    snprintf(s, len, "%s rev 0x%04X", dev, (unsigned)revId);
  } else {
    snprintf(s, len, "0x%03X rev 0x%04X", (unsigned)devId, (unsigned)revId);
  }
}

bool cpuHasPA12FlashErrata()
{
#if defined(STM32F429xx) && defined(USB_GPIO_DP)
  if (getDevId() != DEV_ID_F42X) return false;
  if (getRevId() >= F42X_REV_3) return false;

  // Bank 2 exists on 2 MB parts, or on 1 MB parts with dual bank enabled
  uint16_t flashKb = *(const uint16_t*)FLASHSIZE_BASE;
  bool bank2 = flashKb >= 2048 ||
               (flashKb == 1024 && (FLASH->OPTCR & FLASH_OPTCR_DB1M));
  if (!bank2) return false;

  return USB_GPIO_DP == GPIO_PIN(GPIOA, 12);
#else
  return false;
#endif
}

#if defined(STM32F429xx)
// from firmware.ld: load address just past the end of the firmware image
extern const uint8_t _firmware_end;
#endif

bool firmwareUsesFlashBank2()
{
#if defined(STM32F429xx)
  return (uintptr_t)&_firmware_end > FLASH_BANK2_BASE;
#else
  return false;
#endif
}

#endif
