#!/bin/bash

# Exit on any error, undefined variables, or pipe failures
set -euo pipefail

# Get the directory where this script is located
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
RADIO_SRC_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
TRANSLATIONS_DIR="${RADIO_SRC_DIR}/translations/i18n"

SYMBOLS_FONT="${RADIO_SRC_DIR}/thirdparty/lvgl/scripts/built_in_font/FontAwesome5-Solid+Brands+Regular.woff"
# test if realpath supports --relative-to as macOS BSD version doesn't
if realpath --relative-to="." "." >/dev/null 2>&1; then
    # GNU realpath with --relative-to support
    SYMBOLS_FONT_REL="$(realpath --relative-to="${SCRIPT_DIR}" "${SYMBOLS_FONT}")"
else
    # BSD realpath or no realpath - use hardcoded relative path
    SYMBOLS_FONT_REL="../../thirdparty/lvgl/scripts/built_in_font/FontAwesome5-Solid+Brands+Regular.woff"
fi
SYMBOLS="61441,61448,61451,61452,61453,61457,61459,61461,61465,61468,61473,61478,61479,61480,61502,61507,61512,61515,61516,61517,61521,61522,61523,61524,61543,61544,61550,61552,61553,61556,61559,61560,61561,61563,61587,61589,61636,61637,61639,61641,61664,61671,61674,61683,61724,61732,61787,61931,62016,62017,62018,62019,62020,62087,62099,62212,62189,62810,63426,63650"

EXTRA_FONT="EdgeTX/extra.ttf"
EXTRA_SYM="0x88-0x96"

# https://yeun.github.io/open-arrow/
ARROWS_FONT="EdgeTX/OpenArrow-Regular.woff"
# 0x80: right, 0x81: left, 0x82: up, 0x83: down
ARROWS="0x21E8=>0x80,0x21E6=>0x81,0x21E7=>0x82,0x21E9=>0x83"

LATIN_FONT="Roboto/Roboto-Regular.ttf"
LATIN_FONT_BOLD="Roboto/Roboto-Bold.ttf"

ASCII="0x20-0x7F"
DEGREE="0xB0"
BULLET="0x2022"
LATIN1_SUPPLEMENT="0xC0-0xFF"
LATIN1_EXT_A="0x100-0x17F"
LATIN1="${LATIN1_SUPPLEMENT},${LATIN1_EXT_A}"
COMPARE="0x2265"

# LV_SYMBOL_CHARGE, LV_SYMBOL_NEW_LINE, LV_SYMBOL_SD_CARD, LV_SYMBOL_CLOSE
# LV_SYMBOL_FILE, LV_SYMBOL_OK, LV_SYMBOL_WIFI, LV_SYMBOL_USB
BL_SYMBOLS="61671,63650,63426,61453,61787,61452,61931,62087"

check_dependencies() {
    # Check if lv_font_conv is available
    if ! command -v lv_font_conv >/dev/null 2>&1; then
        echo "ERROR: lv_font_conv not found. Please install it from https://github.com/lvgl/lv_font_conv or npm registry" >&2
        exit 1
    fi
    
    # Check if we're on macOS and provide helpful info about realpath
    if [[ "$(uname)" == "Darwin" ]]; then
        if ! realpath --relative-to="." "." >/dev/null 2>&1; then
            echo "INFO: Using BSD realpath (no --relative-to support). Using hardcoded relative paths." >&2
            echo "INFO: To install GNU coreutils (optional): brew install coreutils" >&2
        fi
    fi
}

