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

// What only the RT program of the AX12 has in the messages of step_proto.h

#include <string.h>

#include "targets/ax12/rt_diag.h"
#include "targets/ax12/rt_module.h"
#include "tests/rt_host/step_proto.h"

// index of TestCall::BOARD
enum Ax12Call : uint8_t {
  AX12_MODULE_FRAME,  // may part bytes of text go to the module?
  AX12_MULTI_FRAME,   // may a frame of part bytes with the header value go to a
                      // Multi module?
  AX12_SOFT_IRQ,      // fails if the software interrupt does not call its
                      // callback only while it is enabled
};

// TestData::board
struct Ax12Data {
  RtModuleDiag module;
  RtDiag rt;  // only what rt_ui.cpp sets
};
static_assert(sizeof(Ax12Data) <= STEP_BOARD_SIZE);

inline Ax12Data ax12Data(const TestData& data)
{
  Ax12Data result;
  memcpy(&result, data.board, sizeof(result));
  return result;
}
