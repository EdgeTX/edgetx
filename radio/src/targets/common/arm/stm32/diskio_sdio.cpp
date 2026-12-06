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


#include "diskio_sdio.h"
#include "hal/gpio.h"

#include "stm32_dma.h"
#include "stm32_hal.h"
#include "stm32_hal_ll.h"
#include "stm32_gpio_driver.h"
#include "stm32_gpio.h"

#include "hal.h"
#include "stall_diag.h"

#if !defined(BOOT)
#include "os/task.h"
#endif


#if defined(STORAGE_USE_SDIO)

// #include "delays_driver.h"
#include "debug.h"

#include <string.h>

#if !defined(SD_SDIO_PIN_D0)
#  define SD_SDIO_PIN_D0 GPIO_PIN(GPIOC, 8)
#  if defined(STM32H7RS)
#    define SD_SDIO_AF_D0  GPIO_AF11
#  else
#    define SD_SDIO_AF_D0  GPIO_AF12
#  endif
#endif

#if !defined(SD_SDIO_PIN_D1)
#  define SD_SDIO_PIN_D1 GPIO_PIN(GPIOC, 9)
#  if defined(STM32H7RS)
#    define SD_SDIO_AF_D1  GPIO_AF11
#  else
#    define SD_SDIO_AF_D1  GPIO_AF12
#  endif
#endif

#if !defined(SD_SDIO_PIN_D2)
#  define SD_SDIO_PIN_D2 GPIO_PIN(GPIOC, 10)
#  define SD_SDIO_AF_D2  GPIO_AF12
#endif

#if !defined(SD_SDIO_PIN_D3)
#  define SD_SDIO_PIN_D3 GPIO_PIN(GPIOC, 11)
#  if defined(STM32H7RS)
#    define SD_SDIO_AF_D3  GPIO_AF11
#  else
#    define SD_SDIO_AF_D3  GPIO_AF12
#  endif
#endif

#if !defined(SD_SDIO_PIN_CMD)
#  define SD_SDIO_PIN_CMD GPIO_PIN(GPIOD, 2)
#  if defined(STM32H7RS)
#    define SD_SDIO_AF_CMD  GPIO_AF11
#  else
#    define SD_SDIO_AF_CMD  GPIO_AF12
#  endif
#endif

#if !defined(SD_SDIO_PIN_CLK)
#  define SD_SDIO_PIN_CLK GPIO_PIN(GPIOC, 12)
#  if defined(STM32H7RS)
#    define SD_SDIO_AF_CLK  GPIO_AF11
#  else
#    define SD_SDIO_AF_CLK  GPIO_AF12
#  endif
#endif


#if defined(SDMMC1)
#  define SD_SDIO_TypeDef SDMMC_TypeDef
#  define SD_SDIO_CLOCK_EDGE_RISING SDMMC_CLOCK_EDGE_RISING
#  define SD_SDIO_CLOCK_POWER_SAVE_DISABLE SDMMC_CLOCK_POWER_SAVE_DISABLE
#  define SD_SDIO_BUS_WIDE_1B SDMMC_BUS_WIDE_1B
#  define SD_SDIO_BUS_WIDE_4B SDMMC_BUS_WIDE_4B
#  define SD_SDIO_HARDWARE_FLOW_CONTROL_DISABLE SDMMC_HARDWARE_FLOW_CONTROL_DISABLE
#  define SD_SDIO_IRQn SDMMC1_IRQn
#else
#  if !defined(SD_SDIO)
#    define SD_SDIO SDIO
#  endif
#  define _SD_SDIO_CLK_ENABLE()  __HAL_RCC_SDIO_CLK_ENABLE()
#  define _SD_SDIO_CLK_DISABLE()  __HAL_RCC_SDIO_CLK_DISABLE()
#  define SD_SDIO_IRQHandler SDIO_IRQHandler
#  define SD_SDIO_IRQn       SDIO_IRQn
#  define SD_SDIO_TypeDef    SDIO_TypeDef
#  define SD_SDIO_CLOCK_EDGE_RISING SDIO_CLOCK_EDGE_RISING
#  define SD_SDIO_CLOCK_POWER_SAVE_DISABLE SDIO_CLOCK_POWER_SAVE_DISABLE
#  define SD_SDIO_CLOCK_BYPASS_DISABLE SDIO_CLOCK_BYPASS_DISABLE
#  define SD_SDIO_BUS_WIDE_1B SDIO_BUS_WIDE_1B
#  define SD_SDIO_BUS_WIDE_4B SDIO_BUS_WIDE_4B
#  define SD_SDIO_HARDWARE_FLOW_CONTROL_DISABLE SDIO_HARDWARE_FLOW_CONTROL_DISABLE
#endif

