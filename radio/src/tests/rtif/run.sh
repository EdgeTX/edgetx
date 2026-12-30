#!/bin/bash
# Tests of the RT/UI wire protocol core.
#
# usage: run.sh test            build with ASan and UBSan, run all tests of the
#                               protocol core
#        run.sh cov             run the tests with clang, print the coverage of
#                               the core, fail below 90 % of its branches
#        run.sh fuzz <seconds>  run both fuzz targets in parallel with clang
#
# Environment:
#   RTIF_BUILD_DIR  build directories go below it, default <repo>/build-rtif
#   LLVM_VERSION    default 18, for clang++-18, llvm-cov-18, llvm-profdata-18
#   JOBS            parallel build jobs, default 4
#   CMAKE_ARGS      more arguments for cmake, e.g.
#                   -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<dir> to use a local
#                   copy of gtest
#
# A crash of a fuzz target leaves its input in <build dir>/fuzz/crash-*. Copy
# it to seeds/ together with the fix, then all test runs include it.
set -euo pipefail

usage() {
  sed -n '4,9s/^# \?//p' "$0" >&2
  exit 2
}

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../.." && pwd)
BUILD=${RTIF_BUILD_DIR:-$REPO/build-rtif}
LLVM=${LLVM_VERSION:-18}
MODE=${1:-}

build() { # build <directory> <target> [cmake args...]
  local dir=$1 target=$2
  shift 2
  # shellcheck disable=SC2086
  cmake -S "$HERE" -B "$dir" "$@" ${CMAKE_ARGS:-}
  cmake --build "$dir" --target "$target" --parallel "${JOBS:-4}"
}

case "$MODE" in
  test)
    [ $# -eq 1 ] || usage
    build "$BUILD/test" rtif-tests
    "$BUILD/test/rtif-tests"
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
