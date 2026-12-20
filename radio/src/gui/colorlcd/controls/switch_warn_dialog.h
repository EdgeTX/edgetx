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

#pragma once

#include "fullscreen_dialog.h"
#include "mainwindow.h"
#include "edgetx.h"

// Display-only view of a PROMPT_SWITCH_WARNING. The warning state machine
// owns the input refresh, the warning predicate and the close decision; a
// key press closes the dialog, which the prompt view reports as the answer.
class SwitchWarnDialog : public FullScreenDialog
{
 public:
  SwitchWarnDialog();

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return "SwitchWarnDialog"; }
#endif

 protected:
  // rebuilds the bad-switch/pot list text each frame (display only)
  void checkEvents() override;
};