struct {
  SD_SDIO_TypeDef* periph = SD_SDIO;
  gpio_t  D0 = SD_SDIO_PIN_D0;
  gpio_t  D1 = SD_SDIO_PIN_D1;
  gpio_t  D2 = SD_SDIO_PIN_D2;
  gpio_t  D3 = SD_SDIO_PIN_D3;
  gpio_t  CMD = SD_SDIO_PIN_CMD;
  gpio_t  CLK = SD_SDIO_PIN_CLK;
  gpio_af_t  AF_D0 = SD_SDIO_AF_D0;
  gpio_af_t  AF_D1 = SD_SDIO_AF_D1;
  gpio_af_t  AF_D2 = SD_SDIO_AF_D2;
  gpio_af_t  AF_D3 = SD_SDIO_AF_D3;
  gpio_af_t  AF_CMD = SD_SDIO_AF_CMD;
  gpio_af_t  AF_CLK = SD_SDIO_AF_CLK;
  IRQn_Type  IRQn = SD_SDIO_IRQn;
  uint32_t SD_CLK_DIV = SD_SDIO_TRANSFER_CLK_DIV;
} currentSD;

#if FF_MAX_SS != FF_MIN_SS
#error "Variable sector size is not supported"
#endif

#define BLOCK_SIZE FF_MAX_SS
#if defined(RADIO_PA01)
  #define SD_TIMEOUT 1000 /* 1000ms */
#else
  #define SD_TIMEOUT 300 /* 300ms */
#endif
#if defined(STM32F4)
extern uint32_t _sram;
extern uint32_t _heap_start;
#if defined(SDRAM)
#define _IS_DMA_BUFFER(addr)                                                   \
  (((((intptr_t)(addr)) & 0xFF000000) == (((intptr_t)&_sram) & 0xFF000000)) || \
   ((((intptr_t)(addr)) & 0xFC000000) ==                                       \
    (((intptr_t)&_heap_start) & 0xFC000000)))
#else
#define _IS_DMA_BUFFER(addr) \
  ((((intptr_t)(addr)) & 0xFF000000) == (((intptr_t)&_sram) & 0xFF000000))
#endif
#elif defined(STM32H7)
// STM32H750: SDRAM excluded on purpose — DMA into SDRAM can cause
// SDMMC FIFO overruns, so SDRAM buffers are bounced through scratch.
extern uint32_t _sram;
extern uint32_t _s_dram;
#define _IS_DMA_BUFFER(addr)                                                   \
  (((((intptr_t)(addr)) & 0xFF000000) == (((intptr_t)&_sram) & 0xFF000000)) || \
   ((((intptr_t)(addr)) & 0xFFF60000) ==                                       \
    (((intptr_t)&_s_dram) & 0xFFF60000)))
