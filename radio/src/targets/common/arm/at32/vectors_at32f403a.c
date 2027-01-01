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

// AT32F403A (AT32F403Axx) vector table, generated from the IRQn_Type list of
// the Artery device header. Handlers are weak aliases of Default_Handler.

#include "at32_cmsis.h"

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))

typedef void (*isr_t)(void);
extern uint32_t _estack;

void Default_Handler(void)
{
  while (1) {}
}

void Reset_Handler(void);
WEAK_DEFAULT void NMI_Handler(void);
WEAK_DEFAULT void HardFault_Handler(void);
WEAK_DEFAULT void MemManage_Handler(void);
WEAK_DEFAULT void BusFault_Handler(void);
WEAK_DEFAULT void UsageFault_Handler(void);
WEAK_DEFAULT void SVC_Handler(void);
WEAK_DEFAULT void DebugMon_Handler(void);
WEAK_DEFAULT void PendSV_Handler(void);
WEAK_DEFAULT void SysTick_Handler(void);
WEAK_DEFAULT void WWDT_IRQHandler(void);
WEAK_DEFAULT void PVM_IRQHandler(void);
WEAK_DEFAULT void TAMPER_IRQHandler(void);
WEAK_DEFAULT void RTC_IRQHandler(void);
WEAK_DEFAULT void FLASH_IRQHandler(void);
WEAK_DEFAULT void CRM_IRQHandler(void);
WEAK_DEFAULT void EXINT0_IRQHandler(void);
WEAK_DEFAULT void EXINT1_IRQHandler(void);
WEAK_DEFAULT void EXINT2_IRQHandler(void);
WEAK_DEFAULT void EXINT3_IRQHandler(void);
WEAK_DEFAULT void EXINT4_IRQHandler(void);
WEAK_DEFAULT void DMA1_Channel1_IRQHandler(void);
WEAK_DEFAULT void DMA1_Channel2_IRQHandler(void);
WEAK_DEFAULT void DMA1_Channel3_IRQHandler(void);
WEAK_DEFAULT void DMA1_Channel4_IRQHandler(void);
WEAK_DEFAULT void DMA1_Channel5_IRQHandler(void);
WEAK_DEFAULT void DMA1_Channel6_IRQHandler(void);
WEAK_DEFAULT void DMA1_Channel7_IRQHandler(void);
WEAK_DEFAULT void ADC1_2_IRQHandler(void);
WEAK_DEFAULT void USBFS_H_CAN1_TX_IRQHandler(void);
WEAK_DEFAULT void USBFS_L_CAN1_RX0_IRQHandler(void);
WEAK_DEFAULT void CAN1_RX1_IRQHandler(void);
WEAK_DEFAULT void CAN1_SE_IRQHandler(void);
WEAK_DEFAULT void EXINT9_5_IRQHandler(void);
WEAK_DEFAULT void TMR1_BRK_TMR9_IRQHandler(void);
WEAK_DEFAULT void TMR1_OVF_TMR10_IRQHandler(void);
WEAK_DEFAULT void TMR1_TRG_HALL_TMR11_IRQHandler(void);
WEAK_DEFAULT void TMR1_CH_IRQHandler(void);
WEAK_DEFAULT void TMR2_GLOBAL_IRQHandler(void);
WEAK_DEFAULT void TMR3_GLOBAL_IRQHandler(void);
WEAK_DEFAULT void TMR4_GLOBAL_IRQHandler(void);
WEAK_DEFAULT void I2C1_EVT_IRQHandler(void);
WEAK_DEFAULT void I2C1_ERR_IRQHandler(void);
WEAK_DEFAULT void I2C2_EVT_IRQHandler(void);
WEAK_DEFAULT void I2C2_ERR_IRQHandler(void);
WEAK_DEFAULT void SPI1_IRQHandler(void);
WEAK_DEFAULT void SPI2_I2S2EXT_IRQHandler(void);
WEAK_DEFAULT void USART1_IRQHandler(void);
WEAK_DEFAULT void USART2_IRQHandler(void);
WEAK_DEFAULT void USART3_IRQHandler(void);
WEAK_DEFAULT void EXINT15_10_IRQHandler(void);
WEAK_DEFAULT void RTCAlarm_IRQHandler(void);
WEAK_DEFAULT void USBFSWakeUp_IRQHandler(void);
WEAK_DEFAULT void TMR8_BRK_TMR12_IRQHandler(void);
WEAK_DEFAULT void TMR8_OVF_TMR13_IRQHandler(void);
WEAK_DEFAULT void TMR8_TRG_HALL_TMR14_IRQHandler(void);
WEAK_DEFAULT void TMR8_CH_IRQHandler(void);
WEAK_DEFAULT void ADC3_IRQHandler(void);
WEAK_DEFAULT void XMC_IRQHandler(void);
WEAK_DEFAULT void SDIO1_IRQHandler(void);
WEAK_DEFAULT void TMR5_GLOBAL_IRQHandler(void);
WEAK_DEFAULT void SPI3_I2S3EXT_IRQHandler(void);
WEAK_DEFAULT void UART4_IRQHandler(void);
WEAK_DEFAULT void UART5_IRQHandler(void);
WEAK_DEFAULT void TMR6_GLOBAL_IRQHandler(void);
WEAK_DEFAULT void TMR7_GLOBAL_IRQHandler(void);
WEAK_DEFAULT void DMA2_Channel1_IRQHandler(void);
WEAK_DEFAULT void DMA2_Channel2_IRQHandler(void);
WEAK_DEFAULT void DMA2_Channel3_IRQHandler(void);
WEAK_DEFAULT void DMA2_Channel4_5_IRQHandler(void);
WEAK_DEFAULT void SDIO2_IRQHandler(void);
WEAK_DEFAULT void I2C3_EVT_IRQHandler(void);
WEAK_DEFAULT void I2C3_ERR_IRQHandler(void);
WEAK_DEFAULT void SPI4_IRQHandler(void);
WEAK_DEFAULT void CAN2_TX_IRQHandler(void);
WEAK_DEFAULT void CAN2_RX0_IRQHandler(void);
WEAK_DEFAULT void CAN2_RX1_IRQHandler(void);
WEAK_DEFAULT void CAN2_SE_IRQHandler(void);
WEAK_DEFAULT void ACC_IRQHandler(void);
WEAK_DEFAULT void USBFS_MAPH_IRQHandler(void);
WEAK_DEFAULT void USBFS_MAPL_IRQHandler(void);
WEAK_DEFAULT void DMA2_Channel6_7_IRQHandler(void);
WEAK_DEFAULT void USART6_IRQHandler(void);
WEAK_DEFAULT void UART7_IRQHandler(void);
WEAK_DEFAULT void UART8_IRQHandler(void);

