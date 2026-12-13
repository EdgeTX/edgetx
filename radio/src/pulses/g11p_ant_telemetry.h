#pragma once
#include <stdint.h>

namespace g11p_ant {
// No link decision, RF reply or global EdgeTX sensor side effects here. The
// numbers are individual observations, never a lifetime or an atomic snapshot.
struct Sensors {
  int16_t quality = -1;  // 0..100; not RSSI in dBm
  uint16_t rxMv = 0;    // Receiver supply; not the external pack
  uint16_t bvdCv = 0;   // Built-in voltage input, if available
  uint8_t bvdId = 0;
};

// Full, unescaped ANT frame, including delimiters and checksum. Only call in
// fresh State 4 for the current model/slot. Do not refresh absent fields.
inline bool decodeSensors(const uint8_t* b, unsigned size, Sensors& out)
{
  out = Sensors{};
  if (!b || size < 12 || size > 128 || b[0] != 0xc0 || b[size - 1] != 0xc0 ||
      b[1] != 0x14 || b[3] != 5 || b[4] != 9 || b[5] != 0x22)
    return false;
  uint8_t sum = 0;
  for (unsigned i = 1; i < size - 1; ++i) sum += b[i];
  if (sum != 0xff) return false;

  Sensors next;
  const unsigned end = size - 2;
  for (unsigned pos = 6; pos < end;) {
    const unsigned len = b[pos];  // Length includes the length byte.
    if (!len || len == 0xff) break;  // fixed-size payload padding
    if (end - pos < 2) return false;
    const uint8_t id = b[pos + 1];
    if (id == 0xff) break;
    if (len < 4 || len > end - pos) return false;
    const uint8_t instance = b[pos + 2];
    if (id == 0xfe) {
      // JP M0 13e64 and host 5d150. Already quality, not 100 - value.
      if (len != 4) return false;
      if (b[pos + 3] <= 100) next.quality = b[pos + 3];
    } else if (len == 5 && (id == 0 || id == 3)) {
      const uint16_t v = uint16_t(b[pos + 3]) | (uint16_t(b[pos + 4]) << 8);
      if (id == 0) {
        // 5d128 -> 146cc uses mV. Do not guess short/legacy voltage units.
        if (v >= 1000 && v <= 15000) next.rxMv = v;
      } else if ((instance & 0x80) && instance != 0xff && v >= 50 && v <= 9999) {
        // 1f014: high instance -> ID 4, raw x 10 mV. Calibration range
        // 2de70 = 500..99990 mV; display 3a58c divides by 1000.
        next.bvdCv = v;
        next.bvdId = instance;
      }
    }
    // In particular, 56 is not an RX confirmation or an RF command here.
    pos += len;
  }
  if (next.quality < 0 && !next.rxMv && !next.bvdCv) return false;
  out = next;
  return true;
}
} // namespace g11p_ant