#elif defined(STM32H7RS)
extern uint32_t _sram;
extern uint32_t _s_dram;
extern uint32_t _heap_start;
#define _IS_DMA_BUFFER(addr)                                                   \
  (((((intptr_t)(addr)) & 0xFF000000) == (((intptr_t)&_sram) & 0xFF000000)) || \
   ((((intptr_t)(addr)) & 0xFFF60000) ==                                       \
    (((intptr_t)&_s_dram) & 0xFFF60000)) ||                                    \
   ((((intptr_t)(addr)) & 0xFC000000) ==                                       \
    (((intptr_t)&_heap_start) & 0xFC000000)))
#else
#define _IS_DMA_BUFFER(addr) (true)
#endif

#define _IS_ALIGNED(addr) (((intptr_t)(addr) & 3U) == 0U)

// HAL state
static SD_HandleTypeDef sdio;
#if defined(SD_SDIO_DMA)
#if defined(STM32H7) || defined(STM32H7RS) || defined(STM32H5)
static_assert(false,"H7/H5 use dedicated DMA controler");
#else
static DMA_HandleTypeDef sdioTxDma;
#endif
#endif

// Disk status
static volatile uint32_t WriteStatus;
static volatile uint32_t ReadStatus;

static void _sd_sdio_clk_enable(SD_SDIO_TypeDef* periph)
{
#if defined(SDMMC1)
  if (periph == SDMMC1) {
    __HAL_RCC_SDMMC1_CLK_ENABLE();
#if defined(SDMMC2)
  } else if(periph == SDMMC2) {
    __HAL_RCC_SDMMC2_CLK_ENABLE();
#endif
  }
#else
  (void)periph;
  __HAL_RCC_SDIO_CLK_ENABLE();
#endif
}

static void sdio_low_level_init(void)
{
  _sd_sdio_clk_enable(currentSD.periph);

  // data pins
  gpio_init(currentSD.D0, GPIO_IN_PU, GPIO_PIN_SPEED_VERY_HIGH);
  gpio_set_af(currentSD.D0, currentSD.AF_D0);

  gpio_init(currentSD.D1, GPIO_IN_PU, GPIO_PIN_SPEED_VERY_HIGH);
  gpio_set_af(currentSD.D1, currentSD.AF_D1);

  gpio_init(currentSD.D2, GPIO_IN_PU, GPIO_PIN_SPEED_VERY_HIGH);
  gpio_set_af(currentSD.D2, currentSD.AF_D2);

  gpio_init(currentSD.D3, GPIO_IN_PU, GPIO_PIN_SPEED_VERY_HIGH);
  gpio_set_af(currentSD.D3, currentSD.AF_D3);

  gpio_init(currentSD.CMD, GPIO_IN_PU, GPIO_PIN_SPEED_VERY_HIGH);
  gpio_set_af(currentSD.CMD, currentSD.AF_CMD);

  gpio_init(currentSD.CLK, GPIO_IN_PU, GPIO_PIN_SPEED_VERY_HIGH);
  gpio_set_af(currentSD.CLK, currentSD.AF_CLK);

#if defined(SD_SDIO_HAS_TRANSCEIVER)
  gpio_init_af(SD_SDIO_PIN_CKIN, SD_SDIO_AF_CKIN, GPIO_PIN_SPEED_HIGH);
  gpio_init_af(SD_SDIO_PIN_CDIR, SD_SDIO_AF_CDIR, GPIO_PIN_SPEED_HIGH);
  gpio_init_af(SD_SDIO_PIN_D0DIR, SD_SDIO_AF_D0DIR, GPIO_PIN_SPEED_HIGH);
  gpio_init_af(SD_SDIO_PIN_D123DIR, SD_SDIO_AF_D123DIR, GPIO_PIN_SPEED_HIGH);
#endif

  // SDIO Interrupt ENABLE
  NVIC_SetPriority(currentSD.IRQn, 0);
  NVIC_EnableIRQ(currentSD.IRQn);

#if defined(SD_SDIO_DMA)
  // Init SDIO DMA instance
  sdioTxDma.Instance = SD_SDIO_DMA_STREAM;
  sdioTxDma.Init.Channel = SD_SDIO_DMA_CHANNEL;
  sdioTxDma.Init.PeriphInc = DMA_PINC_DISABLE;
  sdioTxDma.Init.MemInc = DMA_MINC_ENABLE;
  sdioTxDma.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  sdioTxDma.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
  sdioTxDma.Init.Mode = DMA_PFCTRL;
  sdioTxDma.Init.Priority = DMA_PRIORITY_VERY_HIGH;
  sdioTxDma.Init.FIFOMode = DMA_FIFOMODE_ENABLE;
  sdioTxDma.Init.FIFOThreshold = DMA_FIFO_THRESHOLD_FULL;
  sdioTxDma.Init.MemBurst = DMA_MBURST_INC4;
  sdioTxDma.Init.PeriphBurst = DMA_PBURST_INC4;

  stm32_dma_enable_clock(SD_SDIO_DMA);
  HAL_DMA_Init(&sdioTxDma);

  __HAL_LINKDMA(&sdio, hdmatx, sdioTxDma);
  __HAL_LINKDMA(&sdio, hdmarx, sdioTxDma);

  // DMA2 STREAMx Interrupt ENABLE
  NVIC_SetPriority(SD_SDIO_DMA_IRQn, 0);
  NVIC_EnableIRQ(SD_SDIO_DMA_IRQn);
#endif
}

