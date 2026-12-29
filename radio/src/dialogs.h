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

#include "prompts.h"

// GUI-agnostic alerts and confirmations. Alerts are prompts (see prompts.h):
// they never block, and each GUI's prompt view shows them one at a time.

#if !defined(GUI)

  #define RAISE_ALERT(...)
  #define ALERT(...)
  #define drawBlockingAlert(...)

#else

inline void RAISE_ALERT(const char* title, const char* msg, const char* info,
                        uint8_t sound)
{
  promptAlert(title, msg, info, sound);
}

inline void ALERT(const char* title, const char* msg, uint8_t sound)
{
  promptAlert(title, msg, nullptr, sound);
}

// Draws an alert at once, for the few loops that still block the UI task (the
// hard power switch "model still powered" wait, B&W confirmModelChange). Only
// B&W can draw there: on colour nothing is drawn while the UI does not run.
#if defined(COLORLCD)
inline void drawBlockingAlert(const char*, const char*, const char*, uint8_t) {}
#else
void drawBlockingAlert(const char* title, const char* msg, const char* info,
                       uint8_t sound);
#endif

#if defined(COLORLCD)
#include <functional>

// Non-blocking confirmation, a PROMPT_CONFIRM with C++ callbacks (colour
// only). onConfirm() runs when the user confirms, onCancel() when the prompt
// ends any other way. If autoResolve is set it is polled each tick and, when it
// returns true, the prompt confirms itself (e.g. "model still powered" once
// telemetry stops). The callbacks run from promptsRun(), on a flat stack.
void uiConfirm(const char* title, const char* msg,
               std::function<void()> onConfirm,
               std::function<void()> onCancel = nullptr,
               std::function<bool()> autoResolve = nullptr);
#endif

#endif // GUI
