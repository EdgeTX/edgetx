#!/usr/bin/env bash
# Host regression for the G11P boot ADC reader. No device or firmware input.
set -euo pipefail
ulimit -c 0
src=$(realpath "$(dirname "$0")/../targets/st16/g11p_key_driver.cpp")
base=$(realpath -e "${TMPDIR:-/tmp}")
tmp=$(mktemp -d "$base/g11p-adc.XXXXXXXX")
cleanup() {
  [[ $tmp == "$base"/g11p-adc.???????? && $(realpath -e "$tmp") == "$tmp" ]] || return 1
  rm -f -- "${tmp:?}"/{test.cpp,test}
  rmdir -- "$tmp"
}
trap cleanup EXIT

# Compile the actual mode assignment and rank reader against a mock ADC.
{
  cat <<'CPP'
#include <cassert>
#include <cstdint>
#include <cstdlib>
// One unread data register, one EOC flag. A simulated USB interrupt delays
// the reader until both ranks would have completed without AUTOWAIT.
#define ADC_MAIN 0
#define LL_ADC_LP_AUTOWAIT 1
struct { int LowPowerMode; } adcInit;
static void configure() {
CPP
  awk '/^static void _adcInit\(/,/^}/ { if (/adcInit\.LowPowerMode[[:space:]]*=/) print }' "$src"
  cat <<'CPP'
}
static int missing, starts, reads, polls, rank;
static bool ready;
static void LL_ADC_ClearFlag_EOC(int) { ready = false; }
static void LL_ADC_REG_StartConversion(int) {
  ++starts; rank = 1; ready = missing != 1;
  if (!adcInit.LowPowerMode && ready && missing != 2) rank = 2;
}
static bool LL_ADC_IsActiveFlag_EOC(int) {
  assert(++polls <= 110000); // deterministic failure, not a hung host test
  return ready;
}
static uint16_t LL_ADC_REG_ReadConversionData12(int) {
  assert(ready); ++reads;
  auto value = rank == 1 ? 2048 : 2712;
  ready = rank == 1 && missing != 2;
  ++rank;
  return value;
}
CPP
  awk '/^static bool readKeyRank\(/,/^}/; /^static void _adcReadKeys\(/,/^}/' "$src"
  cat <<'CPP'
int main(int argc, char **argv) {
  assert(argc == 2);
  configure(); missing = std::atoi(argv[1]);
  uint16_t a = 0, b = 0;
  _adcReadKeys(a, b);
  if (missing) {
    assert(a == 4095 && b == 4095 && reads == missing - 1);
    int prevPolls = polls;
    ready = true; missing = 0; // a stale completion must not synthesize a key
    _adcReadKeys(a, b);
    assert(a == 4095 && b == 4095 && starts == 1 && polls == prevPolls);
  } else {
    assert(a == 2048 && b == 2712 && reads == 2);
    _adcReadKeys(a, b);
    assert(a == 2048 && b == 2712 && reads == 4 && starts == 2);
  }
}
CPP
} > "$tmp/test.cpp"
c++ -std=c++17 -Wall -Wextra -Werror "$tmp/test.cpp" -o "$tmp/test"
for missing in 0 1 2; do "$tmp/test" "$missing"; done
printf 'PASS: interrupted two-rank scan; missing first/second result; no stale keys\n'