get_translation_symbols() {
    TW_SYMBOLS=$(python3 get_char_ck.py "${TRANSLATIONS_DIR}/tw.h" 2>/dev/null || echo "")
    CN_SYMBOLS=$(python3 get_char_ck.py "${TRANSLATIONS_DIR}/cn.h" 2>/dev/null || echo "")
    JP_SYMBOLS=$(python3 get_char_jp.py "${TRANSLATIONS_DIR}/jp.h" 2>/dev/null || echo "")
    AR_SYMBOLS=$(python3 get_char_ar.py "${TRANSLATIONS_DIR}/ar.h" 2>/dev/null || echo "")
    HE_SYMBOLS=$(python3 get_char_he.py "${TRANSLATIONS_DIR}/he.h" 2>/dev/null || echo "")
    KO_SYMBOLS=$(python3 get_char_ko.py "${TRANSLATIONS_DIR}/ko.h" 2>/dev/null || echo "")
    RU_SYMBOLS=$(python3 get_char_cyrillic.py "${TRANSLATIONS_DIR}/ru.h" 2>/dev/null || echo "")
    UA_SYMBOLS=$(python3 get_char_cyrillic.py "${TRANSLATIONS_DIR}/ua.h" 2>/dev/null || echo "")

    # Export variables for later use
    export TW_SYMBOLS CN_SYMBOLS JP_SYMBOLS AR_SYMBOLS HE_SYMBOLS KO_SYMBOLS RU_SYMBOLS UA_SYMBOLS
}

function compress_font() {
  local name=$1
  local no_kern=$2

  # Compile the compression tool
  local gcc_cmd="gcc -I \"${RADIO_SRC_DIR}/thirdparty\""
  if [[ -n "${no_kern}" ]]; then
    gcc_cmd="${gcc_cmd} ${no_kern}"
  fi
  gcc_cmd="${gcc_cmd} \"${SCRIPT_DIR}/lz4_font.cpp\" \"${RADIO_SRC_DIR}/thirdparty/lz4/lz4hc.c\" \"${RADIO_SRC_DIR}/thirdparty/lz4/lz4.c\" -o \"${SCRIPT_DIR}/lz4_font\""
  eval "${gcc_cmd}"
  
  "${SCRIPT_DIR}/lz4_font" "${name}"
}

function make_bootloader_font() {
  local name=$1
  local ttf=$2
  local size=$3
  local dir=$4

  echo "Creating bootloader font: ${name} (size: ${size})"
  
  lv_font_conv --no-prefilter --bpp 1 --size "${size}" \
               --font "../${ttf}" -r "${ASCII}" \
               --font "${SYMBOLS_FONT_REL}" -r "${BL_SYMBOLS}" \
               --format lvgl -o "${dir}/lv_font_${name}.c" --force-fast-kern-format --no-compress
}

function make_font_no_sym_no_trans() {
  local name=$1
  local latin_ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local bpp=$6

  echo "Creating basic font: ${name}_${sfx} (size: ${size})"
  
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${latin_ttf}" -r "${ASCII},${DEGREE}" \
               --format lvgl -o "lv_font.inc" --force-fast-kern-format --no-compress
  compress_font "${dir}/lv_font_${name}_${sfx}" ""
}

function make_en_font() {
  local name=$1
  local latin_ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local bpp=$6

  echo "Creating EN font: ${name}_${sfx} (size: ${size})"
  
  # Use relative paths for lv_font_conv to avoid absolute paths in generated files
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${latin_ttf}" -r "${ASCII},${DEGREE},${BULLET},${COMPARE},${LATIN1}" \
               --font "${EXTRA_FONT}" -r "${EXTRA_SYM}" \
               --font "${ARROWS_FONT}" -r "${ARROWS}" \
               --font "${SYMBOLS_FONT_REL}" -r "${SYMBOLS}" \
               --format lvgl -o "${dir}/lv_font_${name}_${sfx}.c" --force-fast-kern-format --no-compress
}

function make_en_bold_font_lz4() {
  local name=$1
  local latin_ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local bpp=$6

  # Same base char set as STD font; but without extra symbols (use LVGL fallback to STD for missing chars)
  echo "Creating EN compressed bold font: ${name}_${sfx} (size: ${size})"
  
  # Use relative paths for lv_font_conv
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${latin_ttf}" -r "${ASCII},${DEGREE},${BULLET},${COMPARE},${LATIN1}" \
               --format lvgl -o "lv_font.inc" --force-fast-kern-format --no-compress
  compress_font "${dir}/lv_font_${name}_${sfx}" ""
}

