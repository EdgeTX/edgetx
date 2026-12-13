#!/usr/bin/env bash
# Host-only regression: real GhostFAT writer, synthetic UF2 sectors and NOR.
# For a worktree without submodules, point THIRDPARTY_DIR at radio/src/thirdparty.
set -euo pipefail
ulimit -c 0
src=$(realpath "$(dirname "$0")/..")
thirdparty=${THIRDPARTY_DIR:-"$src/thirdparty"}
base=$(realpath -e "${TMPDIR:-/tmp}")
tmp=$(mktemp -d "$base/g11p-writer.XXXXXXXX")
cleanup() {
  [[ $tmp == "$base"/g11p-writer.???????? && $(realpath -e "$tmp") == "$tmp" ]] || return 1
  rm -f -- "${tmp:?}"/{board.h,stamp.h,debug.h,test.cpp,test}
  rmdir -- "$tmp"
}
trap cleanup EXIT

cat > "$tmp/board.h" <<'EOF'
#define BOOTLOADER_ADDRESS 0x08000000u
#define BOOTLOADER_SIZE 65536u
#define FIRMWARE_ADDRESS 0x90000000u
#ifdef RADIO_G11P
#define FLAVOUR "g11p"
#else
#define FLAVOUR "st16"
#endif
void writeUF2RebootBlock(void*);
void writeUF2FirmwareVersion(void*);
EOF
printf '#define VERSION "test"\n#define DATE "test"\n' > "$tmp/stamp.h"
printf '#define TRACE_DEBUG(...)\n' > "$tmp/debug.h"
cat > "$tmp/test.cpp" <<'CPP'
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include "board.h"
#include "drivers/uf2_ghostfat.h"
#include "hal/flash_driver.h"
#include "io/uf2.h"
#include "uf2/uf2.h"

using Bytes = std::vector<uint8_t>;
constexpr unsigned page = 256, sector = 65536;
constexpr unsigned reboot = BOOTLOADER_SIZE / page, firstApp = reboot + 1;
static_assert(sizeof(UF2_Block) == 512);
static Bytes qspi(8 * 1024 * 1024, 0x55), boot(2 * sector, 0x77);
static unsigned erases, programs, reads;
static int eraseError, programError, readError;

static int erase(uint32_t addr) {
  auto off = addr - FIRMWARE_ADDRESS;
  assert(off % sector == 0 && off <= qspi.size() - sector);
  if (eraseError) return eraseError;
  ++erases;
  std::fill_n(qspi.begin() + off, sector, 0xff);
  return 0;
}

static int program(uint32_t addr, void* data, uint32_t len) {
  auto off = addr - FIRMWARE_ADDRESS;
  assert(off % page == 0 && len == page && off <= qspi.size() - len);
  if (programError) return programError;
  ++programs;
  for (unsigned i = 0; i < len; ++i) qspi[off + i] &= static_cast<uint8_t*>(data)[i];
  return 0;
}

static int readBoot(uint32_t addr, void* data, uint32_t len) {
  auto off = addr - BOOTLOADER_ADDRESS;
  assert(len <= page && off <= BOOTLOADER_SIZE - len);
  ++reads;
  if (readError) return readError;
  memcpy(data, boot.data() + off, len);
  return 0;
}

bool isUF2Block(const void* p, uint32_t len) {
  auto b = static_cast<const UF2_Block*>(p);
  return len == 512 && b->magicStart0 == UF2_MAGIC_START0 &&
         b->magicStart1 == UF2_MAGIC_START1 && b->magicEnd == UF2_MAGIC_END;
}