__attribute__((section(".isr_vector"), used))
const isr_t _isr_vector[] = {
  [0] = (isr_t)&_estack,
  [1] = Reset_Handler,
  [2] = NMI_Handler,
  [3] = HardFault_Handler,
  [4] = MemManage_Handler,
  [5] = BusFault_Handler,
  [6] = UsageFault_Handler,
  [11] = SVC_Handler,
  [12] = DebugMon_Handler,
  [14] = PendSV_Handler,
  [15] = SysTick_Handler,
  [WWDT_IRQn + 16] = WWDT_IRQHandler,
  [PVM_IRQn + 16] = PVM_IRQHandler,
  [TAMPER_IRQn + 16] = TAMPER_IRQHandler,
  [RTC_IRQn + 16] = RTC_IRQHandler,
  [FLASH_IRQn + 16] = FLASH_IRQHandler,
  [CRM_IRQn + 16] = CRM_IRQHandler,
  [EXINT0_IRQn + 16] = EXINT0_IRQHandler,
  [EXINT1_IRQn + 16] = EXINT1_IRQHandler,
  [EXINT2_IRQn + 16] = EXINT2_IRQHandler,
  [EXINT3_IRQn + 16] = EXINT3_IRQHandler,
  [EXINT4_IRQn + 16] = EXINT4_IRQHandler,
  [DMA1_Channel1_IRQn + 16] = DMA1_Channel1_IRQHandler,
  [DMA1_Channel2_IRQn + 16] = DMA1_Channel2_IRQHandler,
  [DMA1_Channel3_IRQn + 16] = DMA1_Channel3_IRQHandler,
  [DMA1_Channel4_IRQn + 16] = DMA1_Channel4_IRQHandler,
  [DMA1_Channel5_IRQn + 16] = DMA1_Channel5_IRQHandler,
  [DMA1_Channel6_IRQn + 16] = DMA1_Channel6_IRQHandler,
  [DMA1_Channel7_IRQn + 16] = DMA1_Channel7_IRQHandler,
  [ADC1_2_IRQn + 16] = ADC1_2_IRQHandler,
  [USBFS_H_CAN1_TX_IRQn + 16] = USBFS_H_CAN1_TX_IRQHandler,
  [USBFS_L_CAN1_RX0_IRQn + 16] = USBFS_L_CAN1_RX0_IRQHandler,
  [CAN1_RX1_IRQn + 16] = CAN1_RX1_IRQHandler,
  [CAN1_SE_IRQn + 16] = CAN1_SE_IRQHandler,
  [EXINT9_5_IRQn + 16] = EXINT9_5_IRQHandler,
  [TMR1_BRK_TMR9_IRQn + 16] = TMR1_BRK_TMR9_IRQHandler,
  [TMR1_OVF_TMR10_IRQn + 16] = TMR1_OVF_TMR10_IRQHandler,
  [TMR1_TRG_HALL_TMR11_IRQn + 16] = TMR1_TRG_HALL_TMR11_IRQHandler,
  [TMR1_CH_IRQn + 16] = TMR1_CH_IRQHandler,
  [TMR2_GLOBAL_IRQn + 16] = TMR2_GLOBAL_IRQHandler,
  [TMR3_GLOBAL_IRQn + 16] = TMR3_GLOBAL_IRQHandler,
  [TMR4_GLOBAL_IRQn + 16] = TMR4_GLOBAL_IRQHandler,
  [I2C1_EVT_IRQn + 16] = I2C1_EVT_IRQHandler,
  [I2C1_ERR_IRQn + 16] = I2C1_ERR_IRQHandler,
  [I2C2_EVT_IRQn + 16] = I2C2_EVT_IRQHandler,
  [I2C2_ERR_IRQn + 16] = I2C2_ERR_IRQHandler,
  [SPI1_IRQn + 16] = SPI1_IRQHandler,
  [SPI2_I2S2EXT_IRQn + 16] = SPI2_I2S2EXT_IRQHandler,
  [USART1_IRQn + 16] = USART1_IRQHandler,
  [USART2_IRQn + 16] = USART2_IRQHandler,
  [USART3_IRQn + 16] = USART3_IRQHandler,
  [EXINT15_10_IRQn + 16] = EXINT15_10_IRQHandler,
  [RTCAlarm_IRQn + 16] = RTCAlarm_IRQHandler,
  [USBFSWakeUp_IRQn + 16] = USBFSWakeUp_IRQHandler,
  [TMR8_BRK_TMR12_IRQn + 16] = TMR8_BRK_TMR12_IRQHandler,
  [TMR8_OVF_TMR13_IRQn + 16] = TMR8_OVF_TMR13_IRQHandler,
  [TMR8_TRG_HALL_TMR14_IRQn + 16] = TMR8_TRG_HALL_TMR14_IRQHandler,
  [TMR8_CH_IRQn + 16] = TMR8_CH_IRQHandler,
  [ADC3_IRQn + 16] = ADC3_IRQHandler,
  [XMC_IRQn + 16] = XMC_IRQHandler,
  [SDIO1_IRQn + 16] = SDIO1_IRQHandler,
  [TMR5_GLOBAL_IRQn + 16] = TMR5_GLOBAL_IRQHandler,
  [SPI3_I2S3EXT_IRQn + 16] = SPI3_I2S3EXT_IRQHandler,
  [UART4_IRQn + 16] = UART4_IRQHandler,
  [UART5_IRQn + 16] = UART5_IRQHandler,
  [TMR6_GLOBAL_IRQn + 16] = TMR6_GLOBAL_IRQHandler,
  [TMR7_GLOBAL_IRQn + 16] = TMR7_GLOBAL_IRQHandler,
  [DMA2_Channel1_IRQn + 16] = DMA2_Channel1_IRQHandler,
  [DMA2_Channel2_IRQn + 16] = DMA2_Channel2_IRQHandler,
  [DMA2_Channel3_IRQn + 16] = DMA2_Channel3_IRQHandler,
  [DMA2_Channel4_5_IRQn + 16] = DMA2_Channel4_5_IRQHandler,
  [SDIO2_IRQn + 16] = SDIO2_IRQHandler,
  [I2C3_EVT_IRQn + 16] = I2C3_EVT_IRQHandler,
  [I2C3_ERR_IRQn + 16] = I2C3_ERR_IRQHandler,
  [SPI4_IRQn + 16] = SPI4_IRQHandler,
  [CAN2_TX_IRQn + 16] = CAN2_TX_IRQHandler,
  [CAN2_RX0_IRQn + 16] = CAN2_RX0_IRQHandler,
  [CAN2_RX1_IRQn + 16] = CAN2_RX1_IRQHandler,
  [CAN2_SE_IRQn + 16] = CAN2_SE_IRQHandler,
  [ACC_IRQn + 16] = ACC_IRQHandler,
  [USBFS_MAPH_IRQn + 16] = USBFS_MAPH_IRQHandler,
  [USBFS_MAPL_IRQn + 16] = USBFS_MAPL_IRQHandler,
  [DMA2_Channel6_7_IRQn + 16] = DMA2_Channel6_7_IRQHandler,
  [USART6_IRQn + 16] = USART6_IRQHandler,
  [UART7_IRQn + 16] = UART7_IRQHandler,
  [UART8_IRQn + 16] = UART8_IRQHandler,
};
