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

#include "gtests.h"

#if defined(RTC_BACKUP_RAM)
#include "storage/rtc_backup.h"
namespace Backup {
#define BACKUP
#include "datastructs_private.h"
PACK(struct RamBackupUncompressed {
  ModelData model;
  RadioData radio;
});
#undef BACKUP
};
extern Backup::RamBackupUncompressed ramBackupUncompressed;
TEST(Storage, BackupAndRestore)
{
  rambackupWrite();
  Backup::RamBackupUncompressed ramBackupRestored;
  if (uncompress((uint8_t *)&ramBackupRestored, sizeof(ramBackupRestored), ramBackup->data, ramBackup->size) != sizeof(ramBackupUncompressed))
    TRACE("ERROR uncompress");
  if (memcmp(&ramBackupUncompressed, &ramBackupRestored, sizeof(ramBackupUncompressed)) != 0)
    TRACE("ERROR restore");
}

TEST(Storage, CurvesAfterRestore)
{
  memclear(&g_model, sizeof(g_model));
  g_model.curves[0].points = 4;
  loadCurves();
  int8_t* points = curveAddress(1);
  for (int i = 0; i < 5; i += 1) points[i] = 10 * (i + 1);
  EXPECT_EQ(calc100toRESX(30), applyCustomCurve(0, 1));
  rambackupWrite();

  // The addresses of the curves after a reset
  memclear(&g_model, sizeof(g_model));
  loadCurves();
  ASSERT_NE(points, curveAddress(1));

  ASSERT_TRUE(rambackupRestore());
  EXPECT_EQ(points, curveAddress(1));
  EXPECT_EQ(calc100toRESX(30), applyCustomCurve(0, 1));
}
#endif
