#!/bin/bash
# Tests of the RT/UI wire protocol core and of the RT firmware on a PC.
#
# usage: run.sh test            build with ASan and UBSan, run all tests of the
#                               protocol core
#        run.sh rt              build the RT firmware as a program for two
#                               boards, run its tests; needs the submodules.
#                               The second board has function switches and no
#                               vibrator
#        run.sh ui              build the UI role as a program for the same
#                               boards, run its tests with the RT firmware;
#                               for the second board also an EdgeTX without a
#                               split, which has to do the same; needs the
#                               submodules
#        run.sh other           test an RT and a UI of different builds with
#                               each other, in both directions; needs the
#                               submodules. The other build is this source with
#                               one changed message: rtif_proto.h is changed
#                               until the end, so build nothing else in this
#                               tree at the same time
#        run.sh sim             start the simulator of the UI role with the RT
#                               firmware behind it; needs the submodules
#        run.sh cov             run the tests with clang, print the coverage of
#                               the core, fail below 90 % of its branches
#        run.sh fuzz <seconds>  run both fuzz targets in parallel with clang
#
# Environment:
#   RTIF_BUILD_DIR  build directories go below it, default <repo>/build-rtif
#   LLVM_VERSION    default 18, for clang++-18, llvm-cov-18, llvm-profdata-18
#   JOBS            parallel build jobs and parts of "rt", default 4
#   RTIF_PUSHES     random pushes of images in "rt", default 500
#   RTIF_UI_KILLS   restarts of the UI in one test of "rt", default 100
#   CMAKE_ARGS      more arguments for cmake, e.g.
#                   -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<dir> to use a local
#                   copy of gtest
#
# A crash of a fuzz target leaves its input in <build dir>/fuzz/crash-*. Copy
# it to seeds/ together with the fix, then all test runs include it.
set -euo pipefail

usage() {
  sed -n '4,26s/^# \?//p' "$0" >&2
  exit 2
}

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../.." && pwd)
BUILD=${RTIF_BUILD_DIR:-$REPO/build-rtif}
LLVM=${LLVM_VERSION:-18}
MODE=${1:-}
COMPARISONS="UiCompare|Reference"  # with an EdgeTX without a split
SWITCHES_TESTS="UiFunctionSwitches|$COMPARISONS"
OTHER_BOARD="RtWithoutVibrator.*:RtFunctionSwitches*.*"  # tests for it
AX12="RtAx12*"  # tests for the build for the AX12

build() { # build <directory> <target> [cmake args...]
  local dir=$1 target=$2
  shift 2
  # shellcheck disable=SC2086
  cmake -S "$HERE" -B "$dir" "$@" ${CMAKE_ARGS:-}
  cmake --build "$dir" --target "$target" --parallel "${JOBS:-4}"
}

# With the dead zone, which these boards do not have. The settings switch it on.
build_host() { # build_host <directory> <board> <HAPTIC> [PCB]
  # shellcheck disable=SC2086
  cmake -S "$REPO" -B "$1" -DEdgeTX_SUPERBUILD=OFF -DNATIVE_BUILD=ON \
    -DDISABLE_COMPANION=ON -DSPLIT_ROLE=RT -DPCB="${4:-X10}" \
    ${2:+-DPCBREV="$2"} ${3:+-DHAPTIC="$3"} \
    -DCMAKE_CXX_FLAGS="-DSTICK_DEAD_ZONE -DDEFAULT_STICK_DEADZONE=0" \
    ${CMAKE_ARGS:-}
  cmake --build "$1" --target rt-host --parallel "${JOBS:-4}"
}

# FAI is a setting there, so that the tests can switch it on
build_ui() { # build_ui <directory> <target> [board]
  local san="-fsanitize=address,undefined -fno-sanitize-recover=undefined"
  # shellcheck disable=SC2086
  cmake -S "$REPO" -B "$1" -DEdgeTX_SUPERBUILD=OFF -DNATIVE_BUILD=ON \
    -DDISABLE_COMPANION=ON -DSPLIT_ROLE=UI -DPCB=X10 \
    -DPCBREV="${3:-TX16S}" \
    -DFAI=CHOICE -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS="$san" \
    -DCMAKE_CXX_FLAGS="$san" ${CMAKE_ARGS:-}
  cmake --build "$1" --target "$2" --parallel "${JOBS:-4}"
}

