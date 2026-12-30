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

// Framing for links that can corrupt or lose bytes:
//   0x00 | COBS(message | crc16) | 0x00
// A message is a 4 byte header and 0 to 240 bytes of payload.
// The CRC is CRC-16/CCITT-FALSE, little-endian.

#include <stddef.h>
#include <stdint.h>

namespace rtif
{

constexpr size_t HEADER_LEN = 4;
constexpr size_t MAX_PAYLOAD = 240;
constexpr size_t MAX_MSG = HEADER_LEN + MAX_PAYLOAD;
constexpr size_t CRC_LEN = 2;
// message, CRC, one COBS code byte, two delimiters
constexpr size_t MAX_WIRE = MAX_MSG + CRC_LEN + 3;

// Returns the number of bytes written to wire, 0 if len is no message length
size_t encodeFrame(const uint8_t* msg, size_t len, uint8_t wire[MAX_WIRE]);

class Assembler
{
 public:
  // Returns the message that this byte completes, else nullptr. The message
  // is valid until the next call.
  const uint8_t* push(uint8_t byte, size_t& len);

  // Runs between two delimiters that were no valid frame
  uint32_t errors() const { return errors_; }

 private:
  void put(uint8_t byte);

  uint8_t buf_[MAX_MSG + CRC_LEN];
  uint8_t count_ = 0;     // decoded bytes in buf_
  uint8_t left_ = 0;      // bytes until the next COBS code
  bool started_ = false;  // the run has at least one byte
  bool bad_ = false;      // the run is too long, skip to the next delimiter
  uint32_t errors_ = 0;
};

}  // namespace rtif
