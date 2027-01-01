# EdgeTX code generation and check helpers.
#
# The codegen recipes wrap existing scripts that regenerate files COMMITTED to
# git. After running one, review and commit the result. The check recipes are
# read-only and mirror what CI runs; they regenerate nothing.
#
# Both run on the host and need the tools installed locally. The docker-
# variants run the same scripts in the dev container instead, which already has
# them. CI uses the host recipes, as its jobs run in that image.

IMAGE := "ghcr.io/edgetx/edgetx-dev:latest"

# --user keeps generated files owned by the invoking user rather than root
_docker := 'docker run --rm --user "$(id -u):$(id -g)" -v "$PWD":/src -w /src ' + IMAGE

# Show available recipes
default:
    @just --list

# Needs: lv_font_conv (npm), python3, gcc, and the lvgl submodule checked out.
[doc('Regenerate the LVGL fonts (radio/src/fonts/lvgl/{std,sml,lrg,xlg}/lv_font_*.c)')]
[group('codegen')]
gen-fonts:
    radio/src/fonts/lvgl/make_fonts.sh

# Needs: a C++ compiler, plus the 19 system locales listed at the top of
# tools/cfn_sorter.sh (apt install locales && locale-gen ...).
[doc('Regenerate the custom-function sort order (radio/src/cfn_sort.cpp)')]
[group('codegen')]
cfn-sort:
    tools/cfn_sorter.sh

# FLAVOR is a semicolon-separated target list; empty uses the script's default.
# Uses build/gen-yaml as scratch space (other build/ trees are left alone),
# and needs the libclang version from the edgetx-dev container.
[doc('Regenerate the YAML parsers (radio/src/storage/yaml/yaml_datastructs_*.cpp)')]
[group('codegen')]
gen-yaml FLAVOR='':
    FLAVOR="{{ FLAVOR }}" tools/generate-yaml.sh

# Uses build/gen-rt-image as scratch space, and needs the libclang version from
# the edgetx-dev container.
[doc('Regenerate the checks of the RT image (radio/src/rtif/rt_image_gen.inc)')]
[group('codegen')]
gen-rt-image:
    tools/generate-rt-image.sh

# Needs: node. Which radios are included comes from fw.json, so this only
# picks up a new target once it is listed there.
[doc('Regenerate the web simulator radio list (web/public/radios.json)')]
[group('codegen')]
gen-radios:
    node web/scripts/gen-radios-json.js

# Needs: m4.
[doc('Regenerate the simulator string list (radio/src/translations/sim_string_list.h)')]
[group('codegen')]
gen-simstr:
    m4 radio/src/translations/simstr.m4 radio/src/translations/string_list.h > radio/src/translations/sim_string_list.h

# Needs: rsvg-convert 2.52.5 exactly (librsvg2-bin in the jammy based dev
# container; convert-gfx.py refuses other versions) and the pillow and rich
# Python packages.
[doc('Regenerate the colorlcd icon PNGs (radio/src/bitmaps/{320x240,480x272,800x480,1280x720})')]
[group('codegen')]
gen-icons:
    python3 tools/convert-gfx.py make all

[doc('Regenerate the YAML parsers, RT image, LVGL fonts, cfn sort order, radio list, simulator string list and icons')]
[group('codegen')]
codegen: gen-fonts cfn-sort gen-yaml gen-rt-image gen-radios gen-simstr gen-icons

# Needs: python3 only.
[doc('Check every referenced RADIO_* macro can be defined')]
[group('checks')]
check-radio-macros:
    python3 tools/check_radio_macros.py

# Needs: the Python packages in pyproject.toml (uv pip install . / pip install .).
[doc('Validate the hw_defs JSON and that every template renders for every board')]
[group('checks')]
check-hw-defs:
    cd radio/util/hw_defs && python3 json_validator.py ../../src/boards/hw_defs
    cd radio/util/hw_defs && python3 test_templates.py ../../src/boards/hw_defs

# Needs: the pillow and rich Python packages and git; not rsvg-convert, as the
# hashes are computed for the pinned version without running it.
[doc('Check the colorlcd icon PNGs are up to date with their SVG sources')]
[group('checks')]
check-icons:
    python3 tools/convert-gfx.py status --check

[doc('Run the RADIO_* macro, hw_defs and icon checks')]
[group('checks')]
check: check-radio-macros check-hw-defs check-icons

[doc('Regenerate the LVGL fonts in the dev container')]
[group('codegen (docker)')]
docker-gen-fonts:
    {{ _docker }} radio/src/fonts/lvgl/make_fonts.sh

[doc('Regenerate the custom-function sort order in the dev container')]
[group('codegen (docker)')]
docker-cfn-sort:
    {{ _docker }} tools/cfn_sorter.sh

# Uses its own FetchContent cache: the default one is inside the repo, so it
# would be shared with host builds and their CMake state is not portable here.
[doc('Regenerate the YAML parsers in the dev container')]
[group('codegen (docker)')]
docker-gen-yaml FLAVOR='':
    {{ _docker }} env FLAVOR="{{ FLAVOR }}" \
        FETCHCONTENT_BASE_DIR=/src/.cache/fetchcontent-docker \
        tools/generate-yaml.sh

# FetchContent cache: see docker-gen-yaml
[doc('Regenerate the checks of the RT image in the dev container')]
[group('codegen (docker)')]
docker-gen-rt-image:
    {{ _docker }} env FETCHCONTENT_BASE_DIR=/src/.cache/fetchcontent-docker \
        tools/generate-rt-image.sh

[doc('Regenerate the web simulator radio list in the dev container')]
[group('codegen (docker)')]
docker-gen-radios:
    {{ _docker }} node web/scripts/gen-radios-json.js

[doc('Regenerate the simulator string list in the dev container')]
[group('codegen (docker)')]
docker-gen-simstr:
    {{ _docker }} m4 radio/src/translations/simstr.m4 radio/src/translations/string_list.h > radio/src/translations/sim_string_list.h

[doc('Regenerate the colorlcd icon PNGs in the dev container')]
[group('codegen (docker)')]
docker-gen-icons:
    {{ _docker }} python3 tools/convert-gfx.py make all

[doc('Regenerate everything in the dev container')]
[group('codegen (docker)')]
docker-codegen: docker-gen-fonts docker-cfn-sort docker-gen-yaml docker-gen-rt-image docker-gen-radios docker-gen-simstr docker-gen-icons

[doc('Run the checks in the dev container')]
[group('checks (docker)')]
docker-check:
    {{ _docker }} python3 tools/check_radio_macros.py
    {{ _docker }} sh -c 'cd radio/util/hw_defs && python3 json_validator.py ../../src/boards/hw_defs'
    {{ _docker }} sh -c 'cd radio/util/hw_defs && python3 test_templates.py ../../src/boards/hw_defs'
    {{ _docker }} python3 tools/convert-gfx.py status --check
