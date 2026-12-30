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

// RadioMaster AX12 RC MCU (AT32F403ARCT7) pins and peripherals.

#pragma once

// Clocks (system_clock.c), 1 ms tick (TMR9) and mixer scheduler (TMR10), from
// boards/hw_defs/ax12.json. Both timers are on APB2, and share their interrupt
// with TMR1, which is not used.
#include "hal_settings.h"
#define MS_TIMER_FREQ                   (PERI2_FREQUENCY * TIMER_MULT_APB2)

// ADC1 (DMA1 CH1)
#define ADC_GPIO_PIN_STICK_RV           GPIO_PIN(GPIOA, 0)  // inverted
#define ADC_CHANNEL_STICK_RV            0
#define ADC_GPIO_PIN_STICK_RH           GPIO_PIN(GPIOA, 1)
#define ADC_CHANNEL_STICK_RH            1
#define ADC_GPIO_PIN_STICK_LV           GPIO_PIN(GPIOA, 4)  // throttle
#define ADC_CHANNEL_STICK_LV            4
#define ADC_GPIO_PIN_STICK_LH           GPIO_PIN(GPIOA, 5)  // inverted
#define ADC_CHANNEL_STICK_LH            5
#define ADC_GPIO_PIN_POT2               GPIO_PIN(GPIOA, 6)  // S2, inverted
#define ADC_CHANNEL_POT2                6
#define ADC_GPIO_PIN_POT1               GPIO_PIN(GPIOA, 7)  // S1, inverted
#define ADC_CHANNEL_POT1                7
#define ADC_GPIO_PIN_BATT               GPIO_PIN(GPIOC, 4)  // 1:2 divider
#define ADC_CHANNEL_BATT                14
#define ADC_DMA_CHANNEL                 DMA1_CHANNEL1
#define ADC_DMA_IRQn                    DMA1_Channel1_IRQn
#define ADC_DMA_IRQHandler              DMA1_Channel1_IRQHandler
#define ADC_SAMPLE_TIME                 ADC_SAMPLETIME_41_5

// Key/LED matrix. Strobes S0-S4 (push-pull, low one at a time while scanning
// keys, LED anodes in the LED phases), senses K0-K4 (input pull-up, active low;
// K0-K2 are the LED cathodes in the LED phases).
// PB0-PB7 share GPIOB CFGLR with the key/LED tick (priority 0): after
// keysInit() only gpio_set/gpio_clear on these pins, no gpio_init
// (key_driver.cpp).
#define KEYS_STROBE0_GPIO               GPIO_PIN(GPIOA, 15)
#define KEYS_STROBE1_GPIO               GPIO_PIN(GPIOC, 12)
#define KEYS_STROBE2_GPIO               GPIO_PIN(GPIOD, 2)
#define KEYS_STROBE3_GPIO               GPIO_PIN(GPIOC, 0)
#define KEYS_STROBE4_GPIO               GPIO_PIN(GPIOC, 1)
#define KEYS_SENSE0_GPIO                GPIO_PIN(GPIOB, 7)
#define KEYS_SENSE1_GPIO                GPIO_PIN(GPIOB, 6)
#define KEYS_SENSE2_GPIO                GPIO_PIN(GPIOB, 5)
#define KEYS_SENSE3_GPIO                GPIO_PIN(GPIOB, 4)
#define KEYS_SENSE4_GPIO                GPIO_PIN(GPIOB, 3)
#define LEDS_ENABLE_GPIO                GPIO_PIN(GPIOC, 2)   // high = LEDs lit

// Charge state signals to Android, active low
#define CHARGE_STATE1_GPIO              GPIO_PIN(GPIOB, 1)
#define CHARGE_STATE2_GPIO              GPIO_PIN(GPIOB, 2)

// Internal ELRS module (ESP32 + LR1121): CRSF on USART3, full duplex.
// Index 3: 1,870,000 baud.
#define DEFAULT_INT_CROSSFIRE_BR_IDX    3
#define INTMODULE_PWR_GPIO              GPIO_PIN(GPIOB, 9)
#define INTMODULE_BOOTCMD_GPIO          GPIO_PIN(GPIOB, 0)  // ESP32 GPIO0, open drain
#define INTMODULE_TX_GPIO               GPIO_PIN(GPIOB, 10)
#define INTMODULE_RX_GPIO               GPIO_PIN(GPIOB, 11)
#define INTMODULE_USART                 USART3
#define INTMODULE_USART_IRQn            USART3_IRQn
#define INTMODULE_TX_DMA_CHANNEL        DMA1_CHANNEL2
#define INTMODULE_RX_DMA_CHANNEL        DMA1_CHANNEL3

// External module bay: half duplex on the same USART, so only one of both
// modules can run. Only CRSF and Multi modules can use the bay. The direction pin
// is high while the RT sends; it is also the output of the internal module, so it
// may be an output here only while that one has no supply. PB8 and PC15 are
// switched together.
#define MUTUALLY_EXCLUSIVE_MODULES
#define EXTMODULE_USART                 USART3
#define EXTMODULE_DATA_GPIO             GPIO_PIN(GPIOB, 10)
#define EXTMODULE_DIR_GPIO              GPIO_PIN(GPIOB, 11)
#define EXTMODULE_PWR_GPIO              GPIO_PIN(GPIOB, 8)
#define EXTMODULE_EN_GPIO               GPIO_PIN(GPIOC, 15)
// A Multi module receives on a line of its own and answers on the data line, both
// without inversion
#define EXTMODULE_MULTI_USART           UART4
#define EXTMODULE_MULTI_USART_IRQn      UART4_IRQn
#define EXTMODULE_MULTI_TX_GPIO         GPIO_PIN(GPIOC, 10)
#define EXTMODULE_MULTI_TX_DMA_CHANNEL  DMA2_CHANNEL5

// Android link (USART1, Android ttyS0)
#include "hal_link.h"
// Images of the RT in the flash: RT_STORE in layout.ld
#define RTIF_STORE_ADDR                 0x08038800
#define RTIF_STORE_ERASE_UNIT           2048
#define RTIF_STORE_PROG_UNIT            4
// The data sheet states an endurance of at least 100 000 erase cycles
#define RTIF_STORE_INTERVAL_S           900
#define ANDROID_TX_GPIO                 GPIO_PIN(GPIOA, 9)
#define ANDROID_RX_GPIO                 GPIO_PIN(GPIOA, 10)
#define ANDROID_USART                   USART1
#define ANDROID_USART_IRQn              USART1_IRQn
#define ANDROID_TX_DMA_CHANNEL          DMA1_CHANNEL4
#define ANDROID_RX_DMA_CHANNEL          DMA1_CHANNEL5

// Select lines of the HDMI input switch
#define HDMI_SELECT1_GPIO               GPIO_PIN(GPIOC, 13)  // high
#define HDMI_SELECT2_GPIO               GPIO_PIN(GPIOC, 14)  // low