function make_en_font_lz4() {
  local name=$1
  local latin_ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local bpp=$6

  echo "Creating EN compressed font: ${name}_${sfx} (size: ${size})"
  
  # Use relative paths for lv_font_conv
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${latin_ttf}" -r "${ASCII},${DEGREE},${BULLET},${COMPARE},${LATIN1}" \
               --font "${EXTRA_FONT}" -r "${EXTRA_SYM}" \
               --font "${ARROWS_FONT}" -r "${ARROWS}" \
               --font "${SYMBOLS_FONT_REL}" -r "${SYMBOLS}" \
               --format lvgl -o "lv_font.inc" --force-fast-kern-format --no-compress
  compress_font "${dir}/lv_font_${name}_${sfx}" ""
}

function make_en_font_w_extra_sym() {
  local name=$1
  local latin_ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local bpp=$6

  echo "Creating EN compressed font with extra symbols only: ${name}_${sfx} (size: ${size})"
  
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${latin_ttf}" -r "${ASCII},${DEGREE},${LATIN1}" \
               --font "${EXTRA_FONT}" -r "${EXTRA_SYM}" \
               --format lvgl -o "lv_font.inc" --force-fast-kern-format --no-compress
  compress_font "${dir}/lv_font_${name}_${sfx}" ""
}

function make_en_font_no_sym() {
  local name=$1
  local latin_ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local bpp=$6

  echo "Creating EN compressed font without symbols: ${name}_${sfx} (size: ${size})"
  
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${latin_ttf}" -r "${ASCII},${DEGREE},${LATIN1}" \
               --format lvgl -o "lv_font.inc" --force-fast-kern-format --no-compress
  compress_font "${dir}/lv_font_${name}_${sfx}" ""
}

function make_font() {
  local name=$1
  local ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local chars=$6
  local bpp=$7

  echo "Creating font: ${name}_${sfx} (size: ${size})"
  
  # Use relative paths for lv_font_conv to avoid absolute paths in generated files
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${ttf}" -r "${chars}" \
               --format lvgl -o "${dir}/lv_font_${name}_${sfx}.c" --force-fast-kern-format --no-compress --lv-fallback lv_font_en_${sfx}
}

function make_font_lz4() {
  local name=$1
  local ttf=$2
  local size=$3
  local sfx=$4
  local dir=$5
  local chars=$6
  local no_kern=$7
  local bpp=$8

  echo "Creating compressed font: ${name}_${sfx} (size: ${size})"
  
  # Use relative paths for lv_font_conv
  lv_font_conv --no-prefilter --bpp ${bpp} --size "${size}" \
               --font "../${ttf}" -r "${chars}" \
               --format lvgl -o "lv_font.inc" --force-fast-kern-format --no-compress
  compress_font "${dir}/lv_font_${name}_${sfx}" "${no_kern}"
}

