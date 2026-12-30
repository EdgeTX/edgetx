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

// The functions of os/*.h for the tests: one step is one millisecond. The
// tasks are coroutines and run one after the other, so every run is the same.
// There is no preemption: a task runs until it sleeps or waits for a mutex.

#include <stdint.h>

// Starts the scheduler with the first call. Adds 1 ms, then runs every task
// that is due, the highest priority first, until all of them sleep.
void steppedRun();

// The task does not run for so many milliseconds, as if it waited for something
void steppedBlock(const char* task, uint32_t ms);

// Changes with each task that runs, its name and time
uint32_t steppedTrace();

// Ends the process with a message
[[noreturn]] void steppedFail(const char* what);