// Model an app-only transfer: ignored boot pages, a NOFLASH reboot record,
// then live pages padded like elf2uf2. Only the original bytes are the oracle.
static std::vector<UF2_Block> makeImage(const Bytes& bin) {
  std::vector<UF2_Block> frames(firstApp + (bin.size() + page - 1) / page);
  for (unsigned i = 0; i < frames.size(); ++i) {
    auto& b = frames[i];
    b.magicStart0 = UF2_MAGIC_START0;
    b.magicStart1 = UF2_MAGIC_START1;
    b.magicEnd = UF2_MAGIC_END;
    b.blockNo = i;
    b.numBlocks = frames.size();
    b.flags = UF2_FLAG_EXTENSION_TAGS;
    b.payloadSize = page;
    if (i < firstApp) {
      b.flags |= UF2_FLAG_NOFLASH;
      b.targetAddr = BOOTLOADER_ADDRESS + i * page;
      if (i == reboot) {
        b.targetAddr = 0x20000000;
        b.payloadSize = 4;
        memcpy(b.data, "BDFU", 4);
      }
    } else {
      const size_t off = (i - firstApp) * page;
      b.targetAddr = FIRMWARE_ADDRESS + off;
      memset(b.data, 0xff, page);
      memcpy(b.data, bin.data() + off, std::min<size_t>(page, bin.size() - off));
    }
    const uint32_t tag = (UF2_DEVICE_TAG << 8) | 8;
    memcpy(b.data + b.payloadSize, &tag, sizeof(tag));
    memcpy(b.data + b.payloadSize + sizeof(tag), FLAVOUR, 4);
  }
  return frames;
}

static int send(UF2_Block& b) {
  return uf2_fat_write_block(12345, reinterpret_cast<uint8_t*>(&b));
}

static void noWrite(UF2_Block b, int result) {
  const auto e = erases, p = programs;
  assert(send(b) == result);
  assert(erases == e && programs == p);
}

