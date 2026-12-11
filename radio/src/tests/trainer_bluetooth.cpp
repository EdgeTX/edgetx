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

#include "gtests.h"

#if defined(COLORLCD) && defined(BLUETOOTH)

#include <cstring>
#include <string>

#include "bluetooth.h"
#include "mainwindow.h"
#include "trainer_bluetooth.h"
#include "view_main.h"

static std::string getLocalAddrLabelText(BluetoothTrainerWindow* bt)
{
  for (auto line : bt->getChildren()) {
    const auto& children = line->getChildren();
    auto it = children.begin();
    if (it != children.end()) {
      lv_obj_t* firstObj = (*it)->getLvObj();
      if (firstObj && lv_obj_check_type(firstObj, &lv_label_class) &&
          strcmp(lv_label_get_text(firstObj), STR_BLUETOOTH_LOCAL_ADDR) == 0) {
        ++it;
        if (it != children.end()) {
          lv_obj_t* valObj = (*it)->getLvObj();
          if (valObj && lv_obj_check_type(valObj, &lv_label_class)) {
            const char* txt = lv_label_get_text(valObj);
            return txt ? txt : "";
          }
        }
      }
    }
  }
  return "<missing>";
}

static void resetBluetoothState()
{
  bluetooth.state = BLUETOOTH_STATE_OFF;
  memset(bluetooth.localAddr, 0, sizeof(bluetooth.localAddr));
  memset(bluetooth.distantAddr, 0, sizeof(bluetooth.distantAddr));
  reusableBuffer.moduleSetup.bt.devicesCount = 0;
}

TEST(BluetoothTrainerWindow, refreshesLocalAddrAfterInit)
{
  resetBluetoothState();
  ViewMain::instance();
  MainWindow::instance()->run();

  auto bt = new BluetoothTrainerWindow(MainWindow::instance());
  bt->refresh();
  EXPECT_EQ(getLocalAddrLabelText(bt), "---");

  // Simulate handshake completing after Init is pressed
  strcpy(bluetooth.localAddr, "11:22:33:44:55:66");
  bluetooth.state = BLUETOOTH_STATE_IDLE;
  bt->checkEvents();
  EXPECT_EQ(getLocalAddrLabelText(bt), "11:22:33:44:55:66");

  // Local address update without a state transition must also refresh
  strcpy(bluetooth.localAddr, "AA:BB:CC:DD:EE:FF");
  bt->checkEvents();
  EXPECT_EQ(getLocalAddrLabelText(bt), "AA:BB:CC:DD:EE:FF");

  bt->closeWindow();
  MainWindow::instance()->run();
  resetBluetoothState();
}

TEST(BluetoothTrainerWindow, refreshesLocalAddrInSlaveMode)
{
  resetBluetoothState();
  ViewMain::instance();
  MainWindow::instance()->run();

  auto bt = new BluetoothTrainerWindow(MainWindow::instance());
  bt->setMaster(false);
  bt->refresh();
  EXPECT_EQ(getLocalAddrLabelText(bt), "---");

  strcpy(bluetooth.localAddr, "01:02:03:04:05:06");
  bluetooth.state = BLUETOOTH_STATE_IDLE;
  bt->checkEvents();
  EXPECT_EQ(getLocalAddrLabelText(bt), "01:02:03:04:05:06");

  bluetooth.localAddr[0] = '\0';
  bt->checkEvents();
  EXPECT_EQ(getLocalAddrLabelText(bt), "---");

  bt->closeWindow();
  MainWindow::instance()->run();
  resetBluetoothState();
}

TEST(BluetoothTrainerWindow, displaysPreexistingLocalAddrOnConstruction)
{
  resetBluetoothState();
  strcpy(bluetooth.localAddr, "DE:AD:BE:EF:00:01");
  bluetooth.state = BLUETOOTH_STATE_IDLE;
  ViewMain::instance();
  MainWindow::instance()->run();

  auto bt = new BluetoothTrainerWindow(MainWindow::instance());
  EXPECT_EQ(getLocalAddrLabelText(bt), "DE:AD:BE:EF:00:01");

  bt->closeWindow();
  MainWindow::instance()->run();
  resetBluetoothState();
}

#endif