HAL_SD_CardInfoTypeDef cardInfo;
static DSTATUS sdio_initialize(BYTE lun)
{
#if defined(SD2_PRESENT_GPIO)
  /* Define active SD */
  // SD_SDIO2_ONLY: no internal SDMMC1 to fall back to, always use the reader
#if !defined(SD_SDIO2_ONLY)
  if (gpio_read(SD2_PRESENT_GPIO) == 0)
#endif
  {
    currentSD.periph = SDMMC2;
    currentSD.D0 = SD2_SDIO_PIN_D0;
    currentSD.AF_D0 = SD2_SDIO_AF_D0;
    currentSD.D1 = SD2_SDIO_PIN_D1;
    currentSD.AF_D1 = SD2_SDIO_AF_D1;
    currentSD.D2 = SD2_SDIO_PIN_D2;
    currentSD.AF_D2 = SD2_SDIO_AF_D2;
    currentSD.D3 = SD2_SDIO_PIN_D3;
    currentSD.AF_D3 = SD2_SDIO_AF_D3;
    currentSD.CMD = SD2_SDIO_PIN_CMD;
    currentSD.AF_CMD = SD2_SDIO_AF_CMD;
    currentSD.CLK = SD2_SDIO_PIN_CLK;
    currentSD.AF_CLK = SD2_SDIO_AF_CLK;
    currentSD.IRQn = SDMMC2_IRQn;
    currentSD.SD_CLK_DIV = SD2_SDIO_TRANSFER_CLK_DIV;
  }
#endif

  /* SDIO Peripheral Low Level Init */
  sdio_low_level_init();

  /*!< Configure the SDIO peripheral */
  /*!< SDIO_CK = SDIOCLK / (SDIO_TRANSFER_CLK_DIV + 2) */
  /*!< on STM32F4xx devices, SDIOCLK is fixed to 48MHz */

  sdio.Instance = currentSD.periph;
  sdio.Init.ClockEdge = SD_SDIO_CLOCK_EDGE_RISING;
  sdio.Init.ClockPowerSave = SD_SDIO_CLOCK_POWER_SAVE_DISABLE;
  sdio.Init.BusWide = SD_SDIO_BUS_WIDE_1B;
  sdio.Init.HardwareFlowControl = SD_SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
#if ( USE_SD_TRANSCEIVER > 0U )
  sdio.Init.TranceiverPresent = SDMMC_TRANSCEIVER_PRESENT;
#endif
#if defined(SD_SDIO_CLOCK_BYPASS_DISABLE)
  sdio.Init.ClockBypass = SD_SDIO_CLOCK_BYPASS_DISABLE;
#endif
  sdio.Init.ClockDiv = currentSD.SD_CLK_DIV;

  HAL_StatusTypeDef halStatus = HAL_SD_Init(&sdio);
  if (halStatus != HAL_OK) {
    TRACE("HAL_SD_Init() status=%d", halStatus);
    /*!< CMD Response TimeOut (wait for CMDSENT flag) */
    return STA_NOINIT;
  }

  HAL_StatusTypeDef es = HAL_SD_GetCardInfo(&sdio, &cardInfo);
  if(es != HAL_OK) {
    return STA_NOINIT;
  }

  halStatus = HAL_SD_ConfigWideBusOperation(&sdio, SD_SDIO_BUS_WIDE_4B);
  if (halStatus != HAL_OK) {
    TRACE("HAL_SD_ConfigWideBusOperation() status=%d", halStatus);
  } else {
    TRACE("SD Bus width successfully set to 4 bits");
  }

  TRACE("SD card info:");
  TRACE("type: %u", (uint32_t)(cardInfo.CardType));
  TRACE("class: %u", (uint32_t)(cardInfo.Class));
  TRACE("block nbr size: %u", (uint32_t)(cardInfo.BlockNbr));
  TRACE("block size: %u", (uint32_t)(cardInfo.BlockSize));

  return RES_OK;
}

