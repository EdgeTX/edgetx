#!/usr/bin/env bash
# Host-only: exercise the production G11P UF2 foreground loop; no hardware.
set -euo pipefail
ulimit -c 0
src=$(realpath "$(dirname "$0")/../bootloader/boot_uf2.cpp")
base=$(realpath -e "${TMPDIR:-/tmp}")
tmp=$(mktemp -d "$base/g11p-loop.XXXXXXXX")
cleanup() {
  [[ $tmp == "$base"/g11p-loop.???????? && $(realpath -e "$tmp") == "$tmp" ]] || return 1
  rm -f -- "${tmp:?}"/{test.cpp,loop.inc,test}
  rmdir -- "$tmp"
}
trap cleanup EXIT

# Replace only the board headers and hardware services with host doubles.
awk '/^#define FRAME_INTERVAL_MS/{p=1}p' "$src" > "$tmp/loop.inc"
cat > "$tmp/test.cpp" <<'CPP'
#include <cassert>
#include <cstdint>

enum BootloaderState { ST_START, ST_USB, ST_FLASHING, ST_FLASH_DONE, ST_FLASH_ERROR };
using event_t = int;
constexpr int KEY_EXIT = 1;
int EVT_KEY_LONG(int key) { return key; }
enum Test { Press, Unplug, HeldBeforeDone, Incomplete, EarlyError, LateError,
            RaceAtStop, LastFrameAtStop, RetrySession, IdleExit, IdleExitRace };
struct Reset {}; struct End {};
Test test;
int frame, pct, sessions, stops, doneFrame, errFrame, deinit;
bool cable, live, failed, button, sawProgress;
void storageInit() {} void disk_initialize(int) {} void blExit() {} void lcdRefresh() {}
void storageDeInit() { assert(!live); ++deinit; }
void NVIC_SystemReset() { assert(!failed); throw Reset{}; }
bool pwrPressed() { return button; } bool pwrOffPressed() { return false; }
void boardOff() { assert(false); }
unsigned timersGetMsTick() { static unsigned tick; return tick += 20; }
bool usbPlugged() { return cable; }
void uf2_msc_begin_session() { assert(!live); ++sessions; failed = false; pct = -1; }
bool uf2_msc_write_failed() { return failed; }
int uf2_fat_take_progress() { int value = pct; if (pct == 100) pct = -1; return value; }
void usbStart() { assert(!live); live = true; }
void usbStop() {
  assert(live); ++stops;
  if (test == RaceAtStop) failed = true; // final callback races Power release
  if (test == LastFrameAtStop) pct = 100;
  if (test == IdleExitRace) pct = 0; // first page accepted during EXIT

  live = false;
}
event_t getEvent() {
  return (test == Incomplete && frame == 6) || (test >= IdleExit && frame == 2)
             ? EVT_KEY_LONG(KEY_EXIT) : 0;
}
void keysPollingCycle() {
  ++frame;
  if (test >= IdleExit) {
    if (frame == 4) cable = false;
    if (frame == 6) throw End{};
    return;
  }
  if (frame == 2) pct = 37;
  if (frame == 3) {
    if (test != Incomplete && test != LastFrameAtStop && test != RetrySession) pct = 100;
    if (test == HeldBeforeDone) button = true;
    if (test == EarlyError) failed = true;
  }
  if (frame == 4) {
    if (test == Unplug || test == LastFrameAtStop || test == RetrySession) cable = false;
    if (test == LateError) failed = true;
    if (test == HeldBeforeDone) button = false;
  }
  if (frame == 5 && test == RetrySession) cable = true;
  if (frame == 6 && test == RetrySession) pct = 100;
  const int pressFrame = test == RetrySession ? 7 : 6;
  if (frame == pressFrame) button = true;
  if (frame == pressFrame + 1) button = false;
  if (frame == 9 && test != Incomplete) cable = false;
  if (frame == 11) throw End{};
}
void bootloaderDrawScreen(BootloaderState st, int progress) {
  if (st == ST_FLASHING && progress == 37) sawProgress = true;
  if (st == ST_FLASH_DONE) { assert(progress == 100); doneFrame = frame; }
  if (st == ST_FLASH_ERROR) errFrame = frame;
}
#include "loop.inc"
int main() {
#ifdef RADIO_G11P
  constexpr bool allowIdleExit = false;
  const Test cases[] = {Press, Unplug, HeldBeforeDone, Incomplete, EarlyError,
                        LateError, RaceAtStop, LastFrameAtStop, RetrySession, IdleExit};
#else
  constexpr bool allowIdleExit = true;
  const Test cases[] = {Unplug, Incomplete, LastFrameAtStop, IdleExit, IdleExitRace};
#endif
  for (auto scenario : cases) {
    test = scenario;
    suspendI2CTasks = false;
    cable = true; button = failed = live = sawProgress = false;
    pct = -1; frame = sessions = stops = doneFrame = errFrame = deinit = 0;
    bool reset = false;
    try { bootloaderUF2(); assert(false); }
    catch (Reset&) { reset = true; } catch (End&) {}
    assert(suspendI2CTasks == live);
    if (test >= IdleExit) {
      assert(reset == (allowIdleExit && test == IdleExit));
      assert(errFrame == (test == IdleExitRace ? 2 : 0));
      assert(sessions == 1 && stops == 1 && deinit == int(reset));
      continue;
    }
    assert(sawProgress && sessions == (test == RetrySession ? 2 : 1));
    const bool success = test == Press || test == Unplug || test == HeldBeforeDone ||
                         test == LastFrameAtStop || test == RetrySession;
    assert(reset == success && deinit == int(success));
    assert(stops == (test == Incomplete ? 0 : sessions));
    if (test == EarlyError || test == LateError || test == RaceAtStop)
      assert(errFrame == (test == EarlyError ? 3 : test == LateError ? 4 : 7));
    else assert(!errFrame);
    if (test == LastFrameAtStop || test == Incomplete || test == EarlyError) assert(!doneFrame);
    else assert(doneFrame == (test == RetrySession ? 6 : 3));
    if (success) assert(frame == (test == Unplug || test == LastFrameAtStop ? 4 :
                                  test == RetrySession ? 8 : 7));
  }
}
CPP
for board in RADIO_G11P RADIO_ST16; do
  c++ -std=c++17 -Wall -Wextra -Werror "-D$board" "$tmp/test.cpp" -o "$tmp/test"
  "$tmp/test"
done
printf 'PASS: progress, fresh Power, disconnect/reconnect, incomplete, early/late errors and final callback races\n'
