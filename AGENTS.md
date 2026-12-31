# EdgeTX contributor guide

This guide covers EdgeTX firmware, Companion and simulator work. Read the relevant directory instructions and the current branch before editing. This document grants no permission to publish, change radio settings or flash a device.

## Keep project knowledge current

Whenever you discover or correct a core concept, organizational convention, implementation method, invariant, or repeatable troubleshooting or verification procedure, update the relevant AGENTS.md during the same task. Include findings made while debugging, reviewing a PR or interpreting a hardware result.

1. Verify the finding against current source, a test, or a reproducible observation. Use model output and historical discussions as leads. Check whether the proposed change actually merged and still applies.
2. Put a project-wide rule here. Put subsystem detail in the nearest applicable AGENTS.md and link it here when the location would be hard to find. Keep host names, device identifiers and recovery settings in local instructions outside the upstream repository.
3. State what to do, why it matters, how to verify it and when it applies. Cite a path and symbol, test, commit or PR. Label branch-specific behavior. Correct or remove superseded advice in place.
4. Before finishing, ask whether another contributor would have to rediscover anything learned in this task. Add missing guidance, check its references, and mention the update in the handoff. If nothing new was learned, leave the file alone.

Use one short entry per durable finding. Link longer design notes, measurements and runbooks. Keep temporary errors, open hypotheses, personal data, secrets and private discussions out. Keep unrelated guide edits local or in a separate documentation change. If writes are unavailable, supply a proposed entry and identify the destination.

**Example entry**

> **Unexpected mixer period.** Read the module requests before attributing a timing change to UI work. In radio/src/mixer_scheduler.cpp, `getMixerSchedulerPeriod()` checks the internal request before the external request, then the applicable USB joystick and default periods. Verify the active configuration and measured intervals on the same model before and after the change.

## Start with scope and evidence

- Record the repository, branch, base SHA, working tree status and submodule revisions. Preserve unrelated edits. Check local instructions in each affected tree.
- State the user-visible outcome, board capabilities, affected build profiles and smallest acceptance test. Reproduce defects on the intended base whenever possible.
- Follow a working example across configuration, implementation, callers, persistence and tests. Use `git log -S` or -G and `git blame` to find the originating change. Follow linked PRs for rejected approaches and constraints.
- Keep each upstream PR focused on one reviewable change. Separate a dependency migration from performance recovery, storage changes, optional diagnostics and local automation.

## Apply lessons from other projects

Look for projects that face the same failure, even when they share no code with EdgeTX. Search for the constraint, such as recovering after a dropped byte, alongside the feature name.

- Trace the idea to source or a test at a specific revision. Use reviews to understand tradeoffs. Verify what shipped separately against the relevant release tag.
- Identify the assumption that makes the approach work. Check who owns the data, when it can change, and what happens if a deadline is missed. A flight controller and a handset can use the same protocol yet require different responses to lost data.
- Turn the idea into an EdgeTX test that would expose a wrong assumption. In the review, distinguish the external example, current EdgeTX behavior and proposed change. Cite the local path and test before treating the behavior as established.
- When a prototype benefits several callers, compare it with an improvement to the shared implementation. Prefer the shared path when it preserves the contract and meets the timing and memory budgets. Document the measured constraint behind any exception.

## Find the owner of a change

Paths below are relative to the EdgeTX checkout. Use the definitions in the checked-out revision, especially across release and experimental branches.

| Area | Start here | Trace next |
|---|---|---|
| Target selection | radio/src/CMakeLists.txt | PCB and PCBREV, target CMake definitions, FLAVOUR, CPU, GUI_DIR and board sources |
| Board resources | radio/src/boards/hw_defs/ and radio/src/targets/ | Board wiring, driver selection, generated definitions and enabled build options |
| Serial and GNSS | radio/src/serial.cpp, radio/src/gps.cpp | radio/src/gps_nmea.cpp, radio/src/gps_ubx.cpp, port configuration, display, telemetry and Lua |
| Scheduling | radio/src/tasks.cpp, radio/src/mixer_scheduler.cpp | radio/src/mixer.cpp, radio/src/pulses/ and module feedback |
| Protocols | radio/src/pulses/ and radio/src/telemetry/ | Frame validation, synchronization, sensor identity, units and consumers |
| Model and radio settings | radio/src/datastructs.h, radio/src/storage/sdcard_yaml.cpp | radio/src/storage/yaml/, Companion storage and round-trip tests |
| Color display | radio/src/gui/colorlcd/ | LvglWrapper.cpp, lcd.cpp, libui/, board LCD driver and simulator flush |
| Script interfaces | radio/src/lua/ | Registration, feature guards, widget callbacks, telemetry queues and SD-card scripts |
| Desktop and web | companion/src/firmwares/boardjson.cpp, companion/src/storage/yaml.cpp, fw.json | Hardware capability data, generated radio lists and simulator configurations |
| Build and test | docs/building/, Justfile, radio/src/tests/ | tools/commit-tests.sh, .github/workflows/build_fw.yml and codegen_drift.yml |
| Boot and recovery | radio/src/bootloader/CMakeLists.txt, target boot sources | Linker layout, image format, physical recovery and return to application |