// DMA scratch buffer used in case the input buffer is not aligned.
// On STM32H750 it also handles SDRAM-targeted reads: the SDMMC FIFO
// overruns when DMA writes directly to the comparatively slow SDRAM,
// so those reads are bounced through internal SRAM in 8 KB chunks.
#if defined(STM32H7)
#define SCRATCH_SECTORS 16
#else
#define SCRATCH_SECTORS 1
#endif
static uint8_t scratch[SCRATCH_SECTORS * BLOCK_SIZE] __DMA;

typedef enum
{
  SD_TRANSFER_OK  = 0,
  SD_TRANSFER_BUSY = 1,
  SD_TRANSFER_ERROR
} SDTransferState;

static SDTransferState sdio_check_card_state()
{
  HAL_SD_CardStateTypeDef cardstate = HAL_SD_GetCardState(&sdio);

  if (cardstate == HAL_SD_CARD_TRANSFER) {
    return SD_TRANSFER_OK;
  }
  else if (cardstate == HAL_SD_CARD_ERROR) {
    return SD_TRANSFER_ERROR;
  }

  return SD_TRANSFER_BUSY;
}

static int sdio_check_card_state_with_timeout(uint32_t timeout)
{
  uint32_t timer = HAL_GetTick();
  /* block until SDIO IP is ready again or a timeout occur */
  while(HAL_GetTick() - timer < timeout) {
    auto state = sdio_check_card_state();
    if (state != SD_TRANSFER_BUSY) {
      if (state != SD_TRANSFER_OK) {
        STALL_DIAG_SD_COUNT(state_error);
        STALL_DIAG_SD_ERROR(6, sdio.ErrorCode, 0);
      }
      return state == SD_TRANSFER_OK ? 0 : -1;
    }
  }

  STALL_DIAG_SD_COUNT(state_timeout);
  STALL_DIAG_SD_ERROR(5, sdio.ErrorCode, 0);
  return -1;
}

static DSTATUS sdio_status(BYTE lun)
{
  DSTATUS stat = RES_OK;

#if defined(SD_SDIO2_ONLY)
  // Single SDMMC2 reader: card-detect is just the present pin
  if (gpio_read(SD2_PRESENT_GPIO)) {
    stat |= STA_NODISK;
  }
#elif defined(SD2_PRESENT_GPIO)
  if (currentSD.periph == SDMMC2 && gpio_read(SD2_PRESENT_GPIO)) {
    stat |= STA_NODISK;
  }
#elif defined(SD_PRESENT_GPIO)
  if (gpio_read(SD_PRESENT_GPIO)) {
    stat |= STA_NODISK;
  }
#endif

  return stat;
}

