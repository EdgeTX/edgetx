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

// Models and inputs for the comparisons in test_ui_compare.cpp

#include <random>
#include <string>
#include <vector>

#include "tests/rt_host/step_proto.h"

// Each of these writes models to /MODELS and returns the names of the files.
// They need g_model for it, so the program must not have started.

// All lines, logical switches and functions are in use, with random values
std::vector<std::string> writeRandomModels(int first, int count);
// Cases that are rare in real models
std::vector<std::string> writeSpecialModels();

// g_model gets this content; also for a test that makes its own model
void setBasicModel();
std::string writeModelFile(const std::string& name);

// Moves sticks, pots, switches and trims, always in the same way for a seed
class Movements
{
 public:
  explicit Movements(uint32_t seed) : random_(seed) {}
  void step(StepIn& in);

 private:
  int pick(int low, int high) { return low + random_() % (high - low + 1); }

  struct Analog {
    int target = -1;
    int speed;  // per ms
    int restMs;
  };
  std::mt19937 random_;
  Analog analogs_[5];
  int multiposMs_ = 0;
  int switchMs_ = 0;
  int functionSwitchMs_ = 0;
  int trimMs_ = 0;
};
