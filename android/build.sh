#!/usr/bin/env bash
# Build the app of the AX12, the UI of this split radio (SDL backend), without
# Gradle.
#
# Steps: SDL2 (NDK) -> EdgeTX native SDL target as libmain.so (NDK)
#        -> javac + d8 -> aapt2 -> zipalign + apksigner (debug key).
#
# Requirements: Android SDK with ndk, build-tools and platforms;android-34,
# SDL2 source tree (for its Android Java glue), JDK, cmake, ninja.
#
# Environment (defaults in brackets):
#   ANDROID_HOME [~/Android/Sdk]   SDL_DIR [~/Android/src/SDL2-2.30.12]
#   OUT [build-android]            BUILD_TYPE [Release]
#   ABI [arm64-v8a]                API [28]
#
# Use a new OUT when changing ABI or API.
#
# Usage: android/build.sh [--install] [-DOPTION=VALUE...]
# (run from the EdgeTX source root)
#
# The options go to CMake, which keeps them in the build directory. So they
# need an OUT of their own, for example
#   OUT=build-android-rt android/build.sh -DRT_IMAGE=<firmware.bin>
set -euo pipefail

INSTALL=
CMAKE_OPTIONS=()
for arg; do
  case "$arg" in
    --install) INSTALL=1 ;;
    -D?*=*) CMAKE_OPTIONS+=("$arg") ;;
    *) echo "unknown argument: $arg" >&2; exit 2 ;;
  esac
done
if [ ${#CMAKE_OPTIONS[@]} -gt 0 ] && [ -z "${OUT:-}" ]; then
  echo "CMake options need an OUT of their own" >&2
  exit 2
fi

SRC=$(cd "$(dirname "$0")/.." && pwd)
ANDROID_HOME=${ANDROID_HOME:-$HOME/Android/Sdk}
SDL_DIR=${SDL_DIR:-$HOME/Android/src/SDL2-2.30.12}
BUILD_TYPE=${BUILD_TYPE:-Release}
OUT=$(realpath -m "${OUT:-$SRC/build-android}")
ABI=${ABI:-arm64-v8a}
API=${API:-28}
TARGET_SDK=34

NATIVE=$OUT/native
APK_NAME=edgetx-AX12.apk

latest() { ls -1d "$1"/* 2>/dev/null | sort -V | tail -1; }
NDK=${ANDROID_NDK_HOME:-$(latest "$ANDROID_HOME/ndk")}
BT=$(latest "$ANDROID_HOME/build-tools")
ANDROID_JAR=$ANDROID_HOME/platforms/android-$TARGET_SDK/android.jar

for p in "$NDK/build/cmake/android.toolchain.cmake" "$BT/aapt2" "$ANDROID_JAR" \
         "$SDL_DIR/android-project/app/src/main/java/org/libsdl/app/SDLActivity.java"; do
  [ -e "$p" ] || { echo "missing: $p" >&2; exit 1; }
done

NDK_ARGS=(-G Ninja
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake"
  -DANDROID_ABI="$ABI" -DANDROID_PLATFORM="$API" -DANDROID_STL=c++_static
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE")

echo "== SDL2"
cmake -S "$SDL_DIR" -B "$OUT/sdl" "${NDK_ARGS[@]}" \
  -DCMAKE_INSTALL_PREFIX="$OUT/sdl-install" -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF >/dev/null
cmake --build "$OUT/sdl" --target install >/dev/null

echo "== EdgeTX libmain.so"
cmake -S "$SRC" -B "$NATIVE" "${NDK_ARGS[@]}" \
  -DEdgeTX_SUPERBUILD=0 -DNATIVE_BUILD=1 -DDISABLE_COMPANION=ON \
  -DFETCHCONTENT_BASE_DIR="$OUT/_deps" \
  -DPCB=AX12 -DSPLIT_ROLE=UI \
  -DCMAKE_CXX_STANDARD=17 \
  -DCMAKE_CXX_FLAGS="-Wno-address-of-packed-member -Wno-deprecated-declarations" \
  -DSDL2_DIR="$OUT/sdl-install/lib/cmake/SDL2" \
  -DCMAKE_FIND_ROOT_PATH="$OUT/sdl-install" \
  ${CMAKE_OPTIONS[@]+"${CMAKE_OPTIONS[@]}"} >/dev/null
cmake --build "$NATIVE" --target simu

echo "== APK"
APK=$NATIVE/apk
rm -rf "$APK" && mkdir -p "$APK/classes" "$APK/dex" "$APK/lib/$ABI"
find "$SDL_DIR/android-project/app/src/main/java" "$SRC/android/src" -name '*.java' > "$APK/sources.txt"
javac -nowarn -Xlint:-options --release 8 -classpath "$ANDROID_JAR" \
  -d "$APK/classes" @"$APK/sources.txt"
"$BT/d8" --release --min-api "$API" --lib "$ANDROID_JAR" --output "$APK/dex" \
  $(find "$APK/classes" -name '*.class')
cp -r "$SRC/android/res" "$APK/res"
# The version of EdgeTX, as its version page shows it
VERSION=$(awk -F'"' '/^#define VERSION "/ {v = $2} /^#define VERSION_TAG / {t = $2}
  /^#define VERSION_PREFIX / {p = $2} /^#define VERSION_SUFFIX / {s = $2}
  END {print t ? t : p v s}' "$NATIVE/radio/src/stamp.h")
"$BT/aapt2" compile --dir "$APK/res" -o "$APK/res.zip"
"$BT/aapt2" link -I "$ANDROID_JAR" --manifest "$SRC/android/AndroidManifest.xml" \
  --min-sdk-version "$API" --target-sdk-version "$TARGET_SDK" \
  --version-code 1 --version-name "$VERSION" \
  -o "$APK/unaligned.apk" "$APK/res.zip"
cp "$OUT/sdl-install/lib/libSDL2.so" "$NATIVE/libmain.so" "$APK/lib/$ABI/"
(cd "$APK/dex" && zip -q -j "$APK/unaligned.apk" classes.dex)
(cd "$APK" && zip -q -r unaligned.apk "lib/$ABI")
"$BT/zipalign" -f -P 16 4 "$APK/unaligned.apk" "$APK/aligned.apk"

KS=${KEYSTORE:-$HOME/.android/debug.keystore}
if [ ! -f "$KS" ]; then
  mkdir -p "$(dirname "$KS")"
  keytool -genkeypair -keystore "$KS" -storepass android -keypass android \
    -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=Android Debug,O=Android,C=US" >/dev/null
fi
"$BT/apksigner" sign --ks "$KS" --ks-pass pass:android --key-pass pass:android \
  --out "$OUT/$APK_NAME" "$APK/aligned.apk"
echo "built $OUT/$APK_NAME"

if [ -n "$INSTALL" ]; then
  adb install -r "$OUT/$APK_NAME"
  adb shell am start -n org.edgetx.radio/.EdgeTXActivity
fi
