# RadioMaster AX12

A [split radio](../../../../docs/development/rt-ui-split-maintenance.md): the RT
(sticks, switches, mixer, modules) runs on the AT32F403ARCT7, the UI is an app on the
Android system of the radio. Both are connected by a serial port.

| Folder | Content |
|---|---|
| `.` | board of the RT; `layout.ld` has the use of the flash and the RAM |
| `ui` | UI: board, serial port to the RT, installation of the RT firmware |
| `tests` | tests of single source files and of the app with a simulated processor on a PC, check of the linked RT firmware |

The drivers of the processor are in `targets/common/arm/at32`.

## RT firmware

From the root of the source tree, with all submodules. The library of the chip maker is
one that only this target needs, so git fetches it only with `--checkout`:

```shell
git submodule update --init --checkout radio/src/thirdparty/AT32F403A_407_Firmware_Library
cmake -S . -B build/ax12-rt -DCMAKE_BUILD_TYPE=Release -DPCB=AX12 -DSPLIT_ROLE=RT
cmake --build build/ax12-rt --target arm-none-eabi-configure
cmake --build build/ax12-rt/arm-none-eabi --target firmware --parallel
radio/src/targets/ax12/tests/check_image.py build/ax12-rt/arm-none-eabi
```

The result is `firmware.bin` in `build/ax12-rt/arm-none-eabi`. The bootloader and the
data pages of the original firmware stay on the processor.

## App

Build it from the same state of the sources, because RT and UI of different builds do
not work together:

```shell
OUT=build/ax12-app android/build.sh \
  -DRT_IMAGE="$PWD/build/ax12-rt/arm-none-eabi/firmware.bin"
```

The app carries the RT firmware and installs it. Without `-DRT_IMAGE` it can only use
one that is already there. For requirements, installation and
the way back to the original firmware see [android/README.md](../../../../android/README.md).

## USB joystick

A PC on the DSC connector sees the radio as a USB joystick, `1209:4F54`, as soon as the
cable is plugged in. The format is that of the active model: the classic one with 8 axes
(channels 1 to 8) and 24 buttons (channels 9 to 32), or the one from the settings of the
model. The PC gets new values only while the mixer runs. The connector has no other
function in EdgeTX.

## Tests on a PC

| Command | What it tests |
|---|---|
| `radio/src/targets/ax12/tests/run.sh` | protection of the flash, delays, UART, USB joystick, detection of an update by the original app, sound of the app |
| `radio/src/tests/rtif/run.sh rt` | the RT firmware as a program, also for this radio |
| `FLAVOR=ax12 tools/commit-tests.sh` | the unit tests of EdgeTX with the hardware of this radio |
| `radio/src/targets/ax12/tests/test_rt_image_header.py` | header of the image |
| `radio/src/targets/ax12/tests/test_rt_iap.py` | protocol of the bootloader |
| `radio/src/targets/ax12/tests/test_rt_serial_port.py` | serial port of the app; not as root |
| `radio/src/targets/ax12/tests/test_rt_update.py`, `test_calibration.py` | the whole UI; the head of `test_rt_update.py` lists the programs that they need |

`radio/src/targets/ax12/tests/boot_on_pty.py` simulates the processor for a UI on the
PC.

## Limits

- Modules: the internal one (CRSF), or a CRSF or multi-protocol module (MPM) in the
  external bay, not both at once.
- No trainer port, no serial port for other devices.
- The RT has no sound and no vibration. Without the app there are no alarms.
- [Radios with a separate RT](../../../../docs/split-radio/differences.md) lists what is
  different on all split radios.