## Hardware and feature boundaries

- Inventory eligible targets from the board and port definitions. Check direction, pins, power or enable signals, supported baud rates, DMA, available RAM and flash. Keep wiring quirks in target definitions. Share behavior through capability checks.
- Keep receiver model and protocol independent of handset identity. Verify a working resource is actually exposed by the build. A header can exist while the AUX port is disabled. A defined baud rate alone does not complete a GPS integration. See [V12 AUX](https://github.com/EdgeTX/edgetx/pull/7761) and [GX15 GPS](https://github.com/EdgeTX/edgetx/pull/7747).
- Trace supported settings through firmware, Companion, saved data and readback. Prefer capabilities derived from firmware and its selected options over a second family table. See [Companion capabilities](https://github.com/EdgeTX/edgetx/pull/7881).
- For GPS work, use shared GNSS data and settings APIs where present. Test onboard and compatible AUX receivers, satellite data, Lua, configuration readback and persistence. Check each consumer for a narrower board guard.
- Keep essential timing, transactions and recovery in firmware. Put optional diagnostics and visualizations in standalone Lua tools when a small API suffices. Keep nonessential firmware diagnostics disabled by default. Register APIs only where supported. Tools should explain missing capabilities. Coordinate distributable scripts with EdgeTX/edgetx-sdcard.

## Timing, telemetry and persistence

- Record internal and external module requests, RF packet rate, receiver state, USB mode and actual mixer period. A 150 Hz request corresponds to about 6,667 microseconds. Do not infer the reason from a script or screen alone. Never silently force a rate to improve a comparison.
- Compare matched windows with and without the workload. Report sample count, interval range, jitter or late intervals, and mixer execution time separately. Equal averages can hide outliers.
- Check framing, scaling, signedness, precision, sensor identity and units at both ends. Keep GPS and barometric altitude distinct. See [CRSF altitude](https://github.com/EdgeTX/edgetx/pull/6995) and [Ghost heading](https://github.com/EdgeTX/edgetx/pull/7883).
- For shared telemetry queues, enumerate every producer and consumer, including interrupt and task contexts. Verify locking, lifetime, overflow and reset behavior on every path. See [Lua telemetry review](https://github.com/EdgeTX/edgetx/pull/7773).
- For new persisted fields test old data, defaults, reset, sparse entries, save, reload, power cycle and Companion round trips. Exercise absent and malformed fields. See [script data persistence](https://github.com/EdgeTX/edgetx/pull/7562).
- Test parser recovery with a valid frame, malformed or truncated input, then another valid frame. Split the stream across reads. Check that rejected data cannot update a sensor and the next valid frame reaches its consumer exactly once. Compare [ExpressLRS telemetry tests](https://github.com/ExpressLRS/ExpressLRS/blob/4d7e86cbf0b5f872937e81d8bad69171263b1b16/src/test/test_telemetry/test_telemetry.cpp) with `Crossfire.frameParser_badFrames` in `radio/src/tests/crossfire.cpp`. The EdgeTX test needs `CROSSFIRE` and `HARDWARE_EXTERNAL_MODULE` and returns early if driver initialization fails. Verify the assertions ran.
- For telemetry consumers, test never received, valid zero, aging, expired and recovered readings. In `radio/src/telemetry/telemetry_sensors.h`, an old sample can still satisfy `isAvailable()`. Check `isOld()` and `isFresh()` separately and trace the result through `radio/src/lua/api_general.cpp`. Decide whether each consumer should display a last-known value, flag it stale or stop using it. Test loss of one sensor while other telemetry continues.

## Display and performance

- For LVGL migrations, update the existing `radio/src/gui/colorlcd/lv_conf.h`. Use current APIs at call sites, resolve deprecation warnings and keep necessary adapters in `LvglWrapper.h`. Avoid shadowing the library's `lvgl.h` or masking API renames with macros. [Maintainer review](https://github.com/EdgeTX/edgetx/pull/8367#issuecomment-8201924691)
- LVGL 9 can render a queued label after its event callback returns. In `libui/file_browser.cpp`, keep the filename offset intact and use a separate descriptor for the icon. Size date and time labels from font line height and recheck outline padding when changing renderer versions.
- For color display changes, check the live clock, focused model name and Storage list on affected resolutions. Use a live widget or theme editor for the clock. A theme thumbnail can contain a static image. [Regression examples](https://github.com/EdgeTX/edgetx/pull/8367#issuecomment-8203006924)
- Establish the checked-out LVGL revision from .gitmodules and `git submodule status`. Inspect the application and loader link maps separately.
- Trace invalidation, object traversal, draw submission, blending, buffer ownership, flush completion and display transfer separately. Check rotation, clipping, partial flushes, final-buffer swap and simulator shutdown with a pending flush.
- Verify pixel format, alpha rounding, stride, odd widths, allocation lifetime and buffer ownership. Keep reference screenshots intact when diagnosing a regression. Test transparent overlaps and repeated screen creation and destruction.
- On cached targets document CPU and DMA ownership and cache maintenance before enabling hardware acceleration. Profile layout and redraws before adding caches. See [H7 cache history](https://github.com/EdgeTX/edgetx/pull/6310) and [busy list layout](https://github.com/EdgeTX/edgetx/pull/4861).
- Separate flash storage, startup decompression, runtime glyph rendering and dynamic memory. Preserve the existing LZ4 baseline for comparisons. Check CN, TW and JP on constrained F429 targets even if English links.
- Match compiler, optimization level, fonts, scene, board, resolution, model and timing. Separate warm-up and pixel verification from timed samples. Report medians, tail latency and repeatability. Headless F4 tests exclude physical display transfer. Emulator instruction counts and hardware elapsed time measure different things.

## Build, generation and validation

Initialize submodules in a clean checkout before building. Inspect local submodule changes before updating an existing checkout. Use the host setup in docs/building/ and the workflow for the branch. Example from the repository root for a TX15 release build with Lua and a separate native simulator build on Linux:

~~~sh
git submodule update --init --recursive
cmake -S . -B build/tx15 -G Ninja -DPCB=TX15 -DLUA=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/tx15 --target firmware
cmake -S . -B build/sim-tx15 -G Ninja -DEdgeTX_SUPERBUILD=OFF \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchain/native.cmake" -DNATIVE_BUILD=ON \
  -DDISABLE_COMPANION=ON -DPCB=TX15 -DLUA=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build/sim-tx15 --target simu gtests-radio
(cd build/sim-tx15 && ./gtests-radio)
~~~

These commands build and test locally. Follow the target-specific installation instructions before deploying firmware.

- Keep separate build directories for different targets, revisions, languages and diagnostic profiles. Reconfigure a warm tree after source changes. Verify the embedded revision, CMake cache and linker map. A previous BIN can survive a failed build.
- Use the Justfile as the index of generators. Run the applicable recipe and inspect generated diffs. Use `just gen-yaml` for YAML parsers, `just gen-fonts` for fonts, `just gen-radios` for the web radio list, `just gen-simstr` for simulator strings and `just gen-icons` for icons. Avoid unrelated generated churn.
- Run `just check` for radio macros, hardware definitions and icons. Run `python3 tools/check_includes.py` for include policy. Check `git diff --check` and the staged diff. Use targeted tests first, then the relevant suite and CI matrix.
- Build the affected targets and a representative configuration without the feature. Verify disabled and enabled configurations. Measure flash and static SRAM deltas for optional firmware features. Report actual linked sizes and overflow amounts separately. Identify the missing capability or build blocker for exclusions.
- Test on available hardware and list any untested configurations. Distinguish compilation, simulator checks and hardware tests. A green CI run covers only the configurations it actually built.

## Hardware validation and handoff

- Check battery voltage independently of USB connection status during extended hardware tests. Confirm stable power before attributing a reset to a code change.
- Match the board identity as well as the USB serial number. Multiple targets can report the same serial number.
- When a capture shows horizontal bands, check for framebuffer swaps during readback. Compare with the physical display or a synchronized capture before diagnosing a rendering regression.
- Confirm the exact target, image format, source revision, power supply and recovery procedure before a hardware update. Preserve the installed bootloader on routine updates. Never assume two radios use the same update protocol.
- Confirm a successful boot with a version check and an exercise of the changed feature. Verify saved settings after an ordinary reboot. Copying a file alone proves only transfer.
- Report the commit, build profiles, hardware tested, checks run, unresolved failures and any new project guidance. Keep local experiments, device identifiers and raw captures out of the source diff.
