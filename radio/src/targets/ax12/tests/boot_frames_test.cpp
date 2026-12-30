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

// Host test: boot_frames.cpp reports a CRC-valid 0xC5
// WRITE at offset 0 from the Android app and nothing else, also in long random
// and COBS streams. And the answers to the other requests, from made-up
// pages. Built by run.sh.

#include "targets/ax12/boot_frames.cpp"

#include <chrono>
#include <stdio.h>
#include <vector>

typedef std::vector<uint8_t> Bytes;

static int failures;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                           \
    }                                                       \
  } while (0)

// Known good frames: a WRITE without data, one with the bytes 0 to 127, and a
// request for the info record
static const uint8_t IAP_ENTER[] = {
  0xa6, 0x12, 0xc5, 0x04, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x29,
};
static const uint8_t IAP_WRITE0[] = {
  0xa6, 0x92, 0xc5, 0x04, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00,
  0x00, 0x44, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
  0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12,
  0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e,
  0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a,
  0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36,
  0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42,
  0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e,
  0x4f, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a,
  0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66,
  0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x70, 0x71, 0x72,
  0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e,
  0x7f, 0xd9,
};
static const uint8_t IAP_INFO[] = {
  0xa6, 0x06, 0x0d, 0x04, 0x02, 0x9e,
};

// Valid frames with other commands and addresses
static const uint8_t OTHER_SHORT[] = {0xa6, 0x08, 0x10, 0x02, 0x04, 0x03, 0x00, 0x11};
static const uint8_t OTHER_LONG[] = {
  0xa6, 0x15, 0xc3, 0x02, 0x00, 0xea, 0x0d, 0x3a, 0xea, 0xee, 0x10,
  0x00, 0x00, 0x4e, 0x20, 0xff, 0xff, 0xf7, 0xd6, 0xb0, 0x7d,
};

static Bytes bytes(const uint8_t* p, size_t n) { return Bytes(p, p + n); }
#define BYTES(a) bytes(a, sizeof(a))

// A6 short form up to 255 bytes,
// else A7; longForm forces A7.
static Bytes frame(uint8_t cmd, uint8_t src, uint8_t dst, const Bytes& payload,
                   bool longForm = false)
{
  Bytes f;
  if (!longForm && payload.size() + 6 <= 0xFF) {
    f = {BOOT_SYNC_SHORT, (uint8_t)(payload.size() + 6)};
  } else {
    size_t len = payload.size() + 7;
    f = {BOOT_SYNC_LONG, (uint8_t)len, (uint8_t)(len >> 8)};
  }
  f.insert(f.end(), {cmd, src, dst});
  f.insert(f.end(), payload.begin(), payload.end());
  f.push_back(_crc8_maxim(f.data() + 1, f.size() - 1));
  return f;
}

// 01 offset len type crc8(data) 00 00 00 data
static Bytes writePayload(uint32_t offset, const Bytes& data, uint8_t sub = IAP_SUB_WRITE)
{
  Bytes p = {sub,
             (uint8_t)offset, (uint8_t)(offset >> 8), (uint8_t)(offset >> 16),
             (uint8_t)(offset >> 24),
             (uint8_t)data.size(), (uint8_t)(data.size() >> 8),
             0, _crc8_maxim(data.data(), data.size()), 0, 0, 0};
  p.insert(p.end(), data.begin(), data.end());
  return p;
}

static Bytes ramp(size_t n)
{
  Bytes d(n);
  for (size_t i = 0; i < n; i++) d[i] = (uint8_t)i;
  return d;
}

static Bytes write(uint32_t offset, size_t dataLen, uint8_t dst = 0x02,
                   bool longForm = false)
{
  return frame(BOOT_CMD_IAP, BOOT_ADDR_HOST, dst, writePayload(offset, ramp(dataLen)),
               longForm);
}

static void fixCrc(Bytes& f) { f.back() = _crc8_maxim(f.data() + 1, f.size() - 2); }

static Bytes cat(std::initializer_list<Bytes> parts)
{
  Bytes all;
  for (const auto& p : parts) all.insert(all.end(), p.begin(), p.end());
  return all;
}

