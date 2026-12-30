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

// Fuzz target: raw bytes and time. Finds faults in the framing.
//
// Input: setup, then for each step one byte c:
//   c < 0xF0   c + 1 received bytes follow
//   c >= 0xF0  action c & 15, its argument follows

#include "fuzz_link.h"

int fuzzStream(const uint8_t* data, size_t size)
{
  FuzzInput in(data, size);
  FuzzEnd end(in.next());
  while (!in.empty()) {
    const uint8_t c = in.next();
    if (c < 0xF0)
      for (uint8_t b : in.bytes(c + 1)) end.rx(b);
    else
      end.action(c & 15, in.next());
    end.poll();
  }
  return 0;
}

#if defined(RTIF_FUZZER)
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  return fuzzStream(data, size);
}
#endif
