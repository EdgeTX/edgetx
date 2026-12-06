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
#include "serial.h"

#if defined(USB_SERIAL)
TEST(serial, sbusTrainerNotAvailableOnVCP)
{
  // No port assigned to any mode, so only the per-port rules apply
  g_eeGeneral.serialPort = 0;

  EXPECT_FALSE(isSerialModeAvailable(SP_VCP, UART_MODE_SBUS_TRAINER));
  EXPECT_FALSE(isSerialModeAvailable(SP_VCP, UART_MODE_SBUS_TRAINER_INV));

#if defined(AUX_SERIAL) && \
    (defined(STM32H7) || defined(STM32H7RS) || defined(STM32H5))
  // Still offered on a real AUX port
  EXPECT_TRUE(isSerialModeAvailable(SP_AUX1, UART_MODE_SBUS_TRAINER_INV));
#endif
}
#endif

// 3.0.0-rc1 could save SBUS_TRAINER_INV on VCP
TEST(serial, sbusTrainerPortIgnoresVCP)
{
  g_eeGeneral.serialPort = 0;

  serialSetMode(SP_VCP, UART_MODE_SBUS_TRAINER_INV);
  EXPECT_EQ(serialGetSbusTrainerPort(), -1);

#if defined(AUX_SERIAL) && \
    (defined(STM32H7) || defined(STM32H7RS) || defined(STM32H5))
  serialSetMode(SP_VCP, UART_MODE_NONE);
  serialSetMode(SP_AUX1, UART_MODE_SBUS_TRAINER_INV);
  EXPECT_EQ(serialGetSbusTrainerPort(), SP_AUX1);
#endif

  g_eeGeneral.serialPort = 0;
}