// Drops a pending candidate (the matcher's own static state, included above)
static void resetMatcher() { _len = 0; }

static bool isWrite(uint8_t byte)
{
  uint16_t offset = 0;
  return bootFrameByte(byte, offset) == BOOT_WRITE;
}

// Feeds a stream from a reset matcher; returns the match count and the
// stream index of the last match in *lastAt.
static uint32_t feed(const Bytes& s, size_t* lastAt = nullptr)
{
  resetMatcher();
  uint32_t n = 0;
  for (size_t i = 0; i < s.size(); i++) {
    if (isWrite(s[i])) {
      n++;
      if (lastAt) *lastAt = i;
    }
  }
  return n;
}

// Reported once, on the frame's last byte
static bool reportedOnce(const Bytes& f)
{
  size_t at = 0;
  return feed(f, &at) == 1 && at == f.size() - 1;
}

// xorshift64*: deterministic stream for the volume tests
static uint64_t rngState = 0x9E3779B97F4A7C15ull;
static uint64_t rng()
{
  rngState ^= rngState >> 12;
  rngState ^= rngState << 25;
  rngState ^= rngState >> 27;
  return rngState * 0x2545F4914F6CDD1Dull;
}

// COBS (as the rtif link): encoded payload, then the 0x00 delimiter
static void cobsAppend(Bytes& out, const Bytes& in)
{
  size_t code = out.size();
  out.push_back(1);
  for (uint8_t b : in) {
    if (b) {
      out.push_back(b);
      out[code]++;
    }
    if (!b || out[code] == 0xFF) {
      code = out.size();
      out.push_back(1);
    }
  }
  out.push_back(0);
}

static Bytes cobsFrame(size_t len)
{
  Bytes p(len);
  for (auto& b : p) b = (uint8_t)rng();
  Bytes out;
  cobsAppend(out, p);
  return out;
}

