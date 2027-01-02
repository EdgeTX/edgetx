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

/*
  Wired Xbox 360 controller (XInput) device class.

  This is a vendor specific interface, not HID: hosts select their Xbox
  controller driver from the VID/PID and the FF/5D/01 interface.
*/

#include "usbd_gamepad.h"
#include "usbd_ctlreq.h"

#define GAMEPAD_CONFIG_DESC_SIZE 48U

__ALIGN_BEGIN static uint8_t USBD_GAMEPAD_CfgDesc[GAMEPAD_CONFIG_DESC_SIZE] __ALIGN_END =
{
  /* Configuration */
  0x09, USB_DESC_TYPE_CONFIGURATION,
  LOBYTE(GAMEPAD_CONFIG_DESC_SIZE), HIBYTE(GAMEPAD_CONFIG_DESC_SIZE),
  0x01,                           /* bNumInterfaces */
  0x01,                           /* bConfigurationValue */
  0x00,                           /* iConfiguration */
  0xA0,                           /* bmAttributes: bus powered, remote wakeup */
  USBD_MAX_POWER,

  /* Interface: vendor specific, Xbox 360 controller */
  0x09, USB_DESC_TYPE_INTERFACE,
  0x00, 0x00,                     /* bInterfaceNumber, bAlternateSetting */
  0x02,                           /* bNumEndpoints */
  0xFF, 0x5D, 0x01,               /* class, subclass, protocol */
  0x00,                           /* iInterface */

  /* Xbox 360 controller descriptor (undocumented) */
  0x10, 0x21, 0x10, 0x01, 0x01, 0x24,
  GAMEPAD_EPIN_ADDR,  0x14, 0x03, 0x00, 0x03, 0x13,
  GAMEPAD_EPOUT_ADDR, 0x00, 0x03, 0x00,

  /* Endpoint IN: input reports */
  0x07, USB_DESC_TYPE_ENDPOINT, GAMEPAD_EPIN_ADDR, 0x03,
  LOBYTE(GAMEPAD_EP_SIZE), HIBYTE(GAMEPAD_EP_SIZE), 0x04,

  /* Endpoint OUT: rumble and LED commands */
  0x07, USB_DESC_TYPE_ENDPOINT, GAMEPAD_EPOUT_ADDR, 0x03,
  LOBYTE(GAMEPAD_EP_SIZE), HIBYTE(GAMEPAD_EP_SIZE), 0x08,
};

__ALIGN_BEGIN static uint8_t USBD_GAMEPAD_DeviceQualifierDesc[USB_LEN_DEV_QUALIFIER_DESC] __ALIGN_END =
{
  USB_LEN_DEV_QUALIFIER_DESC, USB_DESC_TYPE_DEVICE_QUALIFIER,
  0x00, 0x02, 0xFF, 0xFF, 0xFF, 0x40, 0x01, 0x00,
};

typedef struct {
  uint8_t altSetting;
  volatile uint8_t busy;
} GamepadState;

static GamepadState _state;
__ALIGN_BEGIN static uint8_t _rxBuffer[GAMEPAD_EP_SIZE] __ALIGN_END;

static uint8_t USBD_GAMEPAD_Init(USBD_HandleTypeDef* pdev, uint8_t cfgidx)
{
  UNUSED(cfgidx);

  pdev->ep_in[GAMEPAD_EPIN_ADDR & 0xFU].bInterval = 4;
  (void)USBD_LL_OpenEP(pdev, GAMEPAD_EPIN_ADDR, USBD_EP_TYPE_INTR, GAMEPAD_EP_SIZE);
  pdev->ep_in[GAMEPAD_EPIN_ADDR & 0xFU].is_used = 1U;

  pdev->ep_out[GAMEPAD_EPOUT_ADDR & 0xFU].bInterval = 8;
  (void)USBD_LL_OpenEP(pdev, GAMEPAD_EPOUT_ADDR, USBD_EP_TYPE_INTR, GAMEPAD_EP_SIZE);
  pdev->ep_out[GAMEPAD_EPOUT_ADDR & 0xFU].is_used = 1U;

  _state.altSetting = 0;
  _state.busy = 0;

  pdev->pClassDataCmsit[pdev->classId] = &_state;
  pdev->pClassData = &_state;

  (void)USBD_LL_PrepareReceive(pdev, GAMEPAD_EPOUT_ADDR, _rxBuffer, GAMEPAD_EP_SIZE);

  return (uint8_t)USBD_OK;
}

