# Radio-side GPS receiver diagnostics

Enable `GPS_RECEIVER_DIAGNOSTICS=ON` to build the optional UBX diagnostics and
receiver settings. Standard GPS position telemetry is available according to
the target's regular GPS configuration. Disabling this option omits the
NAV-SAT snapshots, settings state machine, and their Lua bindings.

Install the optional EdgeTX GPS Lua tool from the companion
[EdgeTX SD card repository](https://github.com/EdgeTX/edgetx-sdcard/pull/327). The firmware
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
preference. Readback and restore status are exposed through Lua.

## Radio capabilities

Diagnostics require Lua and an enabled AUX_SERIAL or AUX2_SERIAL port. The
onboard receivers also use these ports. Profile persistence additionally needs a mounted SD card. AUX-only targets use the same GPS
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
| TX15 | 8,464 bytes | 4,856 bytes |
| GX15 | 8,480 bytes | 4,864 bytes |
| TX16S Mk3 | 8,464 bytes | 4,864 bytes |

Use Release firmware with Lua enabled and compare the same board and port
configuration with the option OFF and ON. Check the three API names in
firmware.bin as well as the linked sizes. T22 has no eligible port and
BOXER with Bluetooth enabled reserves its port. Both omit the APIs even
when requested. X9D and X9D+ need CLI disabled for these builds to fit.
