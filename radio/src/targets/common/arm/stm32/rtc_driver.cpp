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

#include "stm32_hal.h"
#include "rtc.h"

// LSEDRV resets to LOW, which is marginal for the crystals fitted on these
// boards. Override with -DLSE_DRIVE_STRENGTH if a board needs less.
#if !defined(LSE_DRIVE_STRENGTH) && \
    (defined(STM32H7) || defined(STM32H7RS) || defined(STM32H5))
  #define LSE_DRIVE_STRENGTH  RCC_LSEDRIVE_HIGH
#endif

RTC_HandleTypeDef rtc = {};

void rtcDriverSetTime(const struct gtm * t)
{
  g_ms100 = 0; // start of next second begins now

  RTC_TimeTypeDef RTC_TimeStruct = {};
  RTC_DateTypeDef RTC_DateStruct = {};

  RTC_TimeStruct.Hours = t->tm_hour;
  RTC_TimeStruct.Minutes = t->tm_min;
  RTC_TimeStruct.Seconds = t->tm_sec;
  RTC_DateStruct.Year = t->tm_year - 100;
  RTC_DateStruct.Month = t->tm_mon + 1;
  RTC_DateStruct.Date = t->tm_mday;
  HAL_RTC_SetTime(&rtc, &RTC_TimeStruct, RTC_FORMAT_BIN);
  HAL_RTC_SetDate(&rtc, &RTC_DateStruct, RTC_FORMAT_BIN);
}

// SSR must be read before TR, and TR before DR, or the shadow registers stay
// frozen. HAL does that within one call, so seconds and sub-seconds match.
uint16_t rtcGetTimeMs(struct gtm * t)
{
  RTC_TimeTypeDef RTC_TimeStruct;
  RTC_DateTypeDef RTC_DateStruct;

  HAL_RTC_GetTime(&rtc, &RTC_TimeStruct, RTC_FORMAT_BIN);
  HAL_RTC_GetDate(&rtc, &RTC_DateStruct, RTC_FORMAT_BIN);
  
  t->tm_hour = RTC_TimeStruct.Hours;
  t->tm_min  = RTC_TimeStruct.Minutes;
  t->tm_sec  = RTC_TimeStruct.Seconds;
  t->tm_year = RTC_DateStruct.Year + 100; // STM32 year is two decimals only (so base is currently 2000), gtm is based on number of years since 1900
  t->tm_mon  = RTC_DateStruct.Month - 1;
  t->tm_mday = RTC_DateStruct.Date;

#if defined(RTC_SSR_SS)
  // SSR counts down over PREDIV_S+1 steps, 1/256 s each with the usual setup
  uint32_t fraction = RTC_TimeStruct.SecondFraction;
  if (fraction == 0 || RTC_TimeStruct.SubSeconds > fraction) return 0;
  return (uint16_t)(((fraction - RTC_TimeStruct.SubSeconds) * 1000) / (fraction + 1));
#else
  // The STM32F2 RTC provides only whole seconds.
  return 0;
#endif
}

void rtcGetTime(struct gtm * t)
{
  rtcGetTimeMs(t);
}

#if defined(LSE_DRIVE_STRENGTH)
// LSEDRV can only be written while the LSE is stopped, and it is kept in the
// backup domain, so only stop the oscillator when the drive is not already set.
static void rtcSetLSEDriveStrength()
{
  uint32_t drive = LSE_DRIVE_STRENGTH;

#if defined(RCC_VER_X)
  // rev.Y and below encode the two MEDIUM levels inverted
  if ((drive == RCC_LSEDRIVE_MEDIUMLOW || drive == RCC_LSEDRIVE_MEDIUMHIGH) &&
      HAL_GetREVID() <= REV_ID_Y) {
    drive = ~drive & RCC_BDCR_LSEDRV_Msk;
  }
#endif

  if ((RCC->BDCR & RCC_BDCR_LSEDRV) == drive) return;

  RCC_OscInitTypeDef RCC_OscInitStruct = {};
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSE;
#if !defined(STM32H7RS) && !defined(STM32H5)
  RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_NONE;
#endif
  RCC_OscInitStruct.LSEState       = RCC_LSE_OFF;

  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) return;

  MODIFY_REG(RCC->BDCR, RCC_BDCR_LSEDRV, drive);
}
#endif

#if defined(RTC_CALR_CALM) && !defined(BOOT)

// DR0 is left alone, legacy code uses it for shutdown/soft reset requests
#define RTC_CALIB_BKP_MAGIC_REG   RTC_BKP_DR1
#define RTC_CALIB_BKP_REF_REG     RTC_BKP_DR2
#define RTC_CALIB_BKP_MAGIC       0x52544301

int32_t rtcGetCalibration()
{
  uint32_t calr = READ_REG(rtc.Instance->CALR);
  int32_t units = -(int32_t)(calr & RTC_CALR_CALM);
  if (calr & RTC_CALR_CALP) units += 512;
  return units;
}

