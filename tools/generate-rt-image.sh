#!/bin/bash

# Generates radio/src/rtif/rt_image_gen.inc

# Stops on first error
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
. "$SCRIPT_DIR/build-common.sh"

: ${SRCDIR:="$(dirname "$SCRIPT_DIR")"}

: ${COMMON_OPTIONS:="-DCMAKE_BUILD_TYPE=$BUILD_TYPE -DCMAKE_RULE_MESSAGES=OFF ${CMAKE_NO_AUTHOR_WARNINGS} -DDISABLE_COMPANION=YES -DCMAKE_MESSAGE_LOG_LEVEL=WARNING"}

# Scratch space under build/ - other build trees there are left alone
BUILD_DIR=$(reset_scratch_build_dir gen-rt-image) || exit 1

BUILD_OPTIONS="${COMMON_OPTIONS} $EXTRA_OPTIONS "
get_target_build_options split_v1

cmake ${BUILD_OPTIONS} -S "${SRCDIR}" -B "${BUILD_DIR}"
cmake --build "${BUILD_DIR}" --target native-configure
cmake --build "${BUILD_DIR}/native" --target rt_image_data

cmake -E rm -rf "${BUILD_DIR}"
