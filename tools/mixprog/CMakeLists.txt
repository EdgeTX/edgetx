# Assembles, checks and runs mixer programs, see docs/development/mixer-programs.md
#
#   cmake -S tools/mixprog -B builds/mixprog && cmake --build builds/mixprog

cmake_minimum_required(VERSION 3.13)
project(mixprog CXX)

set(CMAKE_CXX_STANDARD 17)
# This code will also run in the browser
add_compile_options(-fno-exceptions -Wall -Wextra)
set(RADIO_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../radio/src)

add_executable(mixprog main.cpp mixasm.cpp mixlang.cpp
  ${RADIO_SRC_DIR}/mixer_program/mixer_program.cpp)
target_include_directories(mixprog PRIVATE ${RADIO_SRC_DIR})

# Coverage-guided fuzzing. This needs a clang with libFuzzer, which Apple's does
# not have. On macOS 26, the address sanitizer of clang 19 hangs; 22 works.
#
#   cmake -S tools/mixprog -B builds/mixprog-fuzz -DFUZZ=ON \
#     -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm@22/bin/clang++
#   cmake --build builds/mixprog-fuzz
#   builds/mixprog-fuzz/fuzz_text -max_total_time=60 <corpus> tools/mixprog/examples
option(FUZZ "Build the fuzz targets" OFF)
if(FUZZ)
  foreach(TARGET fuzz_image fuzz_text fuzz_language)
    add_executable(${TARGET} fuzz.cpp mixasm.cpp mixlang.cpp
      ${RADIO_SRC_DIR}/mixer_program/mixer_program.cpp)
    target_include_directories(${TARGET} PRIVATE ${RADIO_SRC_DIR})
    target_compile_options(${TARGET} PRIVATE -g -O1
      -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all)
    target_link_options(${TARGET} PRIVATE
      -fsanitize=fuzzer,address,undefined)
  endforeach()
  target_compile_definitions(fuzz_text PRIVATE FUZZ_TEXT)
  target_compile_definitions(fuzz_language PRIVATE FUZZ_TEXT FUZZ_LANGUAGE)
endif()