function make_en_font_set() {
  local name=$1

  echo "Creating EN font set for: ${name}"

  # Standard LCD fonts (480x272, 480x320, 320x480)
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 9 "XXS" "std" 4
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 13 "XS" "std" 4
  make_en_font "${name}" "${LATIN_FONT}" 16 "STD" "std" 4
  make_en_bold_font_lz4 "${name}_bold" "${LATIN_FONT_BOLD}" 16 "STD" "std" 4
  make_en_font_w_extra_sym "${name}" "${LATIN_FONT}" 24 "L" "std" 4
  make_en_font_no_sym "${name}_bold" "${LATIN_FONT_BOLD}" 32 "XL" "std" 4

  # Standard LCD fonts (480x272, 480x320, 320x480) - 2bpp
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 9 "XXS" "std2bpp" 2
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 13 "XS" "std2bpp" 2
  make_en_font "${name}" "${LATIN_FONT}" 16 "STD" "std2bpp" 2
  make_en_bold_font_lz4 "${name}_bold" "${LATIN_FONT_BOLD}" 16 "STD" "std2bpp" 2
  make_en_font_w_extra_sym "${name}" "${LATIN_FONT}" 24 "L" "std2bpp" 2
  make_en_font_no_sym "${name}_bold" "${LATIN_FONT_BOLD}" 32 "XL" "std2bpp" 2

  # Small LCD fonts (320x240)
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 8 "XXS" "sml" 4
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 10 "XS" "sml" 4
  make_en_font "${name}" "${LATIN_FONT}" 13 "STD" "sml" 4
  make_en_bold_font_lz4 "${name}_bold" "${LATIN_FONT_BOLD}" 13 "STD" "sml" 4
  make_en_font_w_extra_sym "${name}" "${LATIN_FONT}" 19 "L" "sml" 4
  make_en_font_no_sym "${name}_bold" "${LATIN_FONT_BOLD}" 25 "XL" "sml" 4

  # Large LCD fonts (800x480)
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 12 "XXS" "lrg" 4
  make_en_font_lz4 "${name}" "${LATIN_FONT}" 18 "XS" "lrg" 4
  make_en_font "${name}" "${LATIN_FONT}" 22 "STD" "lrg" 4
  make_en_bold_font_lz4 "${name}_bold" "${LATIN_FONT_BOLD}" 22 "STD" "lrg" 4
  make_en_font_w_extra_sym "${name}" "${LATIN_FONT}" 33 "L" "lrg" 4
  make_en_font_no_sym "${name}_bold" "${LATIN_FONT_BOLD}" 44 "XL" "lrg" 4
}

function make_font_set() {
  local name=$1
  local ttf_normal=$2
  local ttf_bold=$3
  local chars=$4
  local no_kern=$5

  if [[ -z "$chars" ]]; then
    echo "WARNING: No characters found for ${name} font set. Skipping." >&2
    return 0
  fi

  echo "Creating font set for: ${name}"

  # Standard LCD fonts (480x272, 480x320, 320x480)
  make_font_lz4 "${name}" "${ttf_normal}" 9 "XXS" "std" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}" "${ttf_normal}" 13 "XS" "std" "${chars}" "${no_kern}" 4
  make_font "${name}" "${ttf_normal}" 16 "STD" "std" "${chars}" 4
  make_font_lz4 "${name}_bold" "${ttf_bold}" 16 "STD" "std" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}" "${ttf_normal}" 24 "L" "std" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}_bold" "${ttf_bold}" 32 "XL" "std" "${chars}" "${no_kern}" 4

  if [[ "${name}" == "cn" || "${name}" == "tw" ]]; then
    # Standard LCD fonts (480x272, 480x320, 320x480) - 2bpp
    make_font_lz4 "${name}" "${ttf_normal}" 9 "XXS" "std2bpp" "${chars}" "${no_kern}" 2
    make_font_lz4 "${name}" "${ttf_normal}" 13 "XS" "std2bpp" "${chars}" "${no_kern}" 2
    make_font "${name}" "${ttf_normal}" 16 "STD" "std2bpp" "${chars}" 2
    make_font_lz4 "${name}_bold" "${ttf_bold}" 16 "STD" "std2bpp" "${chars}" "${no_kern}" 2
    make_font_lz4 "${name}" "${ttf_normal}" 24 "L" "std2bpp" "${chars}" "${no_kern}" 2
    make_font_lz4 "${name}_bold" "${ttf_bold}" 32 "XL" "std2bpp" "${chars}" "${no_kern}" 2
  fi

  # Small LCD fonts (320x240)
  make_font_lz4 "${name}" "${ttf_normal}" 8 "XXS" "sml" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}" "${ttf_normal}" 10 "XS" "sml" "${chars}" "${no_kern}" 4
  make_font "${name}" "${ttf_normal}" 13 "STD" "sml" "${chars}" 4
  make_font_lz4 "${name}_bold" "${ttf_bold}" 13 "STD" "sml" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}" "${ttf_normal}" 19 "L" "sml" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}_bold" "${ttf_bold}" 25 "XL" "sml" "${chars}" "${no_kern}" 4

  # Large LCD fonts (800x480)
  make_font_lz4 "${name}" "${ttf_normal}" 12 "XXS" "lrg" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}" "${ttf_normal}" 18 "XS" "lrg" "${chars}" "${no_kern}" 4
  make_font "${name}" "${ttf_normal}" 22 "STD" "lrg" "${chars}" 4
  make_font_lz4 "${name}_bold" "${ttf_bold}" 22 "STD" "lrg" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}" "${ttf_normal}" 33 "L" "lrg" "${chars}" "${no_kern}" 4
  make_font_lz4 "${name}_bold" "${ttf_bold}" 44 "XL" "lrg" "${chars}" "${no_kern}" 4
}

