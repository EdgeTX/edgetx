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

// Replaces tasks/mixer_task.cpp in the UI role: the mixer runs on the RT, so
// there is no task and nothing to lock

#include "rtif/ui/rtif_ui_link.h"
#include "tasks.h"
#include "tasks/mixer_task.h"

// Shared code reads the stack of the mixer task
task_handle_t mixerTaskId;

volatile uint16_t timeForcePowerOffPressed;

static bool started = false;

void mixerTaskInit() {}

// The start-up is complete, the mirrored values are in use from now on
void mixerTaskStart() { started = true; }

void mixerTaskStop() { started = false; }

bool mixerTaskStarted() { return started; }

bool mixerTaskRunning() { return !rtif::uiLink.lost(); }

bool mixerTaskTryLock() { return true; }

void mixerTaskUnlock() {}
