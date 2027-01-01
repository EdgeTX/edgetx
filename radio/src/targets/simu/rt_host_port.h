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

// The port of the UI role on a PC: the RT is the program of tests/rt_host. The
// environment variable RT_HOST has its path; without it there is no RT. The
// sticks, switches, keys and trims of the simulator are the hardware of the
// RT.

#include <functional>
#include <string>
#include <vector>

#include "tests/rt_host/step_proto.h"

// One millisecond of the RT. rx: the bytes from the UI, tx: the bytes for it.
using RtHostStep = std::function<void(const std::vector<uint8_t>& rx,
                                      std::vector<uint8_t>& tx)>;

// The step of the program. A test can put its own one in front of it, or in its
// place.
void rtHostProcessStep(const std::vector<uint8_t>& rx,
                       std::vector<uint8_t>& tx);
// The same with values for telemetry, so that something moves on the screen
void rtHostDemoStep(const std::vector<uint8_t>& rx, std::vector<uint8_t>& tx);
extern RtHostStep rtHostStep;

// Answer to TestCall::READ_IMAGES
struct RtHostImages {
  uint8_t radio[STEP_RADIO_SIZE];
  uint8_t model[STEP_MODEL_SIZE];
  uint8_t crcs[2 * sizeof(uint32_t)];  // rtImageCrc() of both
};
extern RtHostImages rtHostImages;

// Directory for what the RT keeps after its end, empty: it keeps nothing
extern std::string rtHostMemory;

// Ends the program like an interruption of the supply. It starts again at the
// earliest 1 s after its last start. TestCall::RESET is a reset.
void rtHostKill();

// Calls for the next step, their results, and how often the program was started
extern std::vector<TestCall> rtHostCalls;
extern StepOut rtHostOut;
// Bytes of the modules for the next step, and what they got in the last one
extern std::vector<uint8_t> rtHostModuleRx[STEP_MODULES];
extern std::vector<uint8_t> rtHostModuleTx[STEP_MODULES];
extern unsigned rtHostStarts;

// What the window of the simulator tells about the RT
std::string rtHostStatus();