# Main execution starts here
main() {
    echo "Starting font generation..."

    # Change to script directory for python and other scripts to work correctly
    cd "${SCRIPT_DIR}"

    # Check dependencies and setup
    check_dependencies
    get_translation_symbols

    # Bootloader fonts
    # echo "Generating bootloader fonts..."
    make_bootloader_font "bl" "Roboto/Roboto-Regular-BL.ttf" 16 "std" # 480x272, 480x320, 320x480
    cp std/lv_font_bl.c std2bpp
    make_bootloader_font "bl" "Roboto/Roboto-Regular-BL.ttf" 14 "sml" # 320x240
    make_bootloader_font "bl" "Roboto/Roboto-Regular-BL.ttf" 24 "lrg" # 800x480

    # LXL fonts (no translation chars) - twice size of L, bold
    # echo "Generating LXL fonts..."
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 48 "LXL" "std" 4
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 48 "LXL" "std2bpp" 2
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 38 "LXL" "sml" 4
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 66 "LXL" "lrg" 4

    # XXL fonts (no translation chars) - twice size of XL, bold
    # echo "Generating XXL fonts..."
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 64 "XXL" "std" 4
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 64 "XXL" "std2bpp" 2
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 50 "XXL" "sml" 4
    make_font_no_sym_no_trans "en_bold" "${LATIN_FONT_BOLD}" 88 "XXL" "lrg" 4

    # Language fonts
    echo "Generating language font sets..."
    make_en_font_set "en"
    make_font_set "tw" "Noto/NotoSansCJKsc-Regular.otf" "Noto/NotoSansCJKsc-Bold.otf" "${TW_SYMBOLS}" "-DNO_KERN"
    make_font_set "cn" "Noto/NotoSansCJKsc-Regular.otf" "Noto/NotoSansCJKsc-Bold.otf" "${CN_SYMBOLS}" "-DNO_KERN"
    make_font_set "jp" "Noto/NotoSansCJKsc-Regular.otf" "Noto/NotoSansCJKsc-Bold.otf" "${JP_SYMBOLS}" ""
    make_font_set "ar" "Noto/NotoSansArabic-Regular.ttf" "Noto/NotoSansArabic-Bold.ttf" "${AR_SYMBOLS}" "-DNO_KERN"
    make_font_set "he" "Arimo/Arimo-Regular.ttf" "Arimo/Arimo-Bold.ttf" "${HE_SYMBOLS}" "-DNO_KERN"
    make_font_set "ru" "Arimo/Arimo-Regular.ttf" "Arimo/Arimo-Bold.ttf" "${RU_SYMBOLS}" ""
    make_font_set "ua" "Arimo/Arimo-Regular.ttf" "Arimo/Arimo-Bold.ttf" "${UA_SYMBOLS}" ""
    make_font_set "ko" "Nanum/NanumBarunpenR.ttf" "Nanum/NanumBarunpenB.ttf" "${KO_SYMBOLS}" "-DNO_KERN"

    # Clean up temporary files
    echo "Cleaning up temporary files..."
    rm -f "${SCRIPT_DIR}/lv_font.inc"
    rm -f "${SCRIPT_DIR}/lz4_font"
    
    echo "Font generation completed successfully!"
}

# Run main function
main "$@"
