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

#include <stdint.h>

#include <vector>

#include "rtif/rtif_frame.h"
#include "rtif/rtif_proto.h"

typedef std::vector<uint8_t> Bytes;

template <class T>
Bytes bytesOf(const T& value)
{
  const uint8_t* p = (const uint8_t*)&value;
  return Bytes(p, p + sizeof(T));
}

inline Bytes operator+(Bytes a, const Bytes& b)
{
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

inline Bytes repeat(const Bytes& part, size_t n)
{
  Bytes result;
  while (n--) result = result + part;
  return result;
}

inline Bytes helloFrom(uint8_t role, uint32_t bootId, uint32_t peerBootId)
{
  rtif::Hello h = {};
  h.role = role;
  h.bootId = bootId;
  h.peerBootId = peerBootId;
  if (role == rtif::RT_BOOT) h.entry = rtif::ENTRY_UPDATE_CMD;
  Bytes result = bytesOf(h);
  if (role == rtif::UI) result.resize(rtif::HELLO_UI_LEN);
  return result;
}
