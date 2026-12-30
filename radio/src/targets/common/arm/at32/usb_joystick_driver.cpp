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

// USB joystick (HID) on the USB device block. usb_joystick.cpp makes the
// descriptor and the reports, the core of the Artery library does the standard
// requests. Nothing here waits for the host.

#include "at32_cmsis.h"
#include "at32_gpio.h"
#include "definitions.h"
#include "hal/usb_driver.h"
#include "os/task.h"
#include "os/time.h"
#include "stamp.h"
#include "usb_descriptor.h"
#include "usb_joystick.h"
#include "usbd_core.h"
#include "usbd_int.h"

static constexpr IRQn_Type USB_IRQn = USBFS_L_CAN1_RX0_IRQn;
// Below the timers, the ADC, the modules and the link to the UI
static constexpr uint32_t USB_IRQ_PRIO = 7;
static constexpr uint8_t IN_EPT = 1;
static constexpr uint32_t DISCONNECTED_MS = 100;  // the host has to see it

static usbd_core_type udev;

// ---- Descriptors, the same as in the STM32 driver

static constexpr uint8_t bcd(uint8_t n) { return n / 10 << 4 | n % 10; }

static uint8_t deviceDescriptor[] = {
    USB_DEVICE_DESC_LEN,
    USB_DESCIPTOR_TYPE_DEVICE,
    0x00, 0x02,  // USB 2.0
    0, 0, 0,     // the interface has the class
    USB_MAX_EP0_SIZE,
    0x09, 0x12,  // vendor: pid.codes
    0x54, 0x4F,  // product
    bcd(VERSION_MINOR), bcd(VERSION_MAJOR),
    USB_MFC_STRING, USB_PRODUCT_STRING, USB_SERIAL_STRING,
    1,  // configuration
};
static_assert(sizeof(deviceDescriptor) == USB_DEVICE_DESC_LEN);

static constexpr int HID_OFFSET = 18;
static constexpr int HID_LEN = 9;
static uint8_t configDescriptor[] = {
    USB_DEVICE_CFG_DESC_LEN,
    USB_DESCIPTOR_TYPE_CONFIGURATION,
    34, 0,  // length of all
    1, 1,   // one interface, number of the configuration
    USB_CONFIG_STRING,
    0xC0,  // self powered
    50,    // 100 mA

    USB_DEVICE_IF_DESC_LEN,
    USB_DESCIPTOR_TYPE_INTERFACE,
    0, 0, 1,  // one endpoint
    USB_CLASS_CODE_HID, 0, 0,
    USB_INTERFACE_STRING,

    HID_LEN,
    HID_CLASS_DESC_HID,
    0x11, 0x01,  // HID 1.11
    0, 1,        // one descriptor:
    HID_CLASS_DESC_REPORT,
    0, 0,  // its length, see getConfiguration()

    USB_DEVICE_EPT_LEN,
    USB_DESCIPTOR_TYPE_ENDPOINT,
    0x80 | IN_EPT,
    USB_EPT_DESC_INTERRUPT,
    0, 0,  // length of a report, see getConfiguration()
    1,     // ms
};
static_assert(sizeof(configDescriptor) == 34);

static usbd_desc_t* getDevice()
{
  static usbd_desc_t desc = {sizeof(deviceDescriptor), deviceDescriptor};
  return &desc;
}

static usbd_desc_t* getConfiguration()
{
  static usbd_desc_t desc = {sizeof(configDescriptor), configDescriptor};
  configDescriptor[HID_OFFSET + 7] = usbReportDesc().size;
  configDescriptor[31] = usbReportSize();
  return &desc;
}

static usbd_desc_t* stringDescriptor(const char16_t* text)
{
  static uint16_t buffer[USB_MAX_EP0_SIZE / 2];  // the core copies one packet
  static usbd_desc_t desc = {0, (uint8_t*)buffer};
  uint32_t len = 1;
  while (*text && len < DIM(buffer)) buffer[len++] = *text++;
  buffer[0] = USB_DESCIPTOR_TYPE_STRING << 8 | 2 * len;
  desc.length = 2 * len;
  return &desc;
}

static usbd_desc_handler descriptors = {
    .get_device_descriptor = getDevice,
    .get_device_qualifier = nullptr,  // the core refuses these two
    .get_device_configuration = getConfiguration,
    .get_device_other_speed = nullptr,
    .get_device_lang_id = [] { return stringDescriptor(u"\x0409"); },
    .get_device_manufacturer_string =
        [] { return stringDescriptor(u"OpenTX"); },
    .get_device_product_string =
        [] { return stringDescriptor(u"" USB_NAME " Joystick"); },
    .get_device_serial_string =
        [] { return stringDescriptor(u"00000000001B"); },
    .get_device_interface_string =
        [] { return stringDescriptor(u"HID Interface"); },
    .get_device_config_string = [] { return stringDescriptor(u"HID Config"); },
};

// ---- HID class. All of it runs in the interrupt.

static usb_sts_type onConfigured(void*)
{
  usbd_ept_open(&udev, 0x80 | IN_EPT, EPT_INT_TYPE, usbReportSize());
  return USB_OK;
}

static usb_sts_type onUnconfigured(void*)
{
  usbd_ept_close(&udev, 0x80 | IN_EPT);
  return USB_OK;
}

static void answer(const usb_setup_type* setup, uint8_t* data, uint16_t len)
{
  usbd_ctrl_send(&udev, data, MIN(len, setup->wLength));
}

