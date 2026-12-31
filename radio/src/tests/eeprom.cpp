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

class StorageTest : public EdgeTxTest {};

TEST_F(StorageTest, BackupAndRestore)
{
  g_model.mixData[1].weight = 42;
  g_eeGeneral.internalModule = MODULE_TYPE_CROSSFIRE;
#if !defined(COLORLCD)
  g_model.view = 1;
#endif
  rambackupWrite();

  memset(&g_model, 0, sizeof(g_model));
  memset(&g_eeGeneral, 0, sizeof(g_eeGeneral));
  ASSERT_TRUE(rambackupRestore());

  EXPECT_EQ(42, g_model.mixData[1].weight);
  EXPECT_EQ(MODULE_TYPE_CROSSFIRE, g_eeGeneral.internalModule);
#if !defined(COLORLCD)
  EXPECT_EQ(1, g_model.view);
#endif
}
#endif
