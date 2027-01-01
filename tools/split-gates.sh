#!/bin/bash
# Static gates for the split roles (radio/src/rtif)
#
# usage: tools/split-gates.sh [--base <commit>]
#        tools/split-gates.sh --map <firmware.map>
#        tools/split-gates.sh --self-test
#
# Without --map and --self-test it checks the tracked files of the checkout:
#   telemetryStreaming  is not assigned a non-zero value in radio/src/telemetry
#   moduleMode          GUI and Lua files of radios with a color screen set the
#                       module mode only through RTIF_SET_MODULE_MODE
#   board-in-rtif       no PCB*, RADIO_* or board name in radio/src/rtif
#   rtif-in-gui         the GUI and Lua files that use rtif names are those in
#                       tools/split-gates/rtif-in-gui.txt
#   golden              the frames of radio/src/tests/rtif/golden.txt at the
#                       merge base with --base are unchanged at HEAD; new ones
#                       are allowed
#   boardId             RTIF_BOARD_ID values are unique and in 1..0xFFFF
# --map        checks a linker map of an RT firmware instead: no code or data
#              of a source that the RT role removes. Needs a build without
#              LTO, whose map does not name the sources, and rt_removed_obj.txt
#              of the same build beside the map.
# --self-test  runs each check on good and bad fixtures
#
# Exit status: 0 passed, 1 a check failed (one FAIL line each), 2 usage or
# git error.
set -euo pipefail

# A git hook or 'git rebase -x' may export GIT_DIR of another repository
# shellcheck disable=SC2046
unset $(git rev-parse --local-env-vars)

TOOLS=$(cd "$(dirname "$0")" && pwd)/split-gates
GUI_FILES=tools/split-gates/rtif-in-gui.txt
DOC=docs/development/rt-ui-split-maintenance.md
FIXTURES=$TOOLS/fixtures
ROOT=$(cd "$TOOLS/../.." && pwd)

# Parts of object paths that must not add code or data to an RT firmware, in
# addition to those of RT_REMOVED_SRC in radio/src/CMakeLists.txt, which CMake
# lists beside the map: GUI, Lua, YAML, bootloader and disk drivers
RT_REMOVED_OBJ=(
  /gui/ lvgl /fonts/ /translations/ yaml /lua/ bootloader /diskio_ /sdcard_spi
)

# No split build compiles the GUI of the B&W radios
NO_BW_GUI=(
  ':(exclude)radio/src/gui/128x64' ':(exclude)radio/src/gui/212x64'
  ':(exclude)radio/src/gui/common/stdlcd'
)

usage() {
  echo "usage: $0 [--base <commit>] | --map <firmware.map> | --self-test" >&2
  exit 2
}

fail() { # fail <check> <message> [matches]
  echo "FAIL $1: $2, see $DOC"
  if [ -n "${3:-}" ]; then
    while IFS= read -r line; do echo "  $line"; done <<< "$3"
  fi
  return 1
}

# git grep in $ROOT where "no match" is not an error
ggrep() {
  local rc=0
  git -C "$ROOT" grep "$@" || rc=$?
  [ "$rc" -le 1 ] || { echo "git grep failed" >&2; return 2; }
}

check_telemetry_streaming() {
  local out
  out=$(ggrep -nE 'telemetryStreaming *= *[^0=[:space:]]' \
    -- radio/src/telemetry) || exit 2
  [ -z "$out" ] || fail telemetryStreaming \
    "assigned a non-zero value in radio/src/telemetry" "$out"
}

check_module_mode() {
  local out
  out=$(ggrep -nE 'moduleState\[.*\]\.mode *=([^=]|$)|setModuleMode *\(' \
    -- radio/src/gui radio/src/lua "${NO_BW_GUI[@]}") || exit 2
  [ -z "$out" ] || fail moduleMode \
    "module mode set without RTIF_SET_MODULE_MODE" "$out"
}

