/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include "boot_frames.h"

#include <string.h>

#define BOOT_SYNC_SHORT  0xA6
#define BOOT_SYNC_LONG   0xA7
#define BOOT_CMD_IAP     0xC5
#define BOOT_CMD_INFO    0x0D
#define BOOT_CMD_CONFIG  0x10
#define BOOT_ADDR_HOST   0x04  // Android app
#define BOOT_ADDR_MCU    0x02
#define IAP_SUB_WRITE    0x01
#define IAP_WRITE_HDR    12    // sub, offset u32, len u16, type, crc8, pad[3]
#define CONFIG_SUB       0x02
#define CONFIG_SETTINGS  0x06
#define CONFIG_MIXES     0x04
#define CONFIG_HDR       8     // sub, kind, total u16, offset u16, len u16
#define BOOT_MAX_SHORT   0xFF
#define BOOT_MAX_LONG    0x100 // the bootloader takes no longer ones

#define MATCH_MORE 0
#define MATCH_BAD  (-1)

static uint8_t _buf[BOOT_MAX_LONG];
static uint32_t _len;  // bytes in _buf; _buf[0] is a sync byte if _len > 0

static bool _is_sync(uint8_t b)
{
  return b == BOOT_SYNC_SHORT || b == BOOT_SYNC_LONG;
}

static bool _is_mcu_dst(uint8_t b) { return b == 0x02 || b == 0x00 || b == 0xFF; }

// CRC-8/MAXIM: reflected polynomial 0x8C, init 0, no xorout. Table driven:
// one lookup per byte bounds the work per received byte (boot_frames.h).
struct Crc8MaximTable {
  uint8_t t[256];
  constexpr Crc8MaximTable() : t()
  {
    for (int v = 0; v < 256; v++) {
      uint8_t c = (uint8_t)v;
      for (int i = 0; i < 8; i++) c = (c & 1) ? (uint8_t)((c >> 1) ^ 0x8C) : (uint8_t)(c >> 1);
      t[v] = c;
    }
  }
};
static constexpr Crc8MaximTable _crc8_table;

static uint8_t _crc8_maxim(const uint8_t* p, uint32_t n)
{
  uint8_t c = 0;
  while (n--) c = _crc8_table.t[c ^ *p++];
  return c;
}

static uint32_t _get16(const uint8_t* p) { return p[0] | (uint32_t)p[1] << 8; }

static void _put16(uint8_t* p, uint32_t value)
{
  p[0] = (uint8_t)value;
  p[1] = (uint8_t)(value >> 8);
}

// Verdict on the candidate f[0..n), f[0] a sync byte: MATCH_MORE (needs more
// bytes), MATCH_BAD, or the length of the matching frame (n >= that length:
// a frame can end inside a longer candidate that failed later).
static int _check(const uint8_t* f, uint32_t n)
{
  const bool isLong = f[0] == BOOT_SYNC_LONG;
  const uint32_t cmd = isLong ? 3 : 2;  // CMD, SRC, DST follow LEN
  const uint32_t payload = cmd + 3;
  const uint32_t overhead = payload + 1;  // + CRC

  if (n < cmd) return MATCH_MORE;
  const uint32_t frameLen = isLong ? (f[1] | (uint32_t)f[2] << 8) : f[1];
  if (frameLen < overhead ||
      frameLen > (isLong ? BOOT_MAX_LONG : BOOT_MAX_SHORT))
    return MATCH_BAD;
  const uint32_t size = frameLen - overhead;  // of the payload

  // CMD, SRC, DST
  if (n > cmd && !(f[cmd] == BOOT_CMD_IAP      ? size >= IAP_WRITE_HDR
                   : f[cmd] == BOOT_CMD_CONFIG ? size == CONFIG_HDR
                                                : f[cmd] == BOOT_CMD_INFO))
    return MATCH_BAD;
  if (n > cmd + 1 && f[cmd + 1] != BOOT_ADDR_HOST) return MATCH_BAD;
  if (n > cmd + 2 && !_is_mcu_dst(f[cmd + 2])) return MATCH_BAD;

  const uint8_t* p = f + payload;
  const uint32_t got = n > payload ? n - payload : 0;
  if (got && f[cmd] == BOOT_CMD_IAP) {
    // sub-command, offset (4 bytes, 0)
    if (p[0] != IAP_SUB_WRITE) return MATCH_BAD;
    for (uint32_t i = 1; i < got && i < 5; i++)
      if (p[i]) return MATCH_BAD;
    if (got >= 7 && size != IAP_WRITE_HDR + _get16(p + 5)) return MATCH_BAD;
  } else if (got && f[cmd] == BOOT_CMD_CONFIG) {
    if (p[0] != CONFIG_SUB) return MATCH_BAD;
    if (got > 1 && p[1] != CONFIG_SETTINGS && p[1] != CONFIG_MIXES)
      return MATCH_BAD;
  }

  if (n < frameLen) return MATCH_MORE;
  return _crc8_maxim(f + 1, frameLen - 2) == f[frameLen - 1] ? (int)frameLen
                                                             : MATCH_BAD;
}

