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

#pragma once

// What both programs of step_proto.h have in common: the RT firmware (main.cpp)
// and an EdgeTX without a split (tests/reference)

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "tests/rt_host/step_proto.h"

extern StepIn stepIn;
extern std::vector<TestCall> stepCalls;
extern StepOut stepOut;

// The first run of the mixer is not before this time
extern uint32_t mixerStartMs;
extern uint32_t mixerPeriodMs;

// Appends the bytes for the link to rx. False: the test has ended.
bool stepReceive(std::vector<uint8_t>& rx);
// Before the tasks run
void stepApplyInputs();
// False: not a call for both programs
bool stepExecute(const TestCall& call);

// Sends stepOut with tx and the bytes for the modules
void stepAnswer(const std::vector<uint8_t>& tx);
// Fills stepOut.joystick, after a run of the mixer
void stepJoystickReport();
void stepTransmit(const void* data, size_t len);