# EdgeTX without a split, as a program for the comparisons in tests/rtif_ui
build_reference() { # build_reference <directory> <board>
  # shellcheck disable=SC2086
  cmake -S "$REPO" -B "$1" -DEdgeTX_SUPERBUILD=OFF -DNATIVE_BUILD=ON \
    -DDISABLE_COMPANION=ON -DSPLIT_PROFILE=ON -DPCB=X10 -DPCBREV="$2" \
    -DCMAKE_BUILD_TYPE=Release ${CMAKE_ARGS:-}
  cmake --build "$1" --target reference --parallel "${JOBS:-4}"
}

# The programs of one build for the tests with another one
build_pair() { # build_pair <directory>
  build_host "$1/rt-host" TX16S ON
  build_ui "$1/ui" ui-other-build
  build "$1/rt" rtif-other-build -DRT_HOST_DIR="$1/rt-host"
}

run_pair() { # run_pair <directory of the RT> <directory of the UI>
  local result=0
  echo "RT: $1, UI: $2"
  RT_HOST=$1/rt-host/rt-host "$2/rt/rtif-other-build" || result=1
  RT_HOST=$1/rt-host/rt-host "$2/ui/ui-other-build" || result=1
  return $result
}

# run_rt <host directory> <filter>: runs the tests in parallel parts
run_rt() {
  local parts=${JOBS:-4} result=0 pids=() i pid
  for ((i = 0; i < parts; i++)); do
    RT_HOST=$1/rt-host GTEST_TOTAL_SHARDS=$parts GTEST_SHARD_INDEX=$i \
      "$BUILD/rt/rtif-rt-tests" --gtest_brief=1 --gtest_filter="$2" &
    pids+=($!)
  done
  for pid in "${pids[@]}"; do wait "$pid" || result=1; done
  return $result
}