// Of a frame that _check() has accepted
static BootRequest _request(const uint8_t* f, uint16_t& offset)
{
  const uint32_t cmd = f[0] == BOOT_SYNC_LONG ? 3 : 2;
  if (f[cmd] == BOOT_CMD_IAP) return BOOT_WRITE;
  if (f[cmd] == BOOT_CMD_INFO) return BOOT_INFO;
  const uint8_t* p = f + cmd + 3;
  offset = (uint16_t)_get16(p + 4);
  return p[1] == CONFIG_SETTINGS ? BOOT_SETTINGS : BOOT_MIXES;
}

BootRequest bootFrameByte(uint8_t byte, uint16_t& offset)
{
  if (!_len && !_is_sync(byte)) return BOOT_NONE;
  // a pending candidate is shorter than its LEN (<= sizeof(_buf)), so the
  // buffer cannot be full here; kept as a bound for the write below
  if (_len >= sizeof(_buf)) _len = 0;
  _buf[_len++] = byte;

  BootRequest request = BOOT_NONE;
  while (_len) {
    int v = _check(_buf, _len);
    if (v == MATCH_MORE) break;
    // drop the matched frame or the failed sync byte, then up to the next
    // sync byte: the next candidate may start inside the dropped one
    uint32_t drop = v > 0 ? (uint32_t)v : 1;
    // one byte can end several nested frames: the WRITE is not lost
    if (v > 0 && request != BOOT_WRITE) request = _request(_buf, offset);
    while (drop < _len && !_is_sync(_buf[drop])) drop++;
    _len -= drop;
    memmove(_buf, _buf + drop, _len);
  }
  return request;
}

#define SETTINGS_SIZE 844
#define MIXES         0x800   // in the original pages; begins with its size, u32
#define MIXES_MAX     0x800   // one page
#define INFO          0x1000
#define INFO_SIZE     0x60
#define INFO_DATE     0x0C
#define INFO_SYS_ID   0x00230226
#define CONFIG_PART   200
static_assert(INFO + INFO_SIZE <= ORIGINAL_DATA_SIZE &&
              MIXES + MIXES_MAX <= INFO && SETTINGS_SIZE <= MIXES);

static uint32_t _get32(const uint8_t* p)
{
  return _get16(p) | _get16(p + 2) << 16;
}

uint32_t bootFrameAnswer(BootRequest request, uint16_t offset,
                         const uint8_t* original, uint8_t* frame)
{
  if (_get32(original + INFO) != INFO_SYS_ID) return 0;
  uint8_t* payload = frame + 5;
  uint32_t size;
  if (request == BOOT_INFO) {
    size = INFO_SIZE;
    memcpy(payload, original + INFO, size);
    memset(payload + INFO_DATE, 0, 4);
  } else if (request == BOOT_SETTINGS || request == BOOT_MIXES) {
    const bool isMixes = request == BOOT_MIXES;
    const uint8_t* data = isMixes ? original + MIXES : original;
    const uint32_t total = isMixes ? _get32(data) : SETTINGS_SIZE;
    if ((isMixes && total > MIXES_MAX) || offset >= total) return 0;
    const uint32_t rest = total - offset;
    const uint32_t len = rest < CONFIG_PART ? rest : CONFIG_PART;
    size = CONFIG_HDR + CONFIG_PART;
    memset(payload, 0, size);
    payload[0] = CONFIG_SUB;
    payload[1] = isMixes ? CONFIG_MIXES : CONFIG_SETTINGS;
    _put16(payload + 2, total);
    _put16(payload + 4, offset);
    _put16(payload + 6, len);
    memcpy(payload + CONFIG_HDR, data + offset, len);
  } else {
    return 0;
  }
  const uint32_t frameLen = size + 6;
  frame[0] = BOOT_SYNC_SHORT;
  frame[1] = (uint8_t)frameLen;
  frame[2] = request == BOOT_INFO ? BOOT_CMD_INFO : BOOT_CMD_CONFIG;
  frame[3] = BOOT_ADDR_MCU;
  frame[4] = BOOT_ADDR_HOST;
  frame[frameLen - 1] = _crc8_maxim(frame + 1, frameLen - 2);
  return frameLen;
}
