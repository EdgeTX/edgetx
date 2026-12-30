/*
 * Copyright (C) EdgeTX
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

// Board functions of the RT role. There is no driver for a trainer port in this
// program; USB has only the joystick (usb_joystick_driver.cpp).

#include <FreeRTOS/include/FreeRTOS.h>
#include <FreeRTOS/include/task.h>
#include <string.h>

#include "at32_cmsis.h"
#include "at32_serial_driver.h"
#include "board.h"
#include "edgetx_helpers.h"
#include "flash_driver.h"
#include "hal/adc_driver.h"
#include "hal/key_driver.h"
#include "hal/module_port.h"
#include "hal/switch_driver.h"
#include "hal/trainer_driver.h"
#include "hal/usb_driver.h"
#include "rt_boot.h"
#include "rt_diag.h"
#include "rt_module.h"
#include "rt_ui.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"
#include "tasks/mixer_task.h"
#include "timers_driver.h"

static volatile RtDiag& diag = rtDiag;

// ---- Start

extern "C" {
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _heap_end;
extern const uint32_t _isr_vector[];
void __libc_init_array(void);
void SystemInit(void);
void rtStart(void) __attribute__((noreturn, used));
void rtFault(const uint32_t* frame) __attribute__((noreturn, used));
}
int main();

// The bootloader enters with SP inside RTIF_NOINIT
extern "C" __attribute__((naked, noreturn)) void Reset_Handler(void)
{
  __asm volatile(
      "ldr r0, =_estack \n"
      "mov sp, r0       \n"
      "b rtStart        \n");
}

// What the bootloader may leave running. An interrupt without a handler would
// end in the endless loop of Default_Handler.
static void resetPeripherals()
{
  DMA1_CHANNEL1->ctrl = 0;
  DMA1_CHANNEL2->ctrl = 0;
  DMA1_CHANNEL3->ctrl = 0;
  DMA1_CHANNEL4->ctrl = 0;
  DMA1_CHANNEL5->ctrl = 0;
  DMA1_CHANNEL6->ctrl = 0;
  DMA1_CHANNEL7->ctrl = 0;

  CRM->apb2rst_bit.adc1rst = TRUE;
  CRM->apb2rst_bit.usart1rst = TRUE;
  CRM->apb1rst_bit.usbrst = TRUE;
  CRM->apb2rst_bit.adc1rst = FALSE;
  CRM->apb2rst_bit.usart1rst = FALSE;
  CRM->apb1rst_bit.usbrst = FALSE;

  SysTick->CTRL = 0;
  for (uint32_t i = 0; i < sizeof(NVIC->ICER) / sizeof(NVIC->ICER[0]); i++) {
    NVIC->ICER[i] = 0xFFFFFFFF;
    NVIC->ICPR[i] = 0xFFFFFFFF;
  }
  SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
  __DSB();
  __ISB();
}

static void startDiag(uint32_t ctrlsts, uint32_t cause)
{
  // Only with the flag: starts with an unknown cause have to be counted
  if (diag.magic != RT_DIAG_MAGIC || (ctrlsts & CTRLSTS_POWER_ON))
    for (uint32_t i = 0; i < sizeof(RtDiag) / 4; i++)
      ((volatile uint32_t*)&diag)[i] = 0;
  diag.magic = RT_DIAG_MAGIC;
  diag.bootCount = diag.bootCount + 1;
  diag.ctrlsts = ctrlsts;
  if (cause & RESET_WATCHDOG) diag.watchdogResets = diag.watchdogResets + 1;
}

extern "C" void rtStart(void)
{
  resetPeripherals();
  // Registers only. A hang from here on ends in a reset.
  watchdogInit(WDG_DURATION);
  const uint32_t ctrlsts = CRM->ctrlsts;
  CRM->ctrlsts_bit.rstfc = TRUE;  // else the next start sees these flags, too
  const uint32_t cause = rtBoot(ctrlsts);
  startDiag(ctrlsts, cause);

  uint32_t* src = &_sidata;
  for (uint32_t* dst = &_sdata; dst < &_edata;) *dst++ = *src++;
  for (uint32_t* dst = &_sbss; dst < &_ebss;) *dst++ = 0;
  rtSetResetCause(cause);
  // As FreeRTOS does with the other stacks: a debugger can find the depth
  for (uint32_t* dst = &_heap_end; dst < (uint32_t*)__get_MSP();)
    *dst++ = 0xA5A5A5A5;

  SCB->VTOR = (uint32_t)_isr_vector;
  __enable_fault_irq();  // the bootloader enters with FAULTMASK set
  SystemInit();
  __libc_init_array();
  main();
  while (true) {
  }
}

extern "C" __attribute__((naked)) void HardFault_Handler(void)
{
  __asm volatile(
      "tst lr, #4       \n"
      "ite eq           \n"
      "mrseq r0, msp    \n"
      "mrsne r0, psp    \n"
      "b rtFault        \n");
}

extern "C" void rtFault(const uint32_t* frame)
{
  diag.faults = diag.faults + 1;
  diag.faultCfsr = SCB->CFSR;
  diag.faultBfar = SCB->BFAR;
  // The frame is not valid if the stack pointer is the reason
  if ((uint32_t)frame >= 0x20000000 && (uint32_t)frame <= 0x20017FE0) {
    diag.faultLr = frame[5];
    diag.faultPc = frame[6];
  }
  while (true) {  // the watchdog resets
  }
}

static_assert(RTIF_STORE_ADDR == FLASH_WRITE_MIN &&
                  rtSlotAddress(rtif::TARGET_RADIO, 2) <= FLASH_WRITE_END,
              "the slots are not in the part that the driver may write");

void boardInitRt()
{
  flashRegisterDriver(FLASH_WRITE_MIN, FLASH_WRITE_END - FLASH_WRITE_MIN,
                      &at32_flash_driver);
  delaysInit();
  timersInit();
  __enable_irq();
  keysInit();
  switchInit();
  adcInit(&_adc_driver);
}

// ---- Link

static const at32_usart_t androidUsart = {
    .USARTx = ANDROID_USART,
    .txGPIO = ANDROID_TX_GPIO,
    .rxGPIO = ANDROID_RX_GPIO,
    .IRQn = ANDROID_USART_IRQn,
    .IRQ_Prio = 6,
    .txDMA = ANDROID_TX_DMA_CHANNEL,
    .rxDMA = ANDROID_RX_DMA_CHANNEL,
};
// 1024 bytes are 11 ms at 921600 baud
DEFINE_AT32_SERIAL_PORT(Android, androidUsart, 1024, 0);

static void* linkPort;

static void* linkInit(void* hw, const etx_serial_init* params)
{
  linkPort = AT32SerialDriver.init(hw, params);
  return linkPort;
}

static void linkSend(void* ctx, const uint8_t* data, uint32_t size)
{
  AT32SerialDriver.sendBuffer(ctx, data, size);
}

static bool linkTxCompleted(void* ctx)
{
  return AT32SerialDriver.txCompleted(ctx);
}

static int linkGetByte(void* ctx, uint8_t* byte)
{
  const int size = AT32SerialDriver.getByte(ctx, byte);
  if (size > 0) rtUiByte(ctx, *byte);
  return size;
}

static const etx_serial_driver_t linkDriver = {
    .init = linkInit,
    .sendBuffer = linkSend,
    .txCompleted = linkTxCompleted,
    .getByte = linkGetByte,
};

const etx_serial_port_t rtifLinkPort = {
    .name = "UI",
    .uart = &linkDriver,
    .hw_def = REF_AT32_SERIAL_PORT(Android),
    .set_pwr = nullptr,
};

// ---- Internal module and module bay, on the same UART

static const at32_usart_t moduleUsart = {
    .USARTx = INTMODULE_USART,
    .txGPIO = INTMODULE_TX_GPIO,
    .rxGPIO = INTMODULE_RX_GPIO,
    .IRQn = INTMODULE_USART_IRQn,
    .IRQ_Prio = 5,  // the idle callback uses FreeRTOS
    .txDMA = INTMODULE_TX_DMA_CHANNEL,
    .rxDMA = INTMODULE_RX_DMA_CHANNEL,
};
DEFINE_AT32_SERIAL_PORT(Module, moduleUsart, INTMODULE_FIFO_SIZE, 0);

static const at32_usart_t bayUsart = {
    .USARTx = EXTMODULE_USART,
    .txGPIO = EXTMODULE_DATA_GPIO,
    .rxGPIO = EXTMODULE_DIR_GPIO,
    .IRQn = INTMODULE_USART_IRQn,
    .IRQ_Prio = 5,
    .txDMA = INTMODULE_TX_DMA_CHANNEL,
    .rxDMA = INTMODULE_RX_DMA_CHANNEL,
    .half_duplex = true,
};
DEFINE_AT32_SERIAL_PORT(Bay, bayUsart, INTMODULE_FIFO_SIZE, 0);

// Only to a Multi module, which answers on the data line of the bay
static const at32_usart_t multiUsart = {
    .USARTx = EXTMODULE_MULTI_USART,
    .txGPIO = EXTMODULE_MULTI_TX_GPIO,
    .rxGPIO = GPIO_UNDEF,
    .IRQn = EXTMODULE_MULTI_USART_IRQn,
    .IRQ_Prio = 5,
    .txDMA = EXTMODULE_MULTI_TX_DMA_CHANNEL,
    .rxDMA = nullptr,
};
DEFINE_AT32_SERIAL_PORT(Multi, multiUsart, 0, 0);

static void* modulePort;  // the open one that receives
static at32_usart_errors closedErrors;  // before the port was opened again

static void* moduleInit(void* hw, const etx_serial_init* params)
{
  if (!rtModuleMayOpen(hw == REF_AT32_SERIAL_PORT(Module) ? INTERNAL_MODULE
                                                          : EXTERNAL_MODULE))
    return nullptr;
  void* port = AT32SerialDriver.init(hw, params);
  if (port && params->direction & ETX_Dir_RX) modulePort = port;
  return port;
}

static void moduleDeinit(void* ctx)
{
  if (const at32_usart_errors* e = at32_serial_get_errors(ctx)) {
    closedErrors.ore = closedErrors.ore + e->ore;
    closedErrors.fe = closedErrors.fe + e->fe;
    closedErrors.ne = closedErrors.ne + e->ne;
  }
  if (ctx == modulePort) modulePort = nullptr;
  AT32SerialDriver.deinit(ctx);
}

static void moduleSend(void* ctx, const uint8_t* data, uint32_t size)
{
  if (rtModulePasses(data, size)) AT32SerialDriver.sendBuffer(ctx, data, size);
}

static void bayMultiSend(void* ctx, const uint8_t* data, uint32_t size)
{
  if (rtMultiPasses(data, size)) AT32SerialDriver.sendBuffer(ctx, data, size);
}

static bool moduleTxCompleted(void* ctx)
{
  return AT32SerialDriver.txCompleted(ctx);
}

static int moduleGetBufferedBytes(void* ctx)
{
  return AT32SerialDriver.getBufferedBytes(ctx);
}

static int moduleGetByte(void* ctx, uint8_t* byte)
{
  const int size = AT32SerialDriver.getByte(ctx, byte);
  if (size > 0) rtModuleReceived(byte, 1);
  return size;
}

static int moduleCopyRxBuffer(void* ctx, uint8_t* data, uint32_t len)
{
  const int size = AT32SerialDriver.copyRxBuffer(ctx, data, len);
  if (size > 0) rtModuleReceived(data, size);
  return size;
}

static void moduleSetIdleCb(void* ctx, void (*onIdle)(void*), void* param)
{
  AT32SerialDriver.setIdleCb(ctx, onIdle, param);
}

// moduleSend() is the only way to both modules, for a Multi module bayMultiSend()
static const etx_serial_driver_t moduleDriver = {
    .init = moduleInit,
    .deinit = moduleDeinit,
    .sendBuffer = moduleSend,
    .txCompleted = moduleTxCompleted,
    .getByte = moduleGetByte,
    .getBufferedBytes = moduleGetBufferedBytes,
    .copyRxBuffer = moduleCopyRxBuffer,
    .setIdleCb = moduleSetIdleCb,
};

static const etx_serial_driver_t multiDriver = {
    .init = moduleInit,
    .deinit = moduleDeinit,
    .sendBuffer = bayMultiSend,
    .txCompleted = moduleTxCompleted,
};

static const etx_module_port_t modulePorts[] = {{
    .port = ETX_MOD_PORT_UART,
    .type = ETX_MOD_TYPE_SERIAL,
    .dir_flags = ETX_MOD_DIR_TX_RX | ETX_MOD_FULL_DUPLEX,
    .drv = {.serial = &moduleDriver},
    .hw_def = REF_AT32_SERIAL_PORT(Module),
    .set_inverted = nullptr,
}};

static const etx_module_port_t bayPorts[] = {
    {
        .port = ETX_MOD_PORT_UART,
        .type = ETX_MOD_TYPE_SERIAL,
        .dir_flags = ETX_MOD_DIR_TX,
        .drv = {.serial = &multiDriver},
        .hw_def = REF_AT32_SERIAL_PORT(Multi),
        // The Multi driver asks for an inverted port. A module in this bay needs
        // the normal polarity.
        .set_inverted = [](uint8_t) {},
    },
    {
        .port = ETX_MOD_PORT_SPORT,
        .type = ETX_MOD_TYPE_SERIAL,
        .dir_flags = ETX_MOD_DIR_TX_RX,
        .drv = {.serial = &moduleDriver},
        .hw_def = REF_AT32_SERIAL_PORT(Bay),
        .set_inverted = nullptr,
    },
};

static void supplyChanged(uint8_t module, bool on)
{
  static uint32_t pins;
  pins = on ? pins | 1 << module : pins & ~(1 << module);
  rtModuleSupply(on);
  rtSetRfPins(pins);
}

static void moduleSetPower(uint8_t on)
{
  if (on)
    gpio_set(INTMODULE_PWR_GPIO);
  else
    gpio_clear(INTMODULE_PWR_GPIO);
  supplyChanged(INTERNAL_MODULE, on);
}

// Both pins always together
static void baySetPower(uint8_t on)
{
  if (on) {
    gpio_set(EXTMODULE_PWR_GPIO);
    gpio_set(EXTMODULE_EN_GPIO);
  } else {
    gpio_clear(EXTMODULE_PWR_GPIO);
    gpio_clear(EXTMODULE_EN_GPIO);
  }
  supplyChanged(EXTERNAL_MODULE, on);
}

static const etx_module_t internalModule = {
    .ports = modulePorts,
    .set_pwr = moduleSetPower,
    .set_bootcmd = nullptr,
    .n_ports = DIM(modulePorts),
};

static const etx_module_t bayModule = {
    .ports = bayPorts,
    .set_pwr = baySetPower,
    .set_bootcmd = nullptr,
    .n_ports = DIM(bayPorts),
};

BEGIN_MODULES()
  &internalModule,
  &bayModule,
END_MODULES()

uint32_t boardLinkSeed()
{
  return cpu_uid[0] ^ cpu_uid[1] ^ cpu_uid[2] ^ SysTick->VAL;
}

// ---- State for a debugger, see rt_diag.h

void customMixerActions() { diag.mixerRuns = diag.mixerRuns + 1; }

static void readModule()
{
  diag.moduleFrames = rtModuleDiag.frames;
  diag.moduleCrcErrors = rtModuleDiag.crcErrors;
  diag.moduleModelIds = rtModuleDiag.modelIds;
  diag.moduleGapUs = rtModuleDiag.gapUs;
  diag.moduleSupplyMs = rtModuleDiag.supplyMs;
  diag.moduleFirstFrameMs = rtModuleDiag.firstFrameMs;
  diag.uplinkMax = rtModuleDiag.uplinkMax;
  diag.moduleDropped = rtModuleDiag.dropped;
  const at32_usart_errors* e = at32_serial_get_errors(modulePort);
  diag.moduleOverrun = closedErrors.ore + (e ? e->ore : 0);
  diag.moduleFraming = closedErrors.fe + (e ? e->fe : 0);
  diag.moduleNoise = closedErrors.ne + (e ? e->ne : 0);
  diag.modulePower = (gpio_read(INTMODULE_PWR_GPIO) ? 1 : 0) |
                     (gpio_read(EXTMODULE_PWR_GPIO) ? 2 : 0) |
                     (gpio_read(EXTMODULE_EN_GPIO) ? 4 : 0);
  diag.leftVertical = getAnalogValue(LEFT_VERTICAL);
}

// Every 10 ms, also without a model. The 1 ms tick reads the key matrix.
void pollKeys()
{
  static uint32_t second, idle;
  const uint32_t us = timersGetUsTick();
  diag.uptimeMs = timersGetMsTick();
  diag.mixerMaxUs = maxMixerDuration;
  diag.eventsDropped = rtEventsDropped;
  diag.uiLink = uiLink;
  diag.linkResets = rtifLinkResets();
  diag.modelId = rtifActiveModelId;
  diag.noImages = rtState;
  diag.startupHold = startupHold;
  diag.pulses = mixerTaskRunning();
  readModule();
  const uint32_t interval = us - second;
  if (interval < 1000000) return;
  const uint32_t idleNow = ulTaskGetIdleRunTimeCounter();
  if (second) {
    const uint32_t load =
        1000 - min<uint32_t>(1000, (idleNow - idle) / (interval / 1000));
    diag.loadPermille = load;
    if (load > diag.loadMaxPermille) diag.loadMaxPermille = load;
  }
  second = us;
  idle = idleNow;
  if (const at32_usart_errors* e = at32_serial_get_errors(linkPort)) {
    diag.uartOverrun = e->ore;
    diag.uartFraming = e->fe;
    diag.uartNoise = e->ne;
  }
}

// ---- Battery

// 1:2 divider and a reference of 3.3 V
uint16_t getBatteryVoltage()
{
  return getAnalogValue(adcGetInputOffset(ADC_INPUT_VBAT)) * 660 /
         ADC_MAX_VALUE;
}

// ---- LEDs of the group buttons, from left to right

static uint32_t fsLeds;
static const uint8_t fsLedBits[] = {8, 7, 6, 4, 5, 9};

static void setFsLed(uint8_t idx, bool on)
{
  if (idx >= DIM(fsLedBits)) return;
  const uint32_t mask = 1 << fsLedBits[idx];
  fsLeds = on ? fsLeds | mask : fsLeds & ~mask;
  ledsSetMatrix(fsLeds);
}

void fsLedOn(uint8_t idx) { setFsLed(idx, true); }
void fsLedOff(uint8_t idx) { setFsLed(idx, false); }
bool fsLedState(uint8_t idx)
{
  return idx < DIM(fsLedBits) && (fsLeds & 1 << fsLedBits[idx]);
}

// ---- Not there, or not used in this program

const etx_serial_port_t* auxSerialGetPort(int) { return nullptr; }

void boardPattern(uint8_t) {}  // sounds come from the UI

void trainer_init_dsc_in() {}
void trainer_init_dsc_out() {}
void trainer_init_module_cppm() {}
void trainer_stop_dsc() {}
void trainer_stop_module_cppm() {}

// Android switches the radio off
void pwrOn() {}
bool pwrPressed() { return false; }
bool pwrOffPressed() { return false; }
void boardOff() {}

int usbPlugged() { return 0; }
bool isVBatBridgeEnabled() { return false; }
void disableVBatBridge() {}
