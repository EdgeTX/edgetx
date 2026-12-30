#!/bin/bash
# Host tests of AX12/AT32 code that runs without the device (frames of the bootloader,
# flash write bound, delays, UART driver, USB joystick, sound of the app): build
# with the host compiler and run. The flash bounds come from
# targets/ax12/CMakeLists.txt, so the test checks the values the build uses. The
# test of the USB joystick needs the submodule with the driver library.
#
# usage: radio/src/targets/ax12/tests/run.sh [build dir]
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/../../.." && pwd)   # radio/src
if [ $# -ge 1 ]; then
  mkdir -p "$1"
  B=$(cd "$1" && pwd)
else
  B=$(mktemp -d)
  trap 'rm -rf "$B"' EXIT
fi
CXX=${CXX:-c++}

value() {
  sed -n "s/^set($1 \(0x[0-9A-Fa-f]*\))$/\1/p" "$SRC/targets/ax12/CMakeLists.txt"
}
MIN=$(value AX12_FLASH_WRITE_MIN)
END=$(value AX12_FLASH_WRITE_END)
[ -n "$MIN" ] && [ -n "$END" ] || { echo "flash bounds not found in CMakeLists.txt" >&2; exit 1; }

# -Wno-int-to-pointer-cast: the driver casts 32-bit flash addresses to
# pointers (fine on the MCU); the 64-bit host never runs those paths
$CXX -std=c++17 -Wall -Wextra -Werror -Wno-int-to-pointer-cast \
  -I"$HERE/stub" -I"$SRC" -I"$SRC/targets/common/arm/at32" \
  -DFLASH_WRITE_MIN="${MIN}u" -DFLASH_WRITE_END="${END}u" \
  "$HERE/flash_writable_test.cpp" -o "$B/flash_writable_test"
"$B/flash_writable_test"

$CXX -std=c++17 -Wall -Wextra -Werror -I"$HERE/stub" -I"$SRC" \
  -I"$SRC/targets/common/arm/at32" \
  "$HERE/delays_test.cpp" -o "$B/delays_test"
"$B/delays_test"

# -fpermissive: the driver casts pointers to 32 bits (fine on the MCU); -w:
# no warnings about it
$CXX -std=c++17 -fpermissive -w \
  -I"$HERE/stub" -I"$SRC" -I"$SRC/targets/common/arm/at32" \
  "$HERE/usart_test.cpp" "$SRC/targets/common/arm/at32/at32_usart_driver.cpp" \
  -o "$B/usart_test"
"$B/usart_test"

# usb_joystick.cpp comes through stdin, because a file finds the edgetx.h beside
# it before the one of the stubs
LIB=$SRC/thirdparty/AT32F403A_407_Firmware_Library
sed -n '/^PACK(struct USBJoystickChData {/,/^});/p' \
  "$SRC/datastructs_private.h" > "$B/usb_joystick_channel.h"
echo '#define USB_NAME "Test"' > "$B/usb_descriptor.h"
printf '#define VERSION_MAJOR 12\n#define VERSION_MINOR 3\n' > "$B/stamp.h"
joystick() { # joystick <source> <object> [options...]
  local source=$1 object=$2
  shift 2
  (cd "$B" && $CXX -std=c++17 -DUSBJ_EX -DRT_USB_JOYSTICK \
    -DUSB_MODULE_ENABLED -I"$HERE/stub" -I"$B" -I"$SRC" \
    -I"$SRC/targets/common/arm/at32" -I"$LIB/libraries/drivers/inc" \
    -I"$LIB/middlewares/usbd_drivers/inc" -fsanitize=address,undefined \
    -fno-sanitize-recover=all -w "$@" -x c++ -c - -o "$object" < "$source")
}
joystick "$HERE/usb_joystick_test.cpp" "$B/joystick_test.o"
joystick "$SRC/usb_joystick.cpp" "$B/joystick.o"
joystick "$SRC/targets/common/arm/at32/usb_joystick_driver.cpp" "$B/joystick_driver.o"
joystick "$LIB/middlewares/usbd_drivers/src/usbd_sdr.c" "$B/usbd_sdr.o" -fpermissive
$CXX -fsanitize=address,undefined "$B/joystick_test.o" "$B/joystick.o" \
  "$B/joystick_driver.o" "$B/usbd_sdr.o" -o "$B/usb_joystick_test"
"$B/usb_joystick_test"

# -O2: the volume part feeds about 200 MB through the matcher
$CXX -std=c++17 -O2 -Wall -Wextra -Werror -I"$SRC" \
  "$HERE/boot_frames_test.cpp" -o "$B/boot_frames_test"
"$B/boot_frames_test"

$CXX -std=c++17 -Wall -Wextra -Werror -I"$HERE/stub" -I"$SRC" \
  "$HERE/audio_test.cpp" "$SRC/targets/simu/simuaudio_android.cpp" -o "$B/audio_test"
"$B/audio_test"