board_names() {
  local p n
  for p in "$ROOT"/radio/src/targets/*/ "$ROOT"/radio/src/boards/*/ \
           "$ROOT"/radio/src/boards/hw_defs/*.json; do
    n=$(basename "$p" .json)
    case $n in
      common|simu|rtif*|generic_stm32|hw_defs|'*') ;;
      *) echo "$n" ;;
    esac
  done
}

check_board_in_rtif() {
  local names out rc=0
  out=$(ggrep -nwE 'PCB[A-Z0-9_]*|RADIO_[A-Z0-9_]+' -- radio/src/rtif) || exit 2
  [ -z "$out" ] || fail board-in-rtif "board macro in radio/src/rtif" "$out" || rc=1
  names=$(board_names)
  if [ -z "$names" ]; then
    fail board-in-rtif "no board names found in radio/src/targets and radio/src/boards"
    return 1
  fi
  out=$(ggrep -nwiF -f <(echo "$names") -- radio/src/rtif) || exit 2
  [ -z "$out" ] || fail board-in-rtif "board name in radio/src/rtif" "$out" || rc=1
  return $rc
}

check_rtif_in_gui() {
  local used unlisted unused rc=0
  used=$(ggrep -lE 'RTIF_|\<rtif|SWSRC_UI_LINK' \
    -- radio/src/gui radio/src/lua) || exit 2
  unlisted=$(grep -vxFf "$ROOT/$GUI_FILES" <<< "$used") || [ $? = 1 ] || exit 2
  [ -z "$unlisted" ] || fail rtif-in-gui \
    "uses rtif names but is not listed in $GUI_FILES" "$unlisted" || rc=1
  unused=$(grep -v '^#' "$ROOT/$GUI_FILES" | grep -vxFf <(echo "$used")) ||
    [ $? = 1 ] || exit 2
  [ -z "$unused" ] || fail rtif-in-gui \
    "listed in $GUI_FILES but uses no rtif names" "$unused" || rc=1
  return $rc
}

merge_base() {
  if ! git -C "$ROOT" merge-base "$BASE" HEAD; then
    echo "no merge base of $BASE and HEAD" >&2
    return 2
  fi
}

check_golden() {
  local base old new out file=radio/src/tests/rtif/golden.txt
  if [ -z "$BASE" ]; then
    echo "skip golden: no --base"
    return 0
  fi
  base=$(merge_base) || exit 2
  if ! git -C "$ROOT" cat-file -e "$base:$file" 2> /dev/null; then
    echo "skip golden: no $file at the merge base"
    return 0
  fi
  old=$(git -C "$ROOT" show "$base:$file") || exit 2
  new=$(git -C "$ROOT" show "HEAD:$file" 2> /dev/null) || new=''
  out=$(grep -vE '^(#|$)' <<< "$old" | grep -vxFf <(echo "$new")) ||
    [ $? = 1 ] || exit 2
  [ -z "$out" ] || fail golden "frozen frames changed or removed" "$out"
}

check_board_id() {
  local defs line value id seen=" " rc=0
  defs=$(ggrep -nE '^[[:space:]]*#[[:space:]]*define[[:space:]]+RTIF_BOARD_ID([[:space:]]|$)' \
    -- radio/src/targets radio/src/boards) || exit 2
  while IFS= read -r line; do
    [ -n "$line" ] || continue
    value=$(sed -E 's/.*RTIF_BOARD_ID[[:space:]]*//; s/[[:space:]].*//' <<< "$line")
    id=0
    if [[ $value =~ ^(0[xX][0-9a-fA-F]{1,8}|[1-9][0-9]{0,8})$ ]]; then
      id=$((value))
    fi
    if [ "$id" -lt 1 ] || [ "$id" -gt 65535 ]; then
      fail boardId "not a number in 1..0xFFFF" "$line" || rc=1
    elif [[ $seen == *" $id "* ]]; then
      fail boardId "value used twice" "$line" || rc=1
    fi
    seen+="$id "
  done <<< "$defs"
  return $rc
}

check_tree() {
  local d rc=0
  for d in telemetry rtif gui lua targets boards; do
    [ -d "$ROOT/radio/src/$d" ] || fail tree "radio/src/$d is missing" || rc=1
  done
  if [ ! -r "$ROOT/$GUI_FILES" ] || [ ! -s "$ROOT/$GUI_FILES" ]; then
    fail tree "$GUI_FILES is missing, empty or not readable" || rc=1
  fi
  [ $rc = 0 ] || return 1
  check_telemetry_streaming || rc=1
  check_module_mode || rc=1
  check_board_in_rtif || rc=1
  check_rtif_in_gui || rc=1
  check_golden || rc=1
  check_board_id || rc=1
  return $rc
}