case "$MODE" in
  test)
    [ $# -eq 1 ] || usage
    build "$BUILD/test" rtif-tests
    "$BUILD/test/rtif-tests"
    ;;

  rt)
    [ $# -eq 1 ] || usage
    build_host "$BUILD/rt-host" TX16S ON
    build_host "$BUILD/rt-host-switches" T15 OFF
    build_host "$BUILD/rt-host-ax12" "" "" AX12
    build "$BUILD/rt" rtif-rt-tests -DRT_HOST_DIR="$BUILD/rt-host"
    run_rt "$BUILD/rt-host" "-$OTHER_BOARD:$AX12"
    run_rt "$BUILD/rt-host-switches" "$OTHER_BOARD"
    run_rt "$BUILD/rt-host-ax12" "$AX12"
    ;;

  ui)
    [ $# -eq 1 ] || usage
    build_host "$BUILD/rt-host" TX16S ON
    build_ui "$BUILD/ui" ui-tests
    RT_HOST=$BUILD/rt-host/rt-host \
      ctest --test-dir "$BUILD/ui/radio/src/tests/rtif_ui" --output-on-failure \
      --parallel "${JOBS:-4}" -E "$COMPARISONS"
    # Only this board has function switches
    build_host "$BUILD/rt-host-switches" T15 OFF
    build_reference "$BUILD/reference" T15
    build_ui "$BUILD/ui-switches" ui-tests T15
    RT_HOST=$BUILD/rt-host-switches/rt-host \
      REFERENCE=$BUILD/reference/reference \
      ctest --test-dir "$BUILD/ui-switches/radio/src/tests/rtif_ui" \
      --output-on-failure --parallel "${JOBS:-4}" -R "$SWITCHES_TESTS"
    ;;

  other)
    [ $# -eq 1 ] || usage
    PROTO=$REPO/radio/src/rtif/rtif_proto.h
    build_pair "$BUILD/this"
    # With its time, so that the next run does not compile everything again
    cp -p "$PROTO" "$BUILD/rtif_proto.h"
    trap 'cp -p "$BUILD/rtif_proto.h" "$PROTO"' EXIT
    # The length stays the same, so only the build identifier tells it
    sed -i -E '/^struct StFast \{/,/^\}/{
      s/^  uint8_t rssi;$/  uint8_t TMP;/
      s/^  uint8_t flightMode;$/  uint8_t rssi;/
      s/^  uint8_t TMP;$/  uint8_t flightMode;/
    }' "$PROTO"
    if cmp -s "$BUILD/rtif_proto.h" "$PROTO"; then
      echo "run.sh: cannot exchange rssi and flightMode of StFast in $PROTO" >&2
      exit 1
    fi
    build_pair "$BUILD/other"
    RESULT=0
    run_pair "$BUILD/other" "$BUILD/this" || RESULT=1
    run_pair "$BUILD/this" "$BUILD/other" || RESULT=1
    exit $RESULT
    ;;

  sim)
    [ $# -eq 1 ] || usage
    build_host "$BUILD/rt-host" TX16S ON
    build_ui "$BUILD/ui" simu
    # Settings of its own, which stay from one start to the next
    SD=$BUILD/sim-sdcard
    [ -d "$SD" ] || cp -r "$HERE/../rtif_ui/settings" "$SD"
    ASAN_OPTIONS=detect_leaks=0 RT_HOST=$BUILD/rt-host/rt-host \
      "$BUILD/ui/simu" --storage "$SD" --settings "$SD"
    ;;

  cov)
    [ $# -eq 1 ] || usage
    DIR=$BUILD/cov
    build "$DIR" rtif-tests -DCMAKE_CXX_COMPILER="clang++-$LLVM" \
      -DRTIF_COVERAGE=ON
    LLVM_PROFILE_FILE=$DIR/tests.profraw "$DIR/rtif-tests" --gtest_brief=1
    "llvm-profdata-$LLVM" merge -o "$DIR/tests.profdata" "$DIR/tests.profraw"
    COV=("$DIR/rtif-tests" "-instr-profile=$DIR/tests.profdata"
      "$REPO/radio/src/rtif/rtif_frame.cpp"
      "$REPO/radio/src/rtif/rtif_proto.cpp"
      "$REPO/radio/src/rtif/rtif_link.cpp")
    "llvm-cov-$LLVM" show "${COV[@]}" -show-branches=count >"$DIR/coverage.txt"
    "llvm-cov-$LLVM" report "${COV[@]}"
    "llvm-cov-$LLVM" export "${COV[@]}" -summary-only | python3 -c '
import json, sys
branches = json.load(sys.stdin)["data"][0]["totals"]["branches"]
print("branches: %d of %d, %.1f %%" % (
    branches["covered"], branches["count"], branches["percent"]))
sys.exit(branches["percent"] < 90)'
    ;;

  fuzz)
    [ $# -eq 2 ] && [[ $2 =~ ^[1-9][0-9]*$ ]] || usage
    DIR=$BUILD/fuzz
    build "$DIR" fuzz_stream -DCMAKE_CXX_COMPILER="clang++-$LLVM" \
      -DRTIF_FUZZERS=ON
    build "$DIR" fuzz_frames
    cd "$DIR"
    PIDS=()
    for name in stream frames; do
      mkdir -p "corpus_$name"
      "./fuzz_$name" -max_len=8192 -max_total_time="$2" -print_final_stats=1 \
        -print_funcs=0 "corpus_$name" "$HERE/seeds/$name" >"$name.log" 2>&1 &
      PIDS+=($!)
    done
    RESULT=0
    for i in 0 1; do wait "${PIDS[$i]}" || RESULT=1; done
    for name in stream frames; do
      echo "$name: $(grep -m1 number_of_executed_units "$name.log" ||
        tail -n 30 "$name.log")"
    done
    [ $RESULT -eq 0 ] && echo "no failure" || echo "FAILED, see $DIR/*.log"
    exit $RESULT
    ;;

  *) usage ;;
esac