static usb_sts_type onRequest(void*, usb_setup_type* setup)
{
  static uint8_t zero[2];
  const uint8_t descriptor = setup->wValue >> 8;
  switch (setup->bmRequestType << 8 | setup->bRequest) {
    // The core has done and answered these
    case 0x0000 | USB_STD_REQ_CLEAR_FEATURE:
    case 0x0000 | USB_STD_REQ_SET_FEATURE:
    case 0x0200 | USB_STD_REQ_CLEAR_FEATURE:
    case 0x0200 | USB_STD_REQ_SET_FEATURE:
    // There is a report whenever the host asks
    case 0x2100 | HID_REQ_SET_IDLE:
      return USB_OK;
    case 0x8100 | USB_STD_REQ_GET_STATUS:
      answer(setup, zero, 2);
      return USB_OK;
    case 0x8100 | USB_STD_REQ_GET_INTERFACE:
      answer(setup, zero, 1);
      return USB_OK;
    case 0x8100 | USB_STD_REQ_GET_DESCRIPTOR:
      if (descriptor == HID_CLASS_DESC_REPORT) {
        const usbReport_t desc = usbReportDesc();
        answer(setup, desc.ptr, desc.size);
        return USB_OK;
      }
      if (descriptor == HID_CLASS_DESC_HID) {
        answer(setup, getConfiguration()->descriptor + HID_OFFSET, HID_LEN);
        return USB_OK;
      }
      break;
  }
  usbd_ctrl_unsupport(&udev);
  return USB_FAIL;
}

static usbd_class_handler hidClass = {
    .init_handler = onConfigured,
    .clear_handler = onUnconfigured,
    .setup_handler = onRequest,
    .ept0_tx_handler = nullptr,
    .ept0_rx_handler = nullptr,
    .in_handler = nullptr,
    .out_handler = nullptr,
    .sof_handler = nullptr,
    .event_handler = nullptr,
    .pdata = nullptr,
};

extern "C" void USBFS_L_CAN1_RX0_IRQHandler(void) { usbd_irq_handler(&udev); }

// ---- For the shared code of the RT, see hal/usb_driver.h

static const gpio_t LINES[] = {GPIO_PIN(GPIOA, 11), GPIO_PIN(GPIOA, 12)};
static bool isDisconnected;  // no clock for USB: nothing may use its registers
static uint32_t disconnectedMs;

// The dividers of the PLL cannot make 48 MHz from 240 MHz. So the clock is the
// internal oscillator, which the ACC trims with the frames of the host.
static void startClock()
{
  CRM->misc1_bit.hickdiv = TRUE;  // 48 MHz, not divided to 8 MHz
  CRM->misc3_bit.hick_to_usb = TRUE;
  CRM->apb2en_bit.accen = TRUE;
  // Periods of 8 MHz in a frame of 1 ms, +-0.25 %
  acc_write_c1(7980);
  acc_write_c2(8000);
  acc_write_c3(8020);
  acc_calibration_mode_enable(ACC_CAL_HICKTRIM, TRUE);
  CRM->apb1en_bit.usben = TRUE;
}

static void setLines(gpio_mode_t mode)
{
  for (gpio_t pin : LINES) gpio_init(pin, mode, GPIO_PIN_SPEED_LOW);
}

// The board can have a pull-up of its own, as that of the AX12. Then the host sees
// no change when only that of the processor goes off, so both lines are driven
// low. USB must have no clock for that: with one it has the pins. Other tasks
// change the registers of the clocks, too.
static void disconnect()
{
  scheduler_suspend();
  usbd_disconnect(&udev);
  CRM->apb1en_bit.usben = FALSE;
  for (gpio_t pin : LINES) gpio_clear(pin);
  setLines(GPIO_OUT);
  scheduler_resume();
  udev.conn_state = USB_CONN_STATE_DEFAULT;
  isDisconnected = true;
}

static void connect()
{
  scheduler_suspend();
  setLines(GPIO_IN);
  CRM->apb1en_bit.usben = TRUE;
  (void)CRM->apb1en;  // read back: clock active before the first access
  usbd_connect(&udev);
  scheduler_resume();
  isDisconnected = false;
}

void usbJoystickStart()
{
  startClock();
  usbd_core_init(&udev, USB, &hidClass, &descriptors, 0);
  // Suspend only saves power, and the core can stay in it if it comes twice
  usb_interrupt_enable(USB, USB_SOF_INT | USB_SP_INT | USB_WK_INT, FALSE);
  NVIC_SetPriority(USB_IRQn, USB_IRQ_PRIO);
  usbJoystickSetup();
}

void usbJoystickSetup()
{
  NVIC_DisableIRQ(USB_IRQn);  // the host can be reading the descriptor
  if (setupUSBJoystick()) {
    if (!isDisconnected) disconnect();
    disconnectedMs = time_get_ms();
  }
  if (!isDisconnected) NVIC_EnableIRQ(USB_IRQn);
}

void usbJoystickPoll()
{
  if (!isDisconnected || time_get_ms() - disconnectedMs < DISCONNECTED_MS)
    return;
  connect();
  NVIC_EnableIRQ(USB_IRQn);
}

void usbJoystickUpdate()
{
  if (isDisconnected) return;
  // Both sides change the register of the endpoint
  NVIC_DisableIRQ(USB_IRQn);
  // The endpoint has no NAK while the last report is not collected yet
  if (udev.conn_state == USB_CONN_STATE_CONFIGURED &&
      (USB->ept[IN_EPT] & USB_TXSTS) == USB_TX_NAK) {
    const usbReport_t report = usbReport();
    usbd_ept_send(&udev, IN_EPT, report.ptr, report.size);
  }
  NVIC_EnableIRQ(USB_IRQn);
}
