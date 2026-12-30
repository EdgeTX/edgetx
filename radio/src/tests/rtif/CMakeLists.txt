# Host tests of the RT/UI wire protocol core. This is a separate project: it
# links nothing but the core files and crc.cpp, which shows that the core does
# not depend on the rest of the firmware. It needs no submodules.
#
# run.sh builds and runs the tests, the coverage report and the fuzz targets.

cmake_minimum_required(VERSION 3.16)
project(rtif-tests CXX)

option(RTIF_COVERAGE "Build the tests for a coverage report (clang)" OFF)
option(RTIF_FUZZERS "Also build the libFuzzer targets (clang)" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

get_filename_component(RADIO_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)

include(${RADIO_SRC_DIR}/../../cmake/FetchGtest.cmake)

enable_testing()

set(CORE_SRC
  ${RADIO_SRC_DIR}/crc.cpp
  ${RADIO_SRC_DIR}/rtif/rtif_frame.cpp
  ${RADIO_SRC_DIR}/rtif/rtif_link.cpp
  ${RADIO_SRC_DIR}/rtif/rtif_proto.cpp
)
if(RTIF_COVERAGE)
  set(INSTRUMENT -O0 -fprofile-instr-generate -fcoverage-mapping)
else()
  set(INSTRUMENT -O1 -fsanitize=address,undefined -fno-sanitize-recover=all)
endif()

add_executable(rtif-tests
  ${CORE_SRC}
  fuzz_frames.cpp
  fuzz_stream.cpp
  test_files.cpp
  test_frame.cpp
  test_link.cpp
  test_linkem.cpp
  test_proto.cpp
  test_rel.cpp
  test_ui_link.cpp
  ${RADIO_SRC_DIR}/rtif/ui/rtif_ui_link.cpp
)
target_include_directories(rtif-tests PRIVATE ${RADIO_SRC_DIR})
target_compile_definitions(rtif-tests PRIVATE
  RTIF_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(rtif-tests PRIVATE -Wall -Wextra -Werror ${INSTRUMENT})
target_link_options(rtif-tests PRIVATE ${INSTRUMENT})
target_link_libraries(rtif-tests gtest_main)
add_test(NAME rtif-tests COMMAND rtif-tests)

# Tests of the RT firmware, which runs as a program of its own. "run.sh rt"
# builds both and passes the build directory of the program in RT_HOST_DIR. The
# scheduler of that program is tested here directly.
add_executable(rtif-rt-tests EXCLUDE_FROM_ALL
  ${CORE_SRC}
  ../rt_host/os_stepped.cpp
  test_rt_afhds3.cpp
  test_rt_ax12.cpp
  test_rt_cmd.cpp
  test_rt_commit.cpp
  test_rt_confirm.cpp
  test_rt_events.cpp
  test_rt_functions.cpp
  test_rt_joystick.cpp
  test_rt_link.cpp
  test_rt_load.cpp
  test_rt_lua.cpp
  test_rt_modules.cpp
  test_rt_multi.cpp
  test_rt_owned.cpp
  test_rt_patch.cpp
  test_rt_port.cpp
  test_rt_random.cpp
  test_rt_restart.cpp
  test_rt_start.cpp
  test_rt_startup.cpp
  test_rt_state.cpp
  test_rt_states.cpp
  test_rt_stepped.cpp
  test_rt_switch.cpp
  test_rt_telem.cpp
  test_rt_tunnel.cpp
)

# With the RT firmware of another build, see "run.sh other"
add_executable(rtif-other-build EXCLUDE_FROM_ALL
  ${CORE_SRC}
  test_other_build.cpp
)

foreach(TARGET rtif-rt-tests rtif-other-build)
  target_include_directories(${TARGET} PRIVATE ${RADIO_SRC_DIR}
    ${RT_HOST_DIR}/radio/src) # rtif_build_id.h
  target_compile_definitions(${TARGET} PRIVATE
    RTIF_ROLE_RT SIMU NATIVE_THREADS)
  target_compile_options(${TARGET} PRIVATE -Wall -Wextra -Werror ${INSTRUMENT})
  target_link_options(${TARGET} PRIVATE ${INSTRUMENT})
  target_link_libraries(${TARGET} gtest_main)
endforeach()

if(RTIF_FUZZERS)
  foreach(TARGET fuzz_stream fuzz_frames)
    add_executable(${TARGET} ${CORE_SRC} ${TARGET}.cpp)
    target_include_directories(${TARGET} PRIVATE ${RADIO_SRC_DIR})
    target_compile_definitions(${TARGET} PRIVATE RTIF_FUZZER)
    target_compile_options(${TARGET} PRIVATE -Wall -Wextra -Werror
      ${INSTRUMENT} -fsanitize=fuzzer)
    target_link_options(${TARGET} PRIVATE ${INSTRUMENT} -fsanitize=fuzzer)
  endforeach()
endif()