check_map() { # check_map <firmware.map>
  local out file removed
  removed=$(dirname "$1")/rt_removed_obj.txt
  for file in "$1" "$removed"; do
    if [ ! -f "$file" ] || [ ! -s "$file" ]; then
      fail map "$file is missing or empty"
      return 1
    fi
  done
  # ".o" in the list also matches ".obj" in the map.
  # Only lines "[section] address size object" of the memory map count; a
  # section dropped by the linker is listed before it. A long section name
  # is on a line of its own.
  out=$(printf '%s\n' "${RT_REMOVED_OBJ[@]}" | cat - "$removed" | awk '
    function hex(s,  i, n) {
      for (i = 3; i <= length(s); i++)
        n = n * 16 + index("0123456789abcdef", substr(s, i, 1)) - 1
      return n
    }
    FNR == NR { part[++parts] = $0; next }
    /^Linker script and memory map/ { inmap = 1; next }
    /^Cross Reference Table/ { inmap = 0 }
    !inmap { next }
    /^[^ \t]/ { out = $1; next }
    out ~ /^(\.debug|\.stab|\.comment|\.ARM\.attributes|\/DISCARD\/)/ { next }
    match($0, / 0x[0-9a-f]+ +0x[0-9a-f]+ .*\.o(bj)?\)?$/) {
      split(substr($0, RSTART), field)
      size = hex(field[2])
      obj = substr($0, RSTART)
      sub(/^ 0x[0-9a-f]+ +0x[0-9a-f]+ +/, "", obj)
      objects++
      if (size == 0) next
      for (i = 1; i <= parts; i++)
        if (index("/" obj, part[i])) {
          key = out " of " obj
          if (!(key in bytes)) order[++keys] = key
          bytes[key] += size
          break
        }
    }
    END {
      if (!objects) print "no objects found, not a GNU ld map"
      for (i = 1; i <= keys; i++) print bytes[order[i]] " bytes in " order[i]
    }' - "$1") || exit 2
  [ -z "$out" ] || fail map \
    "$1: sources that the RT role removes are linked" "$out"
}

expect() { # expect <case> <check that must fail, or ""> <status> <output>
  local failed want=0
  [ -z "$2" ] || want=1
  failed=$(sed -n 's/^FAIL \([^:]*\):.*/\1/p' <<< "$4" | sort -u | tr '\n' ' ')
  if [ "$failed" = "${2:+$2 }" ] && [ "$3" = $want ]; then
    if [ -z "$2" ]; then echo "ok   $1 passes"; else echo "ok   $1 fails $2"; fi
  else
    echo "FAIL self-test: $1: expected '$2' to fail, got '$failed', status $3"
    echo "$4"
    return 1
  fi
}

self_test() {
  local tmp dir name bad out status rc=0
  tmp=$(mktemp -d)
  # shellcheck disable=SC2064
  trap "rm -rf '$tmp'" EXIT
  # Each tree is a repository with the good files as its first commit and the
  # bad file of the case on top. A bad tree is named <check>[.<case>], another
  # good one good.<case>.
  for dir in "$FIXTURES"/good "$FIXTURES"/good.*/ "$FIXTURES"/bad/*/; do
    name=$(basename "$dir")
    ROOT=$tmp/$name BASE=HEAD~1
    mkdir "$ROOT"
    git -C "$ROOT" init -q
    commit_fixture "$FIXTURES/good"
    commit_fixture "$dir"
    bad=${name%%.*}
    [ "$bad" != good ] || bad=''
    status=0
    out=$(check_tree 2>&1) || status=$?
    expect "$name" "$bad" "$status" "$out" || rc=1
  done
  : > "$tmp/empty.map"
  cp "$FIXTURES/rt_removed_obj.txt" "$tmp" || return 1
  for name in good bad not-a-map; do
    cp "$FIXTURES/$name.map" "$tmp" || return 1
  done
  for name in good bad not-a-map empty missing; do
    bad=map
    [ $name != good ] || bad=''
    status=0
    out=$(check_map "$tmp/$name.map" 2>&1) || status=$?
    expect "$name.map" "$bad" "$status" "$out" || rc=1
  done
  rm "$tmp/rt_removed_obj.txt"
  status=0
  out=$(check_map "$tmp/good.map" 2>&1) || status=$?
  expect "good.map without rt_removed_obj.txt" map "$status" "$out" || rc=1
  return $rc
}

commit_fixture() { # commit_fixture <directory>: adds its files to $ROOT
  cp -R "$1/." "$ROOT"
  git -C "$ROOT" add -A -f
  git -C "$ROOT" -c user.name=test -c user.email=test@example.com \
    -c commit.gpgsign=false -c core.hooksPath=/dev/null \
    commit -q --allow-empty -m test
}

BASE='' MAP='' MODE=tree
while [ $# -gt 0 ]; do
  case $1 in
    --base) [ -n "${2:-}" ] || usage; BASE=$2; shift ;;
    --map) [ $# -ge 2 ] || usage; MODE=map MAP=$2; shift ;;
    --self-test) MODE=self-test ;;
    *) usage ;;
  esac
  shift
done

case $MODE in
  tree) check_tree ;;
  map) check_map "$MAP" ;;
  self-test) self_test ;;
esac || exit 1
echo "split gates: $MODE passed"
