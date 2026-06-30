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

#include <functional>

// GUI-agnostic alert/confirmation dialog facade.
//
// Extracted from edgetx.h to keep that header from accumulating unrelated
// declarations. Each GUI provides the backend:
//   COLORLCD -> gui/colorlcd/libui/popups.h + fullscreen_dialog
//   B&W      -> gui/<res>/popups.h -> gui/common/stdlcd/popups_common.h
//
// The STR_* message strings are expected to be visible at the point of
// inclusion (as they were when this block lived inline in edgetx.h).

void alert(const char* title, const char* msg, uint8_t sound);

#if !defined(GUI)

  #define RAISE_ALERT(...)
  #define ALERT(...)

  inline void uiConfirm(const char* /*title*/, const char* /*msg*/,
                        std::function<void()> /*onConfirm*/,
                        std::function<void()> /*onCancel*/ = nullptr,
                        std::function<bool()> /*autoResolve*/ = nullptr)
  {
  }

#elif defined(COLORLCD)

#define TELEMETRY_CHECK_DELAY10ms 150

bool confirmationDialog(const char* title, const char* msg, bool checkPwr = true,
                        const std::function<bool(void)>& closeCondition = nullptr);

void raiseAlert(const char* title, const char* msg, const char* info,
                uint8_t sound);

inline void RAISE_ALERT(const char* title, const char* msg, const char* info,
                        uint8_t sound)
{
  raiseAlert(title, msg, info, sound);
}
inline void ALERT(const char* title, const char* msg, uint8_t sound)
{
  raiseAlert(title, msg, STR_OK, sound);
}

// Non-blocking confirmation dialog. Shows the dialog and returns immediately;
// onConfirm() runs when the user confirms, onCancel() when the dialog is
// dismissed any other way. If autoResolve is set it is polled each tick and,
// when it returns true, the dialog auto-confirms (used for conditions that
// clear themselves, e.g. "model still powered" once telemetry stops). Replaces
// the blocking confirmationDialog()/blockUntilClose() pattern at call sites.
void uiConfirm(const char* title, const char* msg,
               std::function<void()> onConfirm,
               std::function<void()> onCancel = nullptr,
               std::function<bool()> autoResolve = nullptr);

#else // !COLORLCD && GUI

#include "popups.h"

inline void RAISE_ALERT(const char* title, const char* msg, const char* info,
                        uint8_t sound)
{
  showAlertBox(title, msg, info, sound);
}

inline void ALERT(const char* title, const char* msg, uint8_t sound)
{
  alert(title, msg, sound);
}

// Non-blocking confirmation dialog. See the COLORLCD declaration above for the
// contract. autoResolve is not supported by the B&W popup machinery (no
// per-tick poll hook); the call sites that need it are COLORLCD-only.
void uiConfirm(const char* title, const char* msg,
               std::function<void()> onConfirm,
               std::function<void()> onCancel = nullptr,
               std::function<bool()> autoResolve = nullptr);

#endif // !COLORLCD && GUI