void rtcSetCalibration(int32_t units)
{
  if (units > RTC_CALIB_UNIT_MAX) units = RTC_CALIB_UNIT_MAX;
  if (units < RTC_CALIB_UNIT_MIN) units = RTC_CALIB_UNIT_MIN;

  // CALP adds 512 pulses, CALM removes up to 511
  uint32_t plus = (units > 0) ? RTC_SMOOTHCALIB_PLUSPULSES_SET
                              : RTC_SMOOTHCALIB_PLUSPULSES_RESET;
  uint32_t minus = (units > 0) ? (512 - units) : -units;

  HAL_RTCEx_SetSmoothCalib(&rtc, RTC_SMOOTHCALIB_PERIOD_32SEC, plus, minus);
}

gtime_t rtcGetCalibrationRef()
{
  if (HAL_RTCEx_BKUPRead(&rtc, RTC_CALIB_BKP_MAGIC_REG) != RTC_CALIB_BKP_MAGIC)
    return 0;
  return (gtime_t)HAL_RTCEx_BKUPRead(&rtc, RTC_CALIB_BKP_REF_REG);
}

void rtcSetCalibrationRef(gtime_t t)
{
  HAL_RTCEx_BKUPWrite(&rtc, RTC_CALIB_BKP_REF_REG, (uint32_t)t);
  HAL_RTCEx_BKUPWrite(&rtc, RTC_CALIB_BKP_MAGIC_REG, RTC_CALIB_BKP_MAGIC);
}

void rtcClearCalibrationRef()
{
  HAL_RTCEx_BKUPWrite(&rtc, RTC_CALIB_BKP_MAGIC_REG, 0);
  HAL_RTCEx_BKUPWrite(&rtc, RTC_CALIB_BKP_REF_REG, 0);
}

#else // no smooth calibration hardware

int32_t rtcGetCalibration() { return 0; }
void rtcSetCalibration(int32_t units) { (void)units; }
gtime_t rtcGetCalibrationRef() { return 0; }
void rtcSetCalibrationRef(gtime_t t) { (void)t; }
void rtcClearCalibrationRef() {}

#endif

void rtcInit()
{
  rtc.Instance = RTC;

#if !defined(STM32H7) && !defined(STM32H7RS) && !defined(STM32H5)
  // Power management peripheral is active by default at startup level in
  // STM32h7xx lines.
  __HAL_RCC_PWR_CLK_ENABLE();
#endif

#if defined(STM32H7) || defined(STM32H7RS)
  __HAL_RCC_BKPRAM_CLK_ENABLE();
#endif

  HAL_PWR_EnableBkUpAccess();

#if defined(STM32H5)
  // The RTC APB interface clock (RTCAPBEN, in RCC->APB3ENR) is separate from
  // the RTC kernel clock (RTCEN, in RCC->BDCR, set by __HAL_RCC_RTC_ENABLE()).
  __HAL_RCC_RTC_CLK_ENABLE();
#endif

#if defined(LSE_DRIVE_STRENGTH)
  rtcSetLSEDriveStrength();
#endif

  // Enable LSE Oscillator
  RCC_OscInitTypeDef RCC_OscInitStruct = {};
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSE;
#if !defined(STM32H7RS) && !defined(STM32H5)
  RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_NONE;
#endif
  RCC_OscInitStruct.LSEState       = RCC_LSE_ON;

  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) == HAL_OK) {
    __HAL_RCC_RTC_CLKPRESCALER(RCC_RTCCLKSOURCE_LSE);
    __HAL_RCC_RTC_CONFIG(RCC_RTCCLKSOURCE_LSE);
  }

  __HAL_RCC_RTC_ENABLE();
  HAL_RTC_WaitForSynchro(&rtc);

#if !defined(BOOT)
  // RTC time base = LSE / ((AsynchPrediv+1) * (SynchPrediv+1)) = 1 Hz*/
  rtc.Init.HourFormat = RTC_HOURFORMAT_24;
  rtc.Init.AsynchPrediv = 127;
  rtc.Init.SynchPrediv = 255;
  rtc.Init.OutPut = RTC_OUTPUT_DISABLE;
  rtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  rtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
  HAL_RTC_Init(&rtc);

  HAL_PWR_EnableBkUpAccess();
  HAL_RTC_WaitForSynchro(&rtc);

  struct gtm utm;
  rtcGetTime(&utm);
  g_rtcTime = gmktime(&utm);
#endif

#if defined(RTC_BACKUP_RAM) && !defined(BOOT)
#if defined(STM32F4)
  __HAL_RCC_BKPSRAM_CLK_ENABLE();
#endif
#if !defined(STM32H5)
  HAL_PWREx_EnableBkUpReg();
#endif
  HAL_PWR_EnableBkUpAccess();
#endif
}

void rtcDisableBackupReg()
{
#if defined(RTC_BACKUP_RAM)
#if defined(STM32F4)
  __HAL_RCC_BKPSRAM_CLK_DISABLE();
#endif
#if !defined(STM32H5)
  HAL_PWREx_DisableBkUpReg();
#endif
  HAL_PWR_DisableBkUpAccess();
#endif
}