// HAL_SD_ReadBlocks_DMA() arms the data path and the DMA, sends the read
// command and then polls for the command response. Once the card has the
// command, the data arrives and the DMA completes on its own, and the DMA
// completion interrupt (SD_DMAReceiveCplt) sends CMD12 for a multi-block read
// and clears the command flags. If the calling task is preempted between
// sending the command and seeing its response for longer than the data phase
// (~0.7 ms for 16 sectors), the response flags are gone when it resumes and it
// spins until the HAL's command timeout: 5 s counted in loop iterations, which
// only advance while it runs, so minutes when higher priority tasks keep the
// CPU. Holding off task switches for the command phase (microseconds) closes
// that window.
static HAL_StatusTypeDef _start_read_dma(BYTE* buff, DWORD sector, UINT count)
{
#if !defined(BOOT)
  scheduler_suspend();
#endif
  HAL_StatusTypeDef res = HAL_SD_ReadBlocks_DMA(&sdio, buff, sector, count);
#if !defined(BOOT)
  scheduler_resume();
#endif
  return res;
}

static DRESULT _read_dma(BYTE* buff, DWORD sector, UINT count)
{
  ReadStatus = 0;

#if __CORTEX_M >= 0x07 && !defined(STM32H5)
  SCB_CleanInvalidateDCache_by_Addr(buff, count * 512);
#endif

  STALL_DIAG_SD_COUNT(reads);
  if (_start_read_dma(buff, sector, count) != HAL_OK) {
    STALL_DIAG_SD_COUNT(read_hal_err);
    STALL_DIAG_SD_ERROR(1, sdio.ErrorCode, sector);
    TRACE("SD ReadBlocks failed (s:%u/c:%u)", sector, (uint32_t)count);
    return RES_ERROR;
  }

  // Wait for the reading process to complete or a timeout to occur
  uint32_t timeout = HAL_GetTick();
  while((ReadStatus == 0) && ((HAL_GetTick() - timeout) < SD_TIMEOUT));

  if (ReadStatus == 0) {
    STALL_DIAG_SD_COUNT(read_timeout);
    STALL_DIAG_SD_ERROR(2, sdio.ErrorCode, sector);
    TRACE("SD read timeout (s:%u c:%u)", sector, (uint32_t)count);
    return RES_ERROR;
  }

  ReadStatus = 0;
  return RES_OK;
}

static DRESULT _sdio_read(BYTE lun, BYTE * buff, DWORD sector, UINT count)
{
  DRESULT res = RES_OK;

  if (sdio_check_card_state_with_timeout(SD_TIMEOUT) < 0) {
    return RES_ERROR;
  }

  if (!_IS_DMA_BUFFER(buff) || !_IS_ALIGNED(buff)) {
    while (count) {
      UINT chunk = (count > SCRATCH_SECTORS) ? SCRATCH_SECTORS : count;
      res = _read_dma(scratch, sector, chunk);
      if (res != RES_OK) break;
      memcpy(buff, scratch, chunk * BLOCK_SIZE);
      buff   += chunk * BLOCK_SIZE;
      sector += chunk;
      count  -= chunk;
    }
    return res;
  }

  res = _read_dma(buff, sector, count);
  if (res != RES_OK) return res;

  if (sdio_check_card_state_with_timeout(SD_TIMEOUT) < 0) {
    TRACE("SD getstatus timeout, s:%u c:%u", sector, (uint32_t)count);
    return RES_ERROR;
  }

  return RES_OK;
}

