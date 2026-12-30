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

// Host test of the USB joystick driver with usb_joystick.cpp and the part of
// the Artery library that evaluates the requests (usbd_sdr.c). This file has
// the rest of the library, a host that sends requests, and the registers.
// Built by run.sh.

#include <stdio.h>

#include <algorithm>
#include <vector>

#include "at32_cmsis.h"
#include "at32_gpio.h"
#include "edgetx.h"
#include "hal/usb_driver.h"
#include "usbd_core.h"
#include "usbd_int.h"
#include "usbd_sdr.h"

typedef std::vector<uint8_t> Bytes;

usbd_type usbStub;
crm_type crmStub;

ModelCoreData g_model;
RadioCoreData g_eeGeneral;
int16_t channelOutputs[32];
uint8_t g_vbat100mV = 80;
volatile uint32_t g_tmr10ms;

static int failures;
static int line;  // of the check in main()

static void check(const char* name, uint32_t value, uint32_t expected)
{
  if (value == expected) return;
  printf("FAIL line %d, %s: 0x%x, expected 0x%x\n", line, name,
         (unsigned)value, (unsigned)expected);
  failures++;
}
#define CHECK(value, expected) \
  do {                         \
    line = __LINE__;           \
    check(#value, value, expected); \
  } while (0)

// ---- EdgeTX

static uint32_t now = 1000;
uint32_t time_get_ms() { return now; }
int usbPlugged() { return 0; }
int getSelectedUsbMode() { return USB_UNSELECTED_MODE; }
USBJoystickChData* usbJChAddress(uint8_t idx)
{
  return &g_model.usbJoystickCh[idx];
}
uint32_t hash(const void* ptr, uint32_t size)
{
  uint32_t h = 2166136261;
  while (size--) h = (h ^ *((const uint8_t*&)ptr)++) * 16777619;
  return h;
}

// ---- Processor

static bool irqOn;
static uint32_t irqPrio;
void NVIC_SetPriority(IRQn_Type irq, uint32_t priority)
{
  check("irq", irq, USBFS_L_CAN1_RX0_IRQn);
  irqPrio = priority;
}
static bool hasClock() { return crmStub.apb1en_bit.usben; }
void NVIC_EnableIRQ(IRQn_Type)
{
  check("clock with the interrupt", hasClock(), true);
  irqOn = true;
}
void NVIC_DisableIRQ(IRQn_Type) { irqOn = false; }

static bool isSuspended;
void scheduler_suspend() { isSuspended = true; }
void scheduler_resume() { isSuspended = false; }

static constexpr uint32_t LINES = 1 << 11 | 1 << 12;
static uint32_t outputs, levels = LINES;  // of the pins
void gpio_init(gpio_t pin, gpio_mode_t mode, gpio_speed_t)
{
  // With a clock USB has the pins
  check("clock while the pins change", hasClock(), false);
  check("other tasks while the pins change", isSuspended, true);
  check("mode", mode == GPIO_IN || mode == GPIO_OUT, true);
  const uint32_t bit = 1 << (pin & 0xF);
  if (mode == GPIO_OUT) check("level of an output", levels & bit, 0);
  outputs = mode == GPIO_OUT ? outputs | bit : outputs & ~bit;
}
void gpio_clear(gpio_t pin) { levels &= ~(1 << (pin & 0xF)); }

static uint32_t accValues[3], accTrim;
void acc_write_c1(uint16_t value) { accValues[0] = value; }
void acc_write_c2(uint16_t value) { accValues[1] = value; }
void acc_write_c3(uint16_t value) { accValues[2] = value; }
void acc_calibration_mode_enable(uint16_t trim, confirm_state on)
{
  accTrim = on ? trim : 0;
}

// ---- Library

static usbd_core_type* dev;
static int connections, disconnections;
static std::vector<Bytes> reports;  // for the host
static uint32_t eptSize;            // of the endpoint for them
static Bytes answer;                // to the last request
static bool stalled, statusSent;

static void setTxStatus(uint32_t status) { usbStub.ept[1] = status; }

void usbd_core_init(usbd_core_type* udev, usb_reg_type* reg,
                    usbd_class_handler* handler, usbd_desc_handler* desc,
                    uint8_t)
{
  dev = udev;
  dev->usb_reg = reg;
  dev->class_handler = handler;
  dev->desc_handler = desc;
  dev->conn_state = USB_CONN_STATE_DEFAULT;
  usb_interrupt_enable(
      reg, USB_SOF_INT | USB_RST_INT | USB_SP_INT | USB_WK_INT | USB_TC_INT,
      TRUE);
}
void usb_interrupt_enable(usbd_type* usb, uint16_t bits, confirm_state on)
{
  usb->ctrl = on ? usb->ctrl | bits : usb->ctrl & ~bits;
}
void usbd_irq_handler(usbd_core_type*) {}

void usbd_connect(usbd_core_type*)
{
  check("interrupt at the connection", irqOn, false);
  check("clock at the connection", hasClock(), true);
  check("driven lines at the connection", outputs, 0);
  connections++;
}
void usbd_disconnect(usbd_core_type*)
{
  check("interrupt at the disconnection", irqOn, false);
  check("clock at the disconnection", hasClock(), true);
  disconnections++;
}

void usbd_ept_open(usbd_core_type*, uint8_t ept, uint8_t type, uint16_t size)
{
  check("endpoint", ept, 0x81);
  check("type of the endpoint", type, EPT_INT_TYPE);
  eptSize = size;
  setTxStatus(USB_TX_NAK);
}
void usbd_ept_close(usbd_core_type*, uint8_t) { setTxStatus(USB_TX_DISABLE); }
void usbd_ept_send(usbd_core_type*, uint8_t ept, uint8_t* data, uint16_t len)
{
  check("interrupt at a report", irqOn, false);
  check("endpoint of a report", ept & 0x7F, 1);
  check("last report was collected", usbStub.ept[1], USB_TX_NAK);
  reports.push_back({data, data + len});
  setTxStatus(USB_TX_VALID);
}
void usbd_set_stall(usbd_core_type*, uint8_t) { setTxStatus(USB_TX_STALL); }
void usbd_clear_stall(usbd_core_type*, uint8_t) { setTxStatus(USB_TX_NAK); }

void usbd_ctrl_send(usbd_core_type*, uint8_t* data, uint16_t len)
{
  answer.assign(data, data + len);
}
void usbd_ctrl_send_status(usbd_core_type*) { statusSent = true; }
void usbd_ctrl_unsupport(usbd_core_type*) { stalled = true; }

// ---- Host

enum Result { ANSWER, STATUS, STALL, NOTHING };

static Result request(uint8_t type, uint8_t request, uint16_t value,
                      uint16_t index, uint16_t len)
{
  check("interrupt at a request", irqOn, true);
  uint8_t setup[] = {type, request, (uint8_t)value, (uint8_t)(value >> 8),
                     (uint8_t)index, (uint8_t)(index >> 8), (uint8_t)len,
                     (uint8_t)(len >> 8)};
  usbd_setup_request_parse(&dev->setup, setup);
  answer.clear();
  stalled = statusSent = false;
  switch (type & USB_REQ_RECIPIENT_MASK) {
    case USB_REQ_RECIPIENT_DEVICE:
      usbd_device_request(dev);
      break;
    case USB_REQ_RECIPIENT_INTERFACE:
      usbd_interface_request(dev);
      break;
    case USB_REQ_RECIPIENT_ENDPOINT:
      usbd_endpoint_request(dev);
      break;
  }
  check("one kind of answer", !answer.empty() + stalled + statusSent <= 1, 1);
  return stalled ? STALL : statusSent ? STATUS : answer.empty() ? NOTHING
                                                                : ANSWER;
}

// As usbd_int.c does it
static void busReset()
{
  setTxStatus(USB_TX_DISABLE);
  dev->conn_state = USB_CONN_STATE_DEFAULT;
}
static void collect() { setTxStatus(USB_TX_NAK); }

static int sent()  // reports of one update
{
  const size_t before = reports.size();
  usbJoystickUpdate();
  return reports.size() - before;
}

// Bytes of a report by its descriptor
static uint32_t describedBytes(const Bytes& desc)
{
  uint32_t bits = 0, size = 0, count = 0;
  int depth = 0;
  for (size_t i = 0; i < desc.size();) {
    const uint8_t item = desc[i++];
    const int len = (item & 3) == 3 ? 4 : item & 3;
    uint32_t value = 0;
    for (int n = 0; n < len && i < desc.size(); n++)
      value |= desc[i++] << 8 * n;
    switch (item & 0xFC) {
      case 0x74: size = value; break;
      case 0x94: count = value; break;
      case 0x80: bits += size * count; break;
      case 0xA0: depth++; break;
      case 0xC0: depth--; break;
    }
  }
  check("open collections", depth, 0);
  return (bits + 7) / 8;
}

// Everything that a PC asks. Returns the descriptor of the report.
static Bytes enumerate()
{
  busReset();
  CHECK(request(0x80, 6, 0x0100, 0, 64), ANSWER);
  CHECK(answer.size(), 18);
  CHECK(answer[0], 18);
  CHECK(answer[8] | answer[9] << 8, 0x1209);
  CHECK(answer[10] | answer[11] << 8, 0x4F54);
  CHECK(request(0x00, 5, 5, 0, 0), STATUS);
  CHECK(dev->conn_state, USB_CONN_STATE_ADDRESSED);
  CHECK(sent(), 0);

  CHECK(request(0x80, 6, 0x0200, 0, 9), ANSWER);  // only the start of it
  CHECK(answer.size(), 9);
  CHECK(request(0x80, 6, 0x0200, 0, 255), ANSWER);
  const Bytes config = answer;
  CHECK(config[2] | config[3] << 8, config.size());
  Bytes types;
  size_t pos = 0;
  for (; pos < config.size() && config[pos]; pos += config[pos])
    types.push_back(config[pos + 1]);
  CHECK(pos, config.size());
  CHECK(types == Bytes({2, 4, 0x21, 5}), true);
  CHECK(config[7], 0xC0);  // without remote wakeup
  CHECK(config[18 + 9 + 2], 0x81);

  for (int i = 0; i <= 5; i++) {
    CHECK(request(0x80, 6, 0x0300 | i, i ? 0x409 : 0, 255), ANSWER);
    CHECK(answer[0], answer.size());
    CHECK(answer[1], 3);
    CHECK(answer.size() > 3, true);
  }
  CHECK(request(0x80, 6, 0x0306, 0x409, 255), STALL);
  CHECK(request(0x80, 6, 0x03EE, 0, 255), STALL);
  CHECK(request(0x80, 6, 0x0600, 0, 10), STALL);  // not a high speed device

  CHECK(request(0x00, 9, 1, 0, 0), STATUS);
  CHECK(dev->conn_state, USB_CONN_STATE_CONFIGURED);
  CHECK(request(0x21, HID_REQ_SET_IDLE, 0, 0, 0), STATUS);
  CHECK(request(0x81, 6, 0x2100, 0, 9), ANSWER);
  CHECK(answer == Bytes(&config[18], &config[27]), true);
  CHECK(request(0x81, 6, 0x2200, 0, 1024), ANSWER);
  const Bytes desc = answer;
  CHECK(desc.size(), config[18 + 7] | config[18 + 8] << 8);
  CHECK(describedBytes(desc), config[18 + 9 + 4] | config[18 + 9 + 5] << 8);
  CHECK(eptSize, describedBytes(desc));
  return desc;
}

static void otherRequests()
{
  CHECK(request(0x81, 0, 0, 0, 2), ANSWER);  // status of the interface
  CHECK(answer == Bytes({0, 0}), true);
  CHECK(request(0x81, 10, 0, 0, 1), ANSWER);
  CHECK(answer == Bytes({0}), true);
  CHECK(request(0xA1, HID_REQ_GET_REPORT, 0x0100, 0, 64), STALL);
  CHECK(request(0x21, HID_REQ_SET_REPORT, 0x0200, 0, 1), STALL);
  CHECK(request(0x81, 6, 0x2300, 0, 64), STALL);
  CHECK(request(0xC0, 1, 0, 0, 16), STALL);
  CHECK(request(0xC1, 1, 0, 0, 16), STALL);
  CHECK(request(0xC2, 1, 0, 0x81, 16), STALL);
  CHECK(request(0x00, 3, 1, 0, 0), STATUS);  // remote wakeup on and off
  CHECK(request(0x00, 1, 1, 0, 0), STATUS);
  // The host stops the endpoint and starts it again
  CHECK(request(0x02, 3, 0, 0x81, 0), STATUS);
  CHECK(sent(), 0);
  CHECK(request(0x02, 1, 0, 0x81, 0), STATUS);
  CHECK(sent(), 1);
  collect();
}

static void checkDisconnected()
{
  CHECK(hasClock(), false);
  CHECK(outputs, LINES);
  CHECK(sent(), 0);
  CHECK(irqOn, false);
}

// Connects after 100 ms, not before and only once
static void waitForConnection()
{
  const int before = connections;
  checkDisconnected();
  now += 99;
  usbJoystickPoll();
  CHECK(connections, before);
  checkDisconnected();
  now++;
  usbJoystickPoll();
  CHECK(connections, before + 1);
  CHECK(irqOn, true);
  now += 1000;
  usbJoystickPoll();
  CHECK(connections, before + 1);
}

static void start()
{
  usbJoystickStart();
  CHECK(crmStub.misc1_bit.hickdiv, 1);
  CHECK(crmStub.misc3_bit.hick_to_usb, 1);
  CHECK(crmStub.apb2en, 1u << 22);
  CHECK(accValues[0], 7980);
  CHECK(accValues[1], 8000);
  CHECK(accValues[2], 8020);
  CHECK(accTrim, ACC_CAL_HICKTRIM);
  CHECK(usbStub.ctrl, USB_RST_INT | USB_TC_INT);
  CHECK(irqPrio, 7);
  CHECK(disconnections, 1);
  waitForConnection();
  CHECK(crmStub.apb1en, 1u << 23);
  CHECK(sent(), 0);
}

static void classic()
{
  const Bytes desc = enumerate();
  otherRequests();
  channelOutputs[0] = -1024;
  channelOutputs[1] = 1024;
  channelOutputs[2] = 100;
  channelOutputs[8] = 1;
  channelOutputs[31] = 1;
  CHECK(sent(), 1);
  const Bytes expected = {1, 0, 0x80, 0, 0, 0xFF, 7, 0x64, 4, 0,
                          4, 0, 4,    0, 4, 0,    4, 0,    4};
  CHECK(reports.back() == expected, true);

  // Not collected yet
  CHECK(sent(), 0);
  collect();
  CHECK(sent(), 1);
  collect();

  CHECK(sent(), 1);
  // Reset while a report waits
  busReset();
  CHECK(sent(), 0);
  CHECK(enumerate() == desc, true);
  CHECK(sent(), 1);
  collect();

  // The host takes the configuration back
  CHECK(request(0x00, 9, 0, 0, 0), STATUS);
  CHECK(sent(), 0);
  CHECK(request(0x00, 9, 1, 0, 0), STATUS);
  CHECK(sent(), 1);
}

static void setAxis(int channel, int axis)
{
  g_model.usbJoystickCh[channel] = {};
  g_model.usbJoystickCh[channel].mode = USBJOYS_CH_AXIS;
  g_model.usbJoystickCh[channel].param = axis;
}

static void changes()
{
  // Nothing has changed: a report that waits still belongs to the descriptor
  usbJoystickSetup();
  CHECK(irqOn, true);
  CHECK(disconnections, 1);
  CHECK(dev->conn_state, USB_CONN_STATE_CONFIGURED);

  const int before = connections;
  g_model.usbJoystickExtMode = 1;
  for (int i = 0; i < 3; i++) setAxis(i, i);
  usbJoystickSetup();
  CHECK(disconnections, 2);
  collect();
  waitForConnection();
  CHECK(sent(), 0);
  const Bytes three = enumerate();
  CHECK(sent(), 1);
  CHECK(reports.back().size(), 3 * 2 + 4 + 1);
  CHECK(reports.back()[0] | reports.back()[1] << 8, 0);
  collect();

  // The descriptor stays the same
  g_model.usbJoystickCh[0].inversion = 1;
  usbJoystickSetup();
  usbJoystickPoll();
  CHECK(disconnections, 2);
  CHECK(connections, before + 1);
  CHECK(sent(), 1);
  CHECK(reports.back()[0] | reports.back()[1] << 8, 2048);

  // Two changes one after the other: the time starts again
  setAxis(3, 3);
  usbJoystickSetup();
  now += 60;
  usbJoystickPoll();
  usbJoystickSetup();  // changes nothing
  checkDisconnected();
  g_model.usbJoystickCh[4].mode = USBJOYS_CH_SIM;
  g_model.usbJoystickCh[4].param = USBJOYS_SIM_HAT;
  usbJoystickSetup();
  CHECK(disconnections, 3);
  waitForConnection();
  CHECK(connections, before + 2);
  CHECK(enumerate() == three, false);
  CHECK(sent(), 1);
  CHECK(reports.back().size(), 4 * 2 + 4 + 1 + 1);

  // Every type of device; all channels in use
  for (int mode = 0; mode < 8; mode++) {
    g_model.usbJoystickIfMode = mode;
    for (int i = 0; i < USBJ_MAX_JOYSTICK_CHANNELS; i++) {
      setAxis(i, i % (USBJOYS_AXIS_LAST + 1));
      if (i % 4) continue;
      g_model.usbJoystickCh[i].mode = USBJOYS_CH_BUTTON;
      g_model.usbJoystickCh[i].param = 0;
      g_model.usbJoystickCh[i].btn_num = i;
    }
    usbJoystickSetup();
    now += 100;
    usbJoystickPoll();
    enumerate();
    CHECK(sent(), 1);
    CHECK(reports.back().size(), eptSize);
  }
}

int main()
{
  start();
  classic();
  changes();

  if (failures) return 1;
  printf("usb_joystick_test: OK\n");
  return 0;
}