static double secondsSince(std::chrono::steady_clock::time_point t0)
{
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

static void testKnownFrames()
{
  // CRC-8/MAXIM check value
  const uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  CHECK(_crc8_maxim(check, sizeof(check)) == 0xA1);

  // frame() and writePayload() make the same bytes
  CHECK(write(0, 0) == BYTES(IAP_ENTER));
  CHECK(write(0, 128) == BYTES(IAP_WRITE0));
  CHECK(frame(0x0D, BOOT_ADDR_HOST, 0x02, {}) == BYTES(IAP_INFO));

  CHECK(reportedOnce(BYTES(IAP_ENTER)));
  CHECK(reportedOnce(BYTES(IAP_WRITE0)));
  CHECK(feed(BYTES(IAP_INFO)) == 0);
}

static void testAccepted()
{
  CHECK(reportedOnce(write(0, 128, 0x00)));  // broadcast
  CHECK(reportedOnce(write(0, 128, 0xFF)));
  CHECK(reportedOnce(write(0, 1)));
  // largest frames: short LEN 255, long LEN 0x100 (the most)
  CHECK(write(0, 237).size() == 0xFF && reportedOnce(write(0, 237)));
  Bytes longMax = write(0, 237, 0x02, true);
  CHECK(longMax.size() == 0x100 && longMax[0] == BOOT_SYNC_LONG);
  CHECK(reportedOnce(longMax));
  CHECK(reportedOnce(write(0, 16, 0x02, true)));  // long form, small

  // back to back, and after other frames
  CHECK(feed(cat({BYTES(IAP_ENTER), BYTES(IAP_WRITE0)})) == 2);
  CHECK(feed(cat({BYTES(IAP_INFO), BYTES(OTHER_SHORT), BYTES(IAP_WRITE0)})) == 1);

  // false starts before the frame: a candidate inside a failed one is found
  CHECK(feed(cat({{0xA6, 0xFF}, BYTES(IAP_ENTER)})) == 1);
  CHECK(feed(cat({{0xA7, 0x00, 0x01, 0xC5, 0x04}, BYTES(IAP_ENTER)})) == 1);
  // a truncated WRITE header (waits for 146 bytes, CRC fails) with a whole
  // enter frame inside it: reported when the outer candidate fails
  Bytes truncated = BYTES(IAP_WRITE0);
  truncated.resize(40);
  size_t at = 0;
  Bytes s = cat({truncated, BYTES(IAP_ENTER), Bytes(100, 0x55)});
  CHECK(feed(s, &at) == 1 && at == BYTES(IAP_WRITE0).size() - 1);

  // between rtif COBS frames
  CHECK(feed(cat({cobsFrame(40), BYTES(IAP_WRITE0), cobsFrame(300)})) == 1);
}

// Valid frames that do not start an update
static void testRejectedOtherTraffic()
{
  CHECK(feed(BYTES(OTHER_SHORT)) == 0);
  CHECK(feed(BYTES(OTHER_LONG)) == 0);
  CHECK(feed(write(0x800, 128)) == 0);       // next page
  CHECK(feed(write(1, 128)) == 0);
  CHECK(feed(write(0x01000000, 128)) == 0);  // offset high byte
  // END (sub-command FF) and READ (80)
  CHECK(feed(frame(BOOT_CMD_IAP, BOOT_ADDR_HOST, 0x02,
                   writePayload(0, ramp(42), 0xFF))) == 0);
  CHECK(feed(frame(BOOT_CMD_IAP, BOOT_ADDR_HOST, 0x02,
                   writePayload(0, ramp(0), 0x80))) == 0);
  // other command with the same payload (0xC4)
  CHECK(feed(frame(0xC4, BOOT_ADDR_HOST, 0x02, writePayload(0, ramp(128)))) == 0);
}

static void testRejectedAddresses()
{
  // src != 0x04 (e.g. the bootloader's echo, src 02 dst 04)
  for (uint8_t src : {0x00, 0x02, 0x05, 0xFF})
    CHECK(feed(frame(BOOT_CMD_IAP, src, 0x02, writePayload(0, ramp(128)))) == 0);
  // dst not the MCU
  for (uint8_t dst : {0x01, 0x03, 0x04, 0xFE})
    CHECK(feed(write(0, 128, dst)) == 0);
}

static void testRejectedCrcLen()
{
  // bad CRC
  Bytes f = BYTES(IAP_WRITE0);
  f.back() ^= 0x01;
  CHECK(feed(f) == 0);
  // XOR checksum: only CRC-8 counts
  f = BYTES(IAP_ENTER);
  uint8_t x = 0;
  for (size_t i = 1; i + 1 < f.size(); i++) x ^= f[i];
  CHECK(x != f.back());
  f.back() = x;
  CHECK(feed(f) == 0);

  // wrong LEN with a valid CRC: one byte more and one less than the data
  f = BYTES(IAP_WRITE0);
  f.insert(f.end() - 1, 0x00);
  f[1]++;
  fixCrc(f);
  CHECK(feed(f) == 0);
  f = BYTES(IAP_WRITE0);
  f.erase(f.end() - 2);
  f[1]--;
  fixCrc(f);
  CHECK(feed(f) == 0);
  // data len field disagrees with LEN
  f = BYTES(IAP_WRITE0);
  f[10]--;
  fixCrc(f);
  CHECK(feed(f) == 0);
  // long form above the limit (LEN 0x101)
  f = write(0, 238, 0x02, true);
  CHECK(f.size() == 0x101 && feed(f) == 0);
  // short form LEN below the WRITE header
  CHECK(feed({0xA6, 0x11, 0xC5, 0x04, 0x02, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}) == 0);
}

static void testRejectedTruncatedInterleaved()
{
  // truncated: every proper prefix. (Followed by enough other bytes to fill
  // LEN, the CRC-8 alone decides: 1 in 256.)
  Bytes f = BYTES(IAP_WRITE0);
  bool none = true;
  for (size_t n = 0; n < f.size(); n++) {
    Bytes p(f.begin(), f.begin() + n);
    none = none && feed(p) == 0;
  }
  CHECK(none);

  // a COBS frame interleaved into the WRITE frame
  f = BYTES(IAP_WRITE0);
  Bytes split(f.begin(), f.begin() + 60);
  split = cat({split, cobsFrame(30), Bytes(f.begin() + 60, f.end())});
  CHECK(feed(split) == 0);
  // the same with the frame's sync byte, LEN or CRC byte split off
  for (size_t cut : {(size_t)1, (size_t)2, f.size() - 1}) {
    Bytes g(f.begin(), f.begin() + cut);
    g = cat({g, cobsFrame(30), Bytes(f.begin() + cut, f.end())});
    CHECK(feed(g) == 0);
  }
}

static const size_t CHUNK = 1 << 20;

// >= 100 MB of random bytes: no match
static void testVolumeRandom()
{
  const size_t RANDOM_MB = 128;
  Bytes buf(CHUNK);
  auto t0 = std::chrono::steady_clock::now();
  resetMatcher();
  uint32_t matches = 0;
  for (size_t mb = 0; mb < RANDOM_MB; mb++) {
    for (size_t i = 0; i < CHUNK; i += 8) {
      uint64_t r = rng();
      for (int k = 0; k < 8; k++) buf[i + k] = (uint8_t)(r >> (8 * k));
    }
    for (uint8_t b : buf) matches += isWrite(b);
  }
  CHECK(matches == 0);
  printf("boot_frames_test: random %zu MiB %u matches (%.2f s)\n", RANDOM_MB, matches,
         secondsSince(t0));
}

// generated COBS traffic: no match
static void testVolumeCobs()
{
  const size_t COBS_MB = 64;
  auto t0 = std::chrono::steady_clock::now();
  resetMatcher();
  uint32_t matches = 0;
  size_t bytes = 0, frames = 0;
  while (bytes < COBS_MB * CHUNK) {
    Bytes f = cobsFrame(1 + rng() % 300);
    for (uint8_t b : f) matches += isWrite(b);
    bytes += f.size();
    frames++;
  }
  CHECK(matches == 0);
  printf("boot_frames_test: COBS %zu MiB in %zu frames %u matches (%.2f s)\n",
         bytes >> 20, frames, matches, secondsSince(t0));
}

// Bytes of such frames only: many candidates reach the CRC check; no match
static void testVolumeAlphabet()
{
  static const uint8_t ALPHABET[] = {0xA6, 0xA7, 0xC5, 0x04, 0x02, 0x00,
                                     0xFF, 0x01, 0x12, 0x92, 0x80};
  const size_t ALPHABET_MB = 16;
  auto t0 = std::chrono::steady_clock::now();
  resetMatcher();
  uint32_t matches = 0;
  for (size_t i = 0; i < ALPHABET_MB * CHUNK; i++)
    matches += isWrite(ALPHABET[rng() % sizeof(ALPHABET)]);
  CHECK(matches == 0);
  printf("boot_frames_test: frame alphabet %zu MiB %u matches (%.2f s)\n", ALPHABET_MB,
         matches, secondsSince(t0));
}

// WRITE frames planted in random bytes: each one found exactly once
static void testVolumePlanted()
{
  const uint32_t PLANTED = 1000;
  Bytes s;
  for (uint32_t i = 0; i < PLANTED; i++) {
    size_t gap = rng() % 2000;
    for (size_t k = 0; k < gap; k++) s.push_back((uint8_t)rng());
    if (i % 2) s.push_back(0xA6);  // a false start right before the frame
    const Bytes& f = (i % 3) ? BYTES(IAP_WRITE0) : BYTES(IAP_ENTER);
    s.insert(s.end(), f.begin(), f.end());
  }
  uint32_t found = feed(s);
  CHECK(found == PLANTED);
  printf("boot_frames_test: planted %u/%u found\n", found, PLANTED);
}

// ---- The other requests

// The requests in a stream, and the offset of the last one
static std::vector<BootRequest> requests(const Bytes& s, uint16_t* offset = nullptr)
{
  resetMatcher();
  std::vector<BootRequest> all;
  for (uint8_t b : s) {
    uint16_t o = 0;
    const BootRequest r = bootFrameByte(b, o);
    if (r == BOOT_NONE) continue;
    all.push_back(r);
    if (offset) *offset = o;
  }
  return all;
}

static bool only(const Bytes& s, BootRequest r)
{
  return requests(s) == std::vector<BootRequest>{r};
}

static Bytes config(uint8_t kind, uint16_t offset, uint8_t src = BOOT_ADDR_HOST,
                    uint8_t dst = 0x02)
{
  // total and length do not count
  return frame(BOOT_CMD_CONFIG, src, dst,
               {CONFIG_SUB, kind, 0x34, 0x12, (uint8_t)offset,
                (uint8_t)(offset >> 8), 0xC8, 0xFF});
}

static void testRequests()
{
  const uint8_t HOST = BOOT_ADDR_HOST;
  CHECK(only(BYTES(IAP_INFO), BOOT_INFO));
  CHECK(only(BYTES(IAP_ENTER), BOOT_WRITE));
  for (size_t size : {0, 1, 12, 249}) {
    CHECK(only(frame(BOOT_CMD_INFO, HOST, 0x02, ramp(size)), BOOT_INFO));
    CHECK(only(frame(BOOT_CMD_INFO, HOST, 0x02, ramp(size), true), BOOT_INFO));
  }
  uint16_t offset = 0;
  CHECK(requests(config(6, 0x0320), &offset).size() == 1 && offset == 0x0320);
  CHECK(only(config(6, 0), BOOT_SETTINGS));
  CHECK(requests(config(4, 0xFFFF), &offset).size() == 1 && offset == 0xFFFF);
  CHECK(only(config(4, 0), BOOT_MIXES));

  for (uint8_t dst : {0x00, 0xFF}) {
    CHECK(only(frame(BOOT_CMD_INFO, HOST, dst, ramp(12)), BOOT_INFO));
    CHECK(only(config(6, 0, HOST, dst), BOOT_SETTINGS));
  }
  for (uint8_t dst : {0x01, 0x03, 0x04, 0xFE}) {
    CHECK(requests(frame(BOOT_CMD_INFO, HOST, dst, ramp(12))).empty());
    CHECK(requests(config(6, 0, HOST, dst)).empty());
  }
  for (uint8_t src : {0x00, 0x02, 0x05, 0xFF}) {
    CHECK(requests(frame(BOOT_CMD_INFO, src, 0x02, ramp(12))).empty());
    CHECK(requests(config(4, 0, src)).empty());
  }
  for (Bytes f : {BYTES(IAP_INFO), frame(BOOT_CMD_INFO, HOST, 0x02, ramp(12)),
                  config(6, 0), config(4, 200)}) {
    f.back() ^= 0x01;
    CHECK(requests(f).empty());
  }

  // other configurations and lengths
  for (int sub = 0; sub < 256; sub++) {
    for (int kind = 0; kind < 256; kind++) {
      if (sub == CONFIG_SUB && (kind == 4 || kind == 6)) continue;
      if (!requests(frame(BOOT_CMD_CONFIG, HOST, 0x02,
                          {(uint8_t)sub, (uint8_t)kind, 0, 0, 0, 0, 0, 0})).empty())
        CHECK(!"another configuration");
    }
  }
  for (size_t size : {0, 1, 2, 7, 9, 208}) {
    Bytes payload(size);
    if (size > 1) payload[0] = CONFIG_SUB, payload[1] = 6;
    CHECK(requests(frame(BOOT_CMD_CONFIG, HOST, 0x02, payload)).empty());
  }

  // a WRITE is reported whatever is around it
  CHECK(requests(cat({frame(BOOT_CMD_INFO, HOST, 0x02, ramp(12)), config(6, 0),
                      BYTES(IAP_WRITE0), BYTES(IAP_INFO)})) ==
        (std::vector<BootRequest>{BOOT_INFO, BOOT_SETTINGS, BOOT_WRITE, BOOT_INFO}));
}

static Bytes answer(BootRequest request, uint16_t offset, const Bytes& original)
{
  Bytes f(BOOT_MAX_ANSWER + 8, 0xEE);
  const uint32_t len = bootFrameAnswer(request, offset, original.data(), f.data());
  for (size_t i = len; i < f.size(); i++)
    if (f[i] != 0xEE) CHECK(!"writes behind the frame");
  f.resize(len);
  return f;
}

// Exact size, so that a sanitizer sees a read behind the pages
static Bytes madeUpPages()
{
  Bytes original(ORIGINAL_DATA_SIZE);
  for (auto& b : original) b = (uint8_t)rng();
  const uint8_t head[] = {0x26, 0x02, 0x23, 0};
  memcpy(&original[INFO], head, 4);
  const uint8_t date[] = {0x40, 0xE2, 0x01, 0};
  memcpy(&original[INFO + INFO_DATE], date, 4);
  const uint8_t total[] = {0xF7, 0x01, 0, 0};  // 503
  memcpy(&original[MIXES], total, 4);
  return original;
}

static void testAllParts(const Bytes& original, BootRequest request, uint8_t kind,
                         size_t begin, size_t total)
{
  Bytes all;
  for (size_t offset = 0; offset < total; offset += 200) {
    const size_t len = total - offset < 200 ? total - offset : 200;
    Bytes payload = {2, kind, (uint8_t)total, (uint8_t)(total >> 8),
                     (uint8_t)offset, (uint8_t)(offset >> 8), (uint8_t)len, 0};
    payload.insert(payload.end(), original.begin() + begin + offset,
                   original.begin() + begin + offset + len);
    payload.resize(208);
    CHECK(answer(request, offset, original) == frame(0x10, 0x02, 0x04, payload));
  }
  CHECK(answer(request, total - 1, original).size() == 214);
  for (size_t offset : {total, total + 1, (size_t)0xFFFF})
    CHECK(answer(request, offset, original).empty());
}

static void testAnswers(const Bytes& original)
{
  Bytes record(original.begin() + INFO, original.begin() + INFO + 0x60);
  CHECK(record[0x0C] || record[0x0D] || record[0x0E]);
  std::fill_n(record.begin() + 0x0C, 4, 0);
  CHECK(answer(BOOT_INFO, 0, original) == frame(0x0D, 0x02, 0x04, record));
  testAllParts(original, BOOT_SETTINGS, 6, 0, 844);
  testAllParts(original, BOOT_MIXES, 4, 0x800, _get32(&original[0x800]));
  CHECK(answer(BOOT_NONE, 0, original).empty());
  CHECK(answer(BOOT_WRITE, 0, original).empty());
}

static void testAnswersOfMadeUpPages()
{
  Bytes original = madeUpPages();
  testAnswers(original);

  // size of the mixes: one page is the most
  for (uint32_t total : {1u, 200u, 201u, 2048u}) {
    original[MIXES] = (uint8_t)total;
    original[MIXES + 1] = (uint8_t)(total >> 8);
    testAllParts(original, BOOT_MIXES, 4, 0x800, total);
  }
  for (uint32_t total : {0u, 2049u, 0x10001u, 0xFFFFFFFFu}) {
    for (int i = 0; i < 4; i++) original[MIXES + i] = (uint8_t)(total >> 8 * i);
    CHECK(answer(BOOT_MIXES, 0, original).empty());
    CHECK(!answer(BOOT_SETTINGS, 0, original).empty());
  }

  // no record of this board: silence
  for (int i = 0; i < 4; i++) {
    original = madeUpPages();
    original[INFO + i] ^= 0x01;
    for (BootRequest r : {BOOT_INFO, BOOT_SETTINGS, BOOT_MIXES})
      CHECK(answer(r, 0, original).empty());
  }
  original.assign(ORIGINAL_DATA_SIZE, 0xFF);
  CHECK(answer(BOOT_INFO, 0, original).empty());
}

int main()
{
  testKnownFrames();
  testAccepted();
  testRejectedOtherTraffic();
  testRejectedAddresses();
  testRejectedCrcLen();
  testRejectedTruncatedInterleaved();
  testRequests();
  testAnswersOfMadeUpPages();
  testVolumeRandom();
  testVolumeCobs();
  testVolumeAlphabet();
  testVolumePlanted();
  printf("boot_frames_test: %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures ? 1 : 0;
}