static DRESULT _write_dma(const BYTE *buff, DWORD sector, UINT count)
{
#if __CORTEX_M >= 0x07 && !defined(STM32H5)
  SCB_CleanDCache_by_Addr((void *)buff, count * 512);
#endif

  WriteStatus = 0;
  STALL_DIAG_SD_COUNT(writes);
  if (HAL_SD_WriteBlocks_DMA(&sdio, (uint8_t*)buff, sector, count) != HAL_OK) {
    STALL_DIAG_SD_COUNT(write_hal_err);
    STALL_DIAG_SD_ERROR(3, sdio.ErrorCode, sector);
    TRACE("SD WriteBlocks failed (s:%u/c:%u)", sector, (uint32_t)count);
    return RES_ERROR;
  }

  // Wait that the writing process is completed or a timeout occurs
  uint32_t timeout = HAL_GetTick();
  while((WriteStatus == 0) && ((HAL_GetTick() - timeout) < SD_TIMEOUT));

  if (WriteStatus == 0) {
    STALL_DIAG_SD_COUNT(write_timeout);
    STALL_DIAG_SD_ERROR(4, sdio.ErrorCode, sector);
    TRACE("SD write timeout (s:%u/c:%u)", sector, (uint32_t)count);
    return RES_ERROR;
  }

  WriteStatus = 0;
  return RES_OK;
}

static DRESULT _sdio_write(BYTE lun, const BYTE *buff, DWORD sector, UINT count)
{
  DRESULT res = RES_OK;

  if (sdio_check_card_state_with_timeout(SD_TIMEOUT) < 0) {
    return RES_ERROR;
  }

  if (!_IS_DMA_BUFFER(buff) || !_IS_ALIGNED(buff)) {
    while (count--) {
      memcpy(scratch, buff, BLOCK_SIZE);
      res = _write_dma((BYTE *)scratch, sector++, 1);
      if (res != RES_OK) break;
      buff += BLOCK_SIZE;

      if (sdio_check_card_state_with_timeout(SD_TIMEOUT) < 0) {
        return RES_ERROR;
      }
    }
    return res;
  }

  res = _write_dma(buff, sector, count);
  if (res != RES_OK) return res;

  if (sdio_check_card_state_with_timeout(SD_TIMEOUT) < 0) {
    TRACE("SD getstatus timeout, s:%u c: %u", sector, (uint32_t)count);
    return RES_ERROR;
  }

  return RES_OK;
}

static DRESULT sdio_read(BYTE lun, BYTE* buff, DWORD sector, UINT count)
{
#if defined(STALL_DIAG)
  uint32_t start = HAL_GetTick();
  DRESULT res = _sdio_read(lun, buff, sector, count);
  STALL_DIAG_SD_MAX(read_max_ms, HAL_GetTick() - start);
  return res;
#else
  return _sdio_read(lun, buff, sector, count);
#endif
}

static DRESULT sdio_write(BYTE lun, const BYTE* buff, DWORD sector,
                          UINT count)
{
#if defined(STALL_DIAG)
  uint32_t start = HAL_GetTick();
  DRESULT res = _sdio_write(lun, buff, sector, count);
  STALL_DIAG_SD_MAX(write_max_ms, HAL_GetTick() - start);
  return res;
#else
  return _sdio_write(lun, buff, sector, count);
#endif
}

static DRESULT sdio_get_sector_count(DWORD* sectors)
{
  HAL_SD_CardInfoTypeDef cardInfo;
  if(HAL_SD_GetCardInfo(&sdio, &cardInfo) != HAL_OK) {
    return RES_ERROR;
  }

  *sectors = cardInfo.LogBlockNbr;
  return RES_OK;
}

static DRESULT sdio_get_sector_size(DWORD* sector_size)
{
  HAL_SD_CardInfoTypeDef cardInfo;
  if(HAL_SD_GetCardInfo(&sdio, &cardInfo) != HAL_OK) {
    return RES_ERROR;
  }

  *sector_size = cardInfo.LogBlockSize;
  return RES_OK;
}

