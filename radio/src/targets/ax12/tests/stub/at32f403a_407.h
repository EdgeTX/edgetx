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

// Host stub of the Artery device header for the host tests (run.sh): only
// what flash_driver.cpp, at32_usart_driver.cpp and usb_joystick_driver.cpp use,
// values from at32f403a_407_flash.h and at32f403a_407_usart.h, and the other
// ways to erase or program. All registers are RAM structs, so a test sees what
// was written.

#pragma once

#include <stdint.h>

#define TRUE 1
#define FALSE 0

#define FLASH_BANK1_START_ADDR ((uint32_t)0x08000000)
#define FLASH_BANK1_END_ADDR   ((uint32_t)0x0807FFFF)
#define FLASH_UNLOCK_KEY1      ((uint32_t)0x45670123)
#define FLASH_UNLOCK_KEY2      ((uint32_t)0xCDEF89AB)
#define FLASH_OBF_FLAG         ((uint32_t)0x00000001)
#define FLASH_PRGMERR_FLAG     ((uint32_t)0x00000004)
#define FLASH_EPPERR_FLAG      ((uint32_t)0x00000010)
#define FLASH_ODF_FLAG         ((uint32_t)0x00000020)

void flashStubUnlock(uint32_t key);
void flashStubErase();  // does what the bits say

typedef struct {
  struct {
    uint32_t last;
    void operator=(uint32_t key)
    {
      flashStubUnlock(key);
      last = key;
    }
  } unlock;
  struct {
    uint32_t value;
    operator uint32_t() const { return value; }
    void operator=(uint32_t v) { value &= ~v; }  // rc_w1
  } sts;
  uint32_t addr;
  struct {
    uint32_t fprgm;
    uint32_t secers;
    uint32_t bankers;
    uint32_t usders;
    struct {
      void operator=(uint32_t on)
      {
        if (on) flashStubErase();
      }
    } erstr;
    uint32_t oplk;
  } ctrl_bit;
} flash_type;

extern flash_type flashStub;
#define FLASH (&flashStub)

// ---- at32_usart_driver.cpp

#define __IO volatile

#define USART_FERR_FLAG  ((uint32_t)0x00000002)
#define USART_NERR_FLAG  ((uint32_t)0x00000004)
#define USART_ROERR_FLAG ((uint32_t)0x00000008)
#define USART_IDLEF_FLAG ((uint32_t)0x00000010)
#define USART_TDC_FLAG   ((uint32_t)0x00000040)
#define USART_TDBE_FLAG  ((uint32_t)0x00000080)

typedef struct {
  struct {
    uint32_t value;
    uint32_t writes;
    operator uint32_t() const { return value; }
    void operator=(uint32_t v)  // rc_w0
    {
      value &= v;
      writes++;
    }
  } sts;
  __IO uint32_t dt;
  __IO uint32_t baudr;
  union {
    __IO uint32_t ctrl1;
    struct {
      __IO uint32_t sbf : 1;
      __IO uint32_t rm : 1;
      __IO uint32_t ren : 1;
      __IO uint32_t ten : 1;
      __IO uint32_t idleien : 1;
      __IO uint32_t rdbfien : 1;
      __IO uint32_t tdcien : 1;
      __IO uint32_t tdbeien : 1;
      __IO uint32_t reserved1 : 5;
      __IO uint32_t uen : 1;
    } ctrl1_bit;
  };
  __IO uint32_t ctrl2;
  union {
    __IO uint32_t ctrl3;
    struct {
      __IO uint32_t errien : 1;
      __IO uint32_t irdaen : 1;
      __IO uint32_t irdalp : 1;
      __IO uint32_t slben : 1;
      __IO uint32_t reserved1 : 2;
      __IO uint32_t dmaren : 1;
      __IO uint32_t dmaten : 1;
    } ctrl3_bit;
  };
} usart_type;

extern usart_type usartStub[4];
#define USART1 (&usartStub[0])
#define USART2 (&usartStub[1])
#define USART3 (&usartStub[2])
#define UART4  (&usartStub[3])

typedef struct {
  __IO uint32_t ctrl;
  __IO uint32_t dtcnt;
  __IO uint32_t paddr;
  __IO uint32_t maddr;
} dma_channel_type;

enum { DMA_PRIORITY_LOW = 0, DMA_PRIORITY_VERY_HIGH = 3 };

extern dma_channel_type dmaStub[2][7];  // DMA1, DMA2
#define DMA2_BASE ((uintptr_t)dmaStub[1])

typedef struct {
  union {
    __IO uint32_t apb1en;
    struct {
      __IO uint32_t reserved1 : 23;
      __IO uint32_t usben : 1;
    } apb1en_bit;
  };
  union {
    __IO uint32_t apb2en;
    struct {
      __IO uint32_t reserved1 : 22;
      __IO uint32_t accen : 1;
    } apb2en_bit;
  };
  __IO uint32_t apb1rst, apb2rst;
  struct {
    __IO uint32_t hickdiv : 1;
  } misc1_bit;
  struct {
    __IO uint32_t hick_to_usb : 1;
  } misc3_bit;
  struct {
    __IO uint32_t dma1en : 1;
    __IO uint32_t dma2en : 1;
  } ahben_bit;
} crm_type;

extern crm_type crmStub;
#define CRM (&crmStub)

typedef enum { USBFS_L_CAN1_RX0_IRQn = 20, USART3_IRQn = 39 } IRQn_Type;

void NVIC_SetPriority(IRQn_Type irq, uint32_t priority);
void NVIC_EnableIRQ(IRQn_Type irq);
void NVIC_DisableIRQ(IRQn_Type irq);
void NVIC_ClearPendingIRQ(IRQn_Type irq);
uint32_t NVIC_GetEnableIRQ(IRQn_Type irq);
inline void __DSB() {}
inline void __ISB() {}

struct gpio_type;

// ---- usb_joystick_driver.cpp, with the USB and ACC headers of the library

#if defined(USB_MODULE_ENABLED)
#define GPIOA ((gpio_type*)0x40010800)

typedef uint32_t confirm_state;
typedef uint32_t flag_status;

#define USBFS_BASE ((uintptr_t)&usbStub)
#include "at32f403a_407_usb.h"
#include "at32f403a_407_acc.h"
extern usbd_type usbStub;
#endif
