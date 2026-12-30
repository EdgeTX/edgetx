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

#include "rtif/rtif_frame.h"

#include "crc.h"

namespace rtif
{

constexpr uint16_t CRC_INIT = 0xFFFF;

size_t encodeFrame(const uint8_t* msg, size_t len, uint8_t wire[MAX_WIRE])
{
  if (len < HEADER_LEN || len > MAX_MSG) return 0;

  const uint16_t crc = crc16(CRC_1021, msg, len, CRC_INIT);

  // At most 246 bytes are encoded, so a code never reaches 0xFF and the
  // encoder does not need the COBS case of a full group.
  size_t code = 1;
  size_t out = 2;
  wire[0] = 0;
  for (size_t i = 0; i < len + CRC_LEN; i++) {
    const uint8_t byte = i < len ? msg[i] : (uint8_t)(crc >> (8 * (i - len)));
    if (byte) {
      wire[out++] = byte;
    } else {
      wire[code] = (uint8_t)(out - code);
      code = out++;
    }
  }
  wire[code] = (uint8_t)(out - code);
  wire[out++] = 0;
  return out;
}

void Assembler::put(uint8_t byte)
{
  if (count_ < sizeof(buf_))
    buf_[count_++] = byte;
  else
    bad_ = true;
}

const uint8_t* Assembler::push(uint8_t byte, size_t& len)
{
  if (byte != 0) {
    if (bad_) return nullptr;
    if (left_ > 0) {
      put(byte);
      left_--;
    } else {
      // Each group but the last one stands for its bytes and a zero. The
      // exception for the code 0xFF never matters: that group does not fit.
      if (started_) put(0);
      left_ = byte - 1;
      started_ = true;
    }
    return nullptr;
  }

  // Every frame starts and ends with a delimiter: an empty run is no error
  if (!started_) return nullptr;

  const size_t msgLen = count_ - CRC_LEN;
  const bool ok = !bad_ && left_ == 0 && count_ >= HEADER_LEN + CRC_LEN &&
                  crc16(CRC_1021, buf_, msgLen, CRC_INIT) ==
                      (buf_[msgLen] | buf_[msgLen + 1] << 8);
  count_ = 0;
  left_ = 0;
  started_ = false;
  bad_ = false;
  if (!ok) {
    errors_++;
    return nullptr;
  }
  len = msgLen;
  return buf_;
}

}  // namespace rtif
