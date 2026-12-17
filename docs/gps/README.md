# Radio-side GPS receiver diagnostics

Enable `GPS_RECEIVER_DIAGNOSTICS=ON` to build the optional UBX diagnostics and
receiver settings. Standard GPS position telemetry is available according to
the target's regular GPS configuration. Disabling this option omits the
NAV-SAT snapshots, settings state machine, and their Lua bindings.

Install the optional EdgeTX GPS Lua tool from the companion
[EdgeTX SD card repository](https://github.com/EdgeTX/edgetx-sdcard). The firmware
exposes `getTxGPSSatellites()`, `getTxGPSConfig()`, and `setTxGPSConfig()` when
receiver diagnostics are compiled. Setting requests use UBX receiver RAM.
EdgeTX saves confirmed values in its SD profile and reapplies them at startup.
Fresh UBX NAV-PVT timestamps provide the measured update rate even before a
position fix. The settings API exposes the requested range of whole rates
from 1 to 10 Hz. UBX uses integer milliseconds, so the requested interval is
rounded to the nearest millisecond and verified against receiver readback
and observed cadence. The receiver model, enabled constellations, and UART
load determine which rates it can sustain.

A failed saved 230400-baud handshake falls back to 115200 and retains the saved
preference. Readback and restore status are exposed through Lua and
`gps config` on builds with CLI.

## Radio capabilities

The current build predicate uses the target's compiled onboard GPS or enabled
AUX UART. Profile persistence additionally needs a mounted SD card. AUX-only targets use the same GPS
driver with the GPS role selected on the connected physical UART. Satellites
require UBX NAV-SAT, and settings require UBX VALGET/VALSET on the receiver's
connected UART. The firmware reports readback only after a receiver reply.

When reviewing a target, trace RX and TX from the actual connector to its UART,
including board revision, conflicts with Bluetooth or serial gimbals, module
power and enable pins, and baud support. The current board JSON fields
`has_internal_gps`, `has_aux_serial`, and `has_aux2_serial` are the starting
inventory. The target CMake and driver definitions determine which ports a
specific firmware variant exposes. In particular an AUX connector used by
another module is only available for GPS when that assignment can be changed.

As more features share these ports, extend the radio definitions per port with
its default role, role conflicts, supported functions and baud limits, plus any
power or enable signal. Keep per-radio JSON and firmware capability declarations
in agreement before exposing the role in Hardware, Companion, or CloudBuild.
RIO additionally needs an Anchor-capable transport on a separate available UART.
A GPS-capable radio alone does not establish RIO transport support.

## Review build measurements

The following deltas compare otherwise identical feature-enabled and
feature-disabled firmware builds. Flash includes initialized data. Static RAM
is initialized data plus BSS and includes linker regions in external SDRAM.

| Target | Additional flash with option on | Additional static RAM with option on |
| --- | ---: | ---: |
| TX15 | 7,608 bytes | 4,792 bytes |
| GX15 | 7,592 bytes | 4,784 bytes |

The enabled firmware also built for TX16S Mk3, H17, X12S, and AUX-only X9E.
T22 built with the option requested and no diagnostic API because it has no
eligible radio-side UART configuration. The TX15 disabled build also omits
the three diagnostic Lua entry points and the NAV-SAT snapshot code.
