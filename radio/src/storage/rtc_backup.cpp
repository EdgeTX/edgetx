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

#include "edgetx.h"
#include "crc.h"
#include "mixes.h"
#include "rtc_backup.h"

#if defined(SIMU)
RamBackup _ramBackup;
RamBackup * ramBackup = &_ramBackup;
#else

#if !defined(BKPSRAM_BASE) && defined(D3_BKPSRAM_BASE)
  #define BKPSRAM_BASE D3_BKPSRAM_BASE
#endif

RamBackup * ramBackup = (RamBackup *)BKPSRAM_BASE;
#endif

// The model without the telemetry sensors
constexpr unsigned int MODEL_SIZE_NO_SENSORS =
    offsetof(ModelCoreData, telemetrySensors);

static_assert(MODEL_SIZE_NO_SENSORS + sizeof(ModelCoreData::telemetrySensors) ==
                  sizeof(ModelCoreData),
              "The telemetry sensors must be the last field");

// Firmware with other structures has another ID: this file is compiled again
// when they change
static uint16_t getLayoutId()
{
  static const char build[] = __DATE__ __TIME__;
  return crc16(CRC_1021, (const uint8_t*)build, sizeof(build));
}

static uint16_t getCrc(uint16_t modelSize, uint16_t radioSize)
{
  const uint16_t sizes[] = {modelSize, radioSize};
  uint16_t crc = crc16(CRC_1021, (const uint8_t*)sizes, sizeof(sizes));
  return crc16(CRC_1021, ramBackup->data, modelSize + radioSize, crc);
}

static bool writeBackup(unsigned int size)
{
  const ModelCoreData& model = g_model;
  const RadioCoreData& radio = g_eeGeneral;

  unsigned int modelSize =
      compress(ramBackup->data, sizeof(ramBackup->data),
               (const uint8_t*)&model, size);
  if (modelSize == 0) return false;

  unsigned int radioSize =
      compress(ramBackup->data + modelSize, sizeof(ramBackup->data) - modelSize,
               (const uint8_t*)&radio, sizeof(radio));
  if (radioSize == 0) return false;

  ramBackup->crc = getCrc(modelSize, radioSize);
  ramBackup->layoutId = getLayoutId();
  ramBackup->modelSize = modelSize;
  ramBackup->radioSize = radioSize;

  TRACE("RamBackupWrite model=%d/%d radio=%d/%d", modelSize, size,
        radioSize, sizeof(radio));
  return true;
}

void rambackupWrite()
{
  // Sizes of 0 mark an incomplete backup
  ramBackup->modelSize = 0;
  ramBackup->radioSize = 0;

  if (!writeBackup(sizeof(ModelCoreData))) writeBackup(MODEL_SIZE_NO_SENSORS);

#if !defined(SIMU) && defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
  // A reset loses what is only in the cache
  SCB_CleanDCache_by_Addr((uint32_t*)ramBackup, sizeof(RamBackup));
#endif
}

static bool readBackup()
{
  unsigned int modelSize = ramBackup->modelSize;
  unsigned int radioSize = ramBackup->radioSize;

  if (modelSize == 0 || radioSize == 0 ||
      modelSize + radioSize > sizeof(ramBackup->data) ||
      ramBackup->layoutId != getLayoutId() ||
      ramBackup->crc != getCrc(modelSize, radioSize))
    return false;

  ModelCoreData& model = g_model;
  RadioCoreData& radio = g_eeGeneral;

  unsigned int size =
      uncompress((uint8_t*)&model, sizeof(model), ramBackup->data, modelSize);

  return (size == sizeof(model) || size == MODEL_SIZE_NO_SENSORS) &&
         uncompress((uint8_t*)&radio, sizeof(radio),
                    ramBackup->data + modelSize, radioSize) == sizeof(radio);
}

static void clearSettings()
{
  memclear(&g_model, sizeof(g_model));
  memclear(&g_eeGeneral, sizeof(g_eeGeneral));
}

bool rambackupRestore()
{
  clearSettings();
  bool restored = readBackup();
  if (!restored) clearSettings();
  updateMixCount();

  // not in the backup, and the screen must not stay dark
  generalDefaultDisplay();
  return restored;
}
