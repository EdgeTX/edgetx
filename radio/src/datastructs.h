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

#pragma once

#if !defined(BOOT)
#include "datastructs_private.h"

#if !defined(BACKUP)
/* Compile time check to test structure size has not changed *
   Changing the size of one of the eeprom structs may cause wrong data to
   be loaded. Error out if the struct size changes.
   This function tries not avoid checking or using the defines
   other than the CPU arch and board type so changes in other
   defines also trigger the struct size changes */

#include "chksize.h"

#define CHKSIZE(x, y) check_size<struct x, y>()
#define CHKTYPE(x, y) check_size<x, y>()

static inline void check_struct()
{
  CHKSIZE(CurveRef, 3);
  CHKSIZE(VarioData, 5);
  CHKSIZE(MixData, 24);
  CHKSIZE(ExpoData, 22);
  CHKSIZE(SwashRingData, 11);
  CHKSIZE(CurveHeader, 4);
  CHKSIZE(LogicalSwitchData, 12);
  CHKSIZE(TelemetrySensor, 14);
  CHKSIZE(ModuleData, 29);
  CHKSIZE(GVarData, 7);
  CHKSIZE(RFAlarmData, 2);
  CHKSIZE(TrainerData, 16);
  CHKSIZE(FlightModeData, 4 + 2 * MAX_GVARS + 2 * MAX_TRIMS + LEN_FLIGHT_MODE_NAME);
  CHKSIZE(CustomFunctionData, 12);

#if defined(PCBX7) || defined(PCBXLITE) || defined(PCBX9LITE) || defined(PCBN14)
  CHKSIZE(LimitData, 13);
  CHKSIZE(TimerData, 13);
  CHKSIZE(FrSkyBarData, 6);
  CHKSIZE(FrSkyLineData, 4);
  CHKTYPE(TelemetryScreenData, 24);
  CHKSIZE(ModelHeader, 12);
#elif defined(PCBTARANIS)
  CHKSIZE(LimitData, 15);
  CHKSIZE(TimerData, 18);
  CHKSIZE(FrSkyBarData, 6);
  CHKSIZE(FrSkyLineData, 6);
  CHKTYPE(TelemetryScreenData, 24);
  CHKSIZE(ModelHeader, 24);
#elif defined(COLORLCD)
  CHKSIZE(LimitData, 15);
  CHKSIZE(TimerData, 18);
  CHKSIZE(ModelHeader, 131);
#else
  #error CHKSIZE not set up
#endif

#if defined(STATUS_LED_PWM)
  #define STATUS_LED_SIZE 4
#elif defined(STATUS_LED_SETTINGS)
  #define STATUS_LED_SIZE 1
#else
  #define STATUS_LED_SIZE 0
#endif

#if defined(PCBXLITES)
  CHKSIZE(RadioData, 1017 + STATUS_LED_SIZE);
#elif defined(RADIO_T18H7)
  // as the group below, less the 3 IMU bytes
  CHKSIZE(RadioData, 1246 + STATUS_LED_SIZE);
#elif defined(RADIO_ST16) || defined(PCBPA01) || defined(RADIO_TX15) || defined(RADIO_GX15) || defined(RADIO_T15PRO) || defined(RADIO_T15H7) || defined(RADIO_TX16SMK3) || defined(RADIO_T22) || defined(RADIO_V15) || defined(RADIO_GX10)
  CHKSIZE(RadioData, 1249 + STATUS_LED_SIZE);
#elif defined(RADIO_V12)
  CHKSIZE(RadioData, 1246 + STATUS_LED_SIZE);
#elif defined(RADIO_H17)
  CHKSIZE(RadioData, 1126 + STATUS_LED_SIZE);
#elif defined(COLORLCD)
  #if defined(IMU)
    CHKSIZE(RadioData, 1129 + STATUS_LED_SIZE);
  #else
    CHKSIZE(RadioData, 1128 + STATUS_LED_SIZE);
  #endif
#elif defined(RADIO_GX12)
  CHKSIZE(RadioData, 1134 + STATUS_LED_SIZE);
#else
  CHKSIZE(RadioData, 1014 + STATUS_LED_SIZE);
#endif

#if defined(RADIO_TPRO) || defined(RADIO_TPROV2) || defined(RADIO_BUMBLEBEE)
  CHKSIZE(ModelData, 7194);
#elif defined(RADIO_FAMILY_T20)
  CHKSIZE(ModelData, 7230);
#elif defined(RADIO_GX12)
  CHKSIZE(ModelData, 7258);
#elif defined(PCBX9E)
  CHKSIZE(ModelData, 7610);
#elif defined(PCBX9D) || defined(PCBX9DP)
  CHKSIZE(ModelData, 7609);
#elif defined(RADIO_N14)
  CHKSIZE(ModelData, 7318);
#elif defined(PCBX7) || defined(PCBXLITE) || defined(PCBX9LITE) || defined(RADIO_T14) || defined(RADIO_T12MAX)
  CHKSIZE(ModelData, 7168);
#elif defined(PCBPL18)
  #if defined(RADIO_NB4P) || defined(RADIO_NV14_FAMILY)
    CHKSIZE(ModelData, 7714);
  #else
    CHKSIZE(ModelData, 7716);
  #endif
#elif defined(PCBST16) || defined(RADIO_T15PRO) || defined(RADIO_T15H7) || defined(RADIO_T18H7) || defined(RADIO_TX15) || defined(RADIO_GX15) || defined(RADIO_V15) || defined(RADIO_T22)
  CHKSIZE(ModelData, 8480);
#elif defined(RADIO_V12) || defined(RADIO_GX10)
  CHKSIZE(ModelData, 8479);
#elif defined(PCBC14) || defined(RADIO_H17)
  CHKSIZE(ModelData, 8412);
#elif defined(PCBPA01)
  CHKSIZE(ModelData, 8421);
#elif defined(RADIO_T15)
  CHKSIZE(ModelData, 7706);
#elif defined(RADIO_TX16SMK3)
  CHKSIZE(ModelData, 8481);
#elif defined(RADIO_H7RS)
  // CHKSIZE()
#elif defined(PCBHORUS)
  CHKSIZE(ModelData, 7680);
#else
  #error CHKSIZE not set up
#endif

#undef CHKSIZE
}
#endif /* BACKUP */
#endif /* !BOOT */
