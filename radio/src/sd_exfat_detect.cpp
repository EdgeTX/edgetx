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

#include "sd_exfat_detect.h"

#if !defined(SIMU) || defined(SIMU_DISKIO)

#include <string.h>

#include "FatFs/diskio.h"

#define SECTOR_SIZE   512
#define MBR_PART_TBL  446
#define MBR_PART_LBA  8
#define MBR_PART_SZ   16
#define MBR_PARTS     4

static bool isExFATBootSector(const uint8_t* buf)
{
  // exFAT VBR: OEM name "EXFAT   " at offset 3 and boot signature 0x55AA
  return !memcmp(buf + 3, "EXFAT   ", 8) &&
         buf[SECTOR_SIZE - 2] == 0x55 && buf[SECTOR_SIZE - 1] == 0xAA;
}

static bool readAndCheck(uint8_t* buf, uint32_t sector)
{
  return disk_read(0, buf, sector, 1) == RES_OK && isExFATBootSector(buf);
}

bool sdCheckExFAT(uint8_t* buf)
{
  if (disk_read(0, buf, 0, 1) != RES_OK) return false;
  if (isExFATBootSector(buf)) return true;

  // Not a boot sector: try it as an MBR
  if (buf[SECTOR_SIZE - 2] != 0x55 || buf[SECTOR_SIZE - 1] != 0xAA)
    return false;

  // Each read overwrites 'buf', so gather the partition start LBAs first
  uint32_t lba[MBR_PARTS];
  for (int i = 0; i < MBR_PARTS; i++) {
    const uint8_t* p = buf + MBR_PART_TBL + i * MBR_PART_SZ + MBR_PART_LBA;
    lba[i] = p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
  }

  for (int i = 0; i < MBR_PARTS; i++) {
    if (lba[i] && readAndCheck(buf, lba[i])) return true;
  }

  return false;
}

#endif  // !defined(SIMU) || defined(SIMU_DISKIO)