static uint8_t USBD_GAMEPAD_DeInit(USBD_HandleTypeDef* pdev, uint8_t cfgidx)
{
  UNUSED(cfgidx);

  (void)USBD_LL_CloseEP(pdev, GAMEPAD_EPIN_ADDR);
  pdev->ep_in[GAMEPAD_EPIN_ADDR & 0xFU].is_used = 0U;
  pdev->ep_in[GAMEPAD_EPIN_ADDR & 0xFU].bInterval = 0U;

  (void)USBD_LL_CloseEP(pdev, GAMEPAD_EPOUT_ADDR);
  pdev->ep_out[GAMEPAD_EPOUT_ADDR & 0xFU].is_used = 0U;
  pdev->ep_out[GAMEPAD_EPOUT_ADDR & 0xFU].bInterval = 0U;

  pdev->pClassDataCmsit[pdev->classId] = NULL;
  pdev->pClassData = NULL;

  return (uint8_t)USBD_OK;
}

static uint8_t USBD_GAMEPAD_Setup(USBD_HandleTypeDef* pdev,
                               USBD_SetupReqTypedef* req)
{
  static uint8_t status[2] = {0, 0};

  if ((req->bmRequest & USB_REQ_TYPE_MASK) == USB_REQ_TYPE_STANDARD) {
    switch (req->bRequest) {
      case USB_REQ_GET_STATUS:
        if (pdev->dev_state == USBD_STATE_CONFIGURED) {
          (void)USBD_CtlSendData(pdev, status, MIN(2U, req->wLength));
          return (uint8_t)USBD_OK;
        }
        break;

      case USB_REQ_GET_INTERFACE:
        if (pdev->dev_state == USBD_STATE_CONFIGURED) {
          (void)USBD_CtlSendData(pdev, &_state.altSetting,
                                 MIN(1U, req->wLength));
          return (uint8_t)USBD_OK;
        }
        break;

      case USB_REQ_SET_INTERFACE:
        if (pdev->dev_state == USBD_STATE_CONFIGURED && req->wValue == 0) {
          return (uint8_t)USBD_OK;
        }
        break;

      case USB_REQ_CLEAR_FEATURE:
        // endpoint halt is handled by the core, which has already replied
        return (uint8_t)USBD_OK;
    }
  }

  // This includes the vendor requests some hosts use to query capabilities:
  // they are optional, and a stall means "use the defaults".
  USBD_CtlError(pdev, req);
  return (uint8_t)USBD_FAIL;
}

static uint8_t USBD_GAMEPAD_DataIn(USBD_HandleTypeDef* pdev, uint8_t epnum)
{
  UNUSED(pdev);
  UNUSED(epnum);
  _state.busy = 0;
  return (uint8_t)USBD_OK;
}

static uint8_t USBD_GAMEPAD_DataOut(USBD_HandleTypeDef* pdev, uint8_t epnum)
{
  UNUSED(epnum);
  // Rumble and LED commands are accepted but ignored
  (void)USBD_LL_PrepareReceive(pdev, GAMEPAD_EPOUT_ADDR, _rxBuffer, GAMEPAD_EP_SIZE);
  return (uint8_t)USBD_OK;
}

static uint8_t* USBD_GAMEPAD_GetCfgDesc(uint16_t* length)
{
  *length = (uint16_t)sizeof(USBD_GAMEPAD_CfgDesc);
  return USBD_GAMEPAD_CfgDesc;
}

static uint8_t* USBD_GAMEPAD_GetDeviceQualifierDesc(uint16_t* length)
{
  *length = (uint16_t)sizeof(USBD_GAMEPAD_DeviceQualifierDesc);
  return USBD_GAMEPAD_DeviceQualifierDesc;
}

uint8_t USBD_GAMEPAD_SendReport(USBD_HandleTypeDef* pdev, uint8_t* report,
                             uint16_t len)
{
  if (pdev->dev_state != USBD_STATE_CONFIGURED || pdev->pClassData == NULL) {
    return (uint8_t)USBD_FAIL;
  }
  if (_state.busy) return (uint8_t)USBD_BUSY;

  _state.busy = 1;
  return (uint8_t)USBD_LL_Transmit(pdev, GAMEPAD_EPIN_ADDR, report, len);
}

USBD_ClassTypeDef USBD_GAMEPAD =
{
  USBD_GAMEPAD_Init,
  USBD_GAMEPAD_DeInit,
  USBD_GAMEPAD_Setup,
  NULL,              /* EP0_TxSent */
  NULL,              /* EP0_RxReady */
  USBD_GAMEPAD_DataIn,
  USBD_GAMEPAD_DataOut,
  NULL,              /* SOF */
  NULL,              /* IsoINIncomplete */
  NULL,              /* IsoOUTIncomplete */
  USBD_GAMEPAD_GetCfgDesc,
  USBD_GAMEPAD_GetCfgDesc,
  USBD_GAMEPAD_GetCfgDesc,
  USBD_GAMEPAD_GetDeviceQualifierDesc,
};
