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

// Start of the UI program without an RT, and the menu entries whose work
// belongs to the RT. A function of the RT that runs here stops the test with an
// assertion.

#include <gtest/gtest.h>

#include "choice.h"
#include "edgetx.h"
#include "gui/colorlcd/radio/hw_serial.h"
#include "mainwindow.h"
#include "tasks/mixer_task.h"
#include "tests/rtif_ui/ui_program.h"

TEST(UiStart, ReachesTheMainView)
{
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  EXPECT_TRUE(mixerTaskStarted());
  ui.run(12000);  // the periodic functions of 1 s and 10 s
}

TEST(UiStart, OutputMenuKeepsTheModel)
{
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  g_model.flightModeData[0].trim[0].value = 50;
  channelOutputs[0] = 100;
  const auto limits = g_model.limitData[0];
  copySticksToOffset(0);
  copyTrimsToOffset(0);
  moveTrimsToOffsets();
  EXPECT_FALSE(memcmp(&limits, &g_model.limitData[0], sizeof(limits)));
  EXPECT_EQ(g_model.flightModeData[0].trim[0].value, 50);
  copyMinMaxToOutputs(0);
}

static Choice* firstChoice(Window* window)
{
  if (auto choice = dynamic_cast<Choice*>(window)) return choice;
  for (Window* child : window->getChildren())
    if (auto choice = firstChoice(child)) return choice;
  return nullptr;
}

TEST(UiStart, SerialMenuOnlyStoresTheMode)
{
  UiProgram ui;
  ASSERT_TRUE(ui.startToMainView());
  static const lv_coord_t cols[] = {LV_GRID_FR(1), LV_GRID_FR(1),
                                    LV_GRID_TEMPLATE_LAST};
  FlexGridLayout grid(cols);
  auto window = new Window(MainWindow::instance(), {0, 0, LCD_W, LCD_H});
  SerialConfigWindow menu(window, grid);
  Choice* mode = firstChoice(window);
  ASSERT_TRUE(mode);
  for (int value = UART_MODE_COUNT - 1; value >= 0; value--) {
    mode->setValue(value);
    EXPECT_EQ(serialGetMode(0), value);
  }
}