static DRESULT sdio_get_block_size(DWORD* block_size)
{
  DWORD sector_size;
  DRESULT res = sdio_get_sector_size(&sector_size);
  if (res == RES_OK) {
    *block_size = sector_size / BLOCK_SIZE;
  }
  return res;
}

DRESULT sdio_ioctl(BYTE lun, BYTE ctrl, void *buff)
{
  DRESULT res = RES_OK;
  switch (ctrl) {
    case GET_SECTOR_COUNT : /* Get number of sectors on the disk (DWORD) */
      res = sdio_get_sector_count((DWORD*)buff);
      break;

    case GET_SECTOR_SIZE :  /* Get R/W sector size (WORD) */
      res = sdio_get_sector_size((DWORD*)buff);
      break;

    case GET_BLOCK_SIZE :   /* Get erase block size in unit of sector (DWORD) */
      res = sdio_get_block_size((DWORD*)buff);
      break;

    case CTRL_SYNC:
      /* Complete pending write process */
    {
#if defined(STALL_DIAG)
      uint32_t start = HAL_GetTick();
      STALL_DIAG_SD_COUNT(syncs);
#endif
      while (sdio_check_card_state() == SD_TRANSFER_BUSY);
#if defined(STALL_DIAG)
      STALL_DIAG_SD_MAX(sync_max_ms, HAL_GetTick() - start);
#endif
    } break;

    default:
      break;
  }

  return res;
}
const diskio_driver_t sdio_diskio_driver = {
  .initialize = sdio_initialize,
  .status = sdio_status,
  .read = sdio_read,
  .write = sdio_write,
  .ioctl = sdio_ioctl,
};
/**
* @brief Tx Transfer completed callbacks
* @param hsd: SD handle
* @retval None
*/

extern "C" void HAL_SD_ErrorCallback(SD_HandleTypeDef *hsd)
{
  UNUSED(hsd);
  STALL_DIAG_SD_COUNT(error_cb);
  STALL_DIAG_SD_ERROR(7, hsd->ErrorCode, 0);
  WriteStatus = 2;
}

#if defined(STALL_DIAG) && !defined(BOOT)
void stallDiagSdHal(uint32_t out[5])
{
  out[0] = sdio.State;
  out[1] = sdio.ErrorCode;
  out[2] = sdio.Context;
  out[3] = ReadStatus;
  out[4] = WriteStatus;
}
#endif

extern "C" void HAL_SD_TxCpltCallback(SD_HandleTypeDef *hsd)
{
  UNUSED(hsd);
  WriteStatus = 1;
}

/**
* @brief Rx Transfer completed callbacks
* @param hsd: SD handle
* @retval None
*/

extern "C" void HAL_SD_RxCpltCallback(SD_HandleTypeDef *hsd)
{
  UNUSED(hsd);
  ReadStatus = 1;
}

#if defined(SDMMC1)
#if defined(SDMMC1)
extern "C" void SDMMC1_IRQHandler(void)
{
  DEBUG_INTERRUPT(INT_SDIO);
  HAL_SD_IRQHandler(&sdio);
}
#endif
#if defined(SDMMC2) && defined(SD2_PRESENT_GPIO)
extern "C" void SDMMC2_IRQHandler(void)
{
  DEBUG_INTERRUPT(INT_SDIO);
  HAL_SD_IRQHandler(&sdio);
}
#endif
#else
extern "C" void SD_SDIO_IRQHandler(void)
{
  DEBUG_INTERRUPT(INT_SDIO);
  HAL_SD_IRQHandler(&sdio);
}
#endif
#if defined(SD_SDIO_DMA)
extern "C" void SD_SDIO_DMA_IRQHANDLER(void)
{
  DEBUG_INTERRUPT(INT_SDIO_DMA);
  HAL_DMA_IRQHandler(&sdioTxDma);
}
#endif

#endif
