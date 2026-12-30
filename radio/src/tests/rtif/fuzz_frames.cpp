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

// Fuzz target: messages. The harness adds the CRC and COBS, else the CRC would
// stop almost every input before the decoders.
//
// Input: setup, then for each step one byte c:
//   c < 0x80   a message: c & 3 channel, c & 4 the sequence number follows
//              (else it is the next in order), c & 8 the ack follows (else it
//              is the last sequence number sent), c & 0x10 the ack is not
//              valid, c & 0x20 a byte follows that chooses one of the reserved
//              bits 1-5 to set. Then type, payload length and payload.
//   c >= 0x80  action c & 15, its argument follows

#include <algorithm>

#include "fuzz_link.h"

int fuzzFrames(const uint8_t* data, size_t size)
{
  FuzzInput in(data, size);
  FuzzEnd end(in.next());
  while (!in.empty()) {
    const uint8_t c = in.next();
    if (c < 0x80) {
      uint8_t b0 = (c & 3) << 6 | (c & 0x10 ? 0 : 1);
      const uint8_t seq = c & 4 ? in.next() : end.nextSeq();
      const uint8_t ack = c & 8 ? in.next() : end.lastSeq();
      if (c & 0x20) b0 |= 2 << in.next() % 5;
      const uint8_t type = in.next();
      const size_t len = std::min<size_t>(in.next(), rtif::MAX_PAYLOAD);
      end.rxMessage(Bytes{b0, seq, ack, type} + in.bytes(len));
    } else {
      end.action(c & 15, in.next());
    }
    end.poll();
  }
  return 0;
}

#if defined(RTIF_FUZZER)
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  return fuzzFrames(data, size);
}
#endif