int main() {
  etx_flash_driver_t ext{}, internal{};
  ext.get_sector = [](uint32_t a) { return (a - FIRMWARE_ADDRESS) / sector; };
  ext.get_sector_size = [](uint32_t) { return sector; };
  ext.program = program;
  ext.erase_sector = erase;
  internal.get_sector = [](uint32_t) { return 0u; };
  internal.get_sector_size = [](uint32_t) { return 2 * sector; };
  internal.read = readBoot; // any attempt to erase or program boot must fail the test
  flashRegisterDriver(FIRMWARE_ADDRESS, qspi.size(), &ext);
  flashRegisterDriver(BOOTLOADER_ADDRESS, BOOTLOADER_SIZE, &internal);

#ifndef RADIO_G11P
  // The shared writer must not turn a final-sector retry into an MSC error,
  // regardless of whether the foreground has already consumed completion.
  auto last = makeImage(Bytes(page, 0x5a)).back();
  last.numBlocks = 1;
  last.blockNo = 0;
  uf2_fat_reset_state();
  assert(send(last) == 512 && erases == 1 && programs == 1);
  noWrite(last, 512);
  assert(uf2_fat_take_progress() == 100);
  noWrite(last, 512);
  assert(uf2_fat_take_progress() == -1);
  ++last.numBlocks;
  noWrite(last, -1); // a changed transfer total is still an error
  puts("PASS: ST16 final-sector retries before/after DONE; no extra erase or program");
#else
  // Cross the 8192-ID boundary and finish partway through a new sector.
  Bytes bin(32 * sector + 37);
  std::mt19937 random(42);
  for (auto& byte : bin) byte = random();
  const auto original = makeImage(bin);
  const auto count = original.size();

  auto probe = original[reboot - 1];
  probe.flags &= ~UF2_FLAG_NOFLASH;
  noWrite(probe, -1); // different bootloader
  memset(probe.data, 0x77, page);
  readError = -1;
  noWrite(probe, -1);
  assert(uf2_fat_take_progress() == -1);
  readError = 0;
  noWrite(probe, 512);
  assert(reads == 3);
  uf2_fat_reset_state();
  probe.targetAddr += page; // registered boot partition ends mid-erase-sector
  noWrite(probe, -1);
  assert(reads == 3);

  probe = original[firstApp + 7]; // first accepted page need not start a sector
  eraseError = 1;
  noWrite(probe, -1);
  eraseError = 0;
  programError = 2;
  assert(send(probe) == -1 && erases == 1 && !programs);
  assert(uf2_fat_take_progress() == -1);
  programError = 0;
  assert(send(probe) == 512 && erases == 1 && programs == 1);

  for (int order = 0; order < 3; ++order) {
    auto frames = original;
    if (order) std::shuffle(frames.begin(), frames.end(), std::mt19937(16));
    if (order == 2) { // block IDs need not track page addresses
      for (size_t i = 0; i < count; ++i) frames[i].blockNo = i;
    }
    uf2_fat_reset_state();
    erases = programs = reads = 0;
    std::fill(qspi.begin(), qspi.end(), 0x55);
    assert(uf2_fat_take_progress() == -1);
    for (size_t i = 0; i < count; ++i) {
      assert(send(frames[i]) == 512);
      noWrite(frames[i], 512); // includes final duplicate BEFORE the 100% UI poll
      if (i == count / 2) noWrite(frames.front(), 512); // delayed retry
      assert(uf2_fat_take_progress() == int(100 * (i + 1) / count));
    }
    noWrite(frames.back(), 512); // AFTER UI consumed 100%; must not re-arm DONE
    noWrite(frames.front(), 512);
    noWrite(UF2_Block{}, 0); // ordinary FAT metadata
    assert(uf2_fat_take_progress() == -1 && reads == 0);
    assert(boot == Bytes(2 * sector, 0x77));
    assert(programs == count - firstApp && erases == (bin.size() + sector - 1) / sector);
    Bytes expected(qspi.size(), 0x55);
    std::fill_n(expected.begin(), erases * sector, 0xff);
    std::copy(bin.begin(), bin.end(), expected.begin());
    assert(qspi == expected); // includes final-page padding and untouched regions
    auto other = frames.back();
    other.data[0] ^= 1;
    noWrite(other, -1);
    printf("%s: %zu frames; 100%% once; %u programs, %u erases; %zu bytes + padding match\n",
           order == 0 ? "ordered" : order == 1 ? "shuffled" : "shuffled/renumbered",
           count, programs, erases, bin.size());
  }

  // Reject malformed *new* IDs before they can change flash or progress.
  for (int mutation = 0; mutation < 7; ++mutation) {
    uf2_fat_reset_state();
    auto b = original[firstApp];
    switch (mutation) {
      case 0: b.numBlocks = 0; break;
      case 1: b.numBlocks = UINT32_MAX; break;
      case 2: b.blockNo = b.numBlocks; break;
      case 3: b.payloadSize = 0; break;
      case 4: b.payloadSize = page + 1; break;
      case 5: ++b.targetAddr; break;
      case 6: b.targetAddr = FIRMWARE_ADDRESS + qspi.size(); break;
    }
    noWrite(b, -1);
    assert(uf2_fat_take_progress() == -1);
  }

  // A retry must match all 512 bytes, not just its ID or the payload.
  for (unsigned index : {0u, reboot, firstApp}) {
    for (int mutation = 0; mutation < 7; ++mutation) {
      uf2_fat_reset_state();
      auto b = original[index];
      assert(send(b) == 512);
      switch (mutation) {
        case 0: b.targetAddr ^= page; break;
        case 1: b.data[0] ^= 1; break;
        case 2: b.flags ^= UF2_FLAG_NOFLASH; break;
        case 3: --b.payloadSize; break;
        case 4: ++b.numBlocks; break;
        case 5: b.data[b.payloadSize + 4] ^= 1; break; // device tag
        case 6: b.data[sizeof(b.data) - 1] ^= 1; break; // transport padding
      }
      noWrite(b, -1);
    }
  }

  // An actually different image is admitted only after a new session.
  auto one = original[firstApp];
  one.numBlocks = 1;
  one.blockNo = 0;
  uf2_fat_reset_state();
  assert(send(one) == 512 && uf2_fat_take_progress() == 100);
  one.data[0] ^= 1;
  noWrite(one, -1);
  assert(uf2_fat_take_progress() == -1);
  uf2_fat_reset_state();
  const auto p = programs;
  assert(send(one) == 512 && programs == p + 1 && uf2_fat_take_progress() == 100);
  assert(qspi[0] == one.data[0]);
  puts("PASS: boot protection, flash failures, malformed frames, retries and fresh-session restart");
#endif
}
CPP
for board in RADIO_G11P RADIO_ST16; do
  c++ -std=c++17 -O2 "-D$board" -DSIMU -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -I"$tmp" -I"$src" -I"$thirdparty" "$tmp/test.cpp" "$src/drivers/uf2_ghostfat.cpp" \
    "$src/hal/flash_driver.cpp" -o "$tmp/test"
  "$tmp/test"
done
