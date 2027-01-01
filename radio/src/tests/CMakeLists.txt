if(SPLIT_PROFILE)
  add_subdirectory(reference)
endif()

add_library(gtests-radio-lib STATIC EXCLUDE_FROM_ALL
  ${googletest_SOURCE_DIR}/googletest/src/gtest-all.cc
)
target_include_directories(gtests-radio-lib SYSTEM PRIVATE
  ${googletest_SOURCE_DIR}/googletest
)

set(TESTS_PATH ${RADIO_SRC_DIR}/tests)
set(TESTS_BUILD_PATH ${CMAKE_CURRENT_BINARY_DIR})
configure_file(${RADIO_SRC_DIR}/tests/location.h.in ${CMAKE_CURRENT_BINARY_DIR}/location.h @ONLY)
include_directories(${CMAKE_CURRENT_BINARY_DIR})

# AppleClang >=17 ASan hangs at startup on recent macOS (e.g. "Tahoe").
set(TESTS_ASAN_DEFAULT ON)
if(APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND
   CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 17.0)
  message(WARNING "Disabling ASan for gtests-radio: AppleClang "
    "${CMAKE_CXX_COMPILER_VERSION} is known to hang at startup on this "
    "platform. Pass -DTESTS_ASAN=ON to force it back on, e.g. with a "
    "non-Apple clang.")
  set(TESTS_ASAN_DEFAULT OFF)
endif()
option(TESTS_ASAN "Enable AddressSanitizer for gtests-radio" ${TESTS_ASAN_DEFAULT})

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS_DEBUG} -O0")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS_DEBUG} -O0 ${WARNING_FLAGS}")
if(TESTS_ASAN)
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fsanitize=address")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address")
endif()

file(GLOB TEST_SRC_FILES ${RADIO_SRC_DIR}/tests/*.cpp
  CONFIGURE_DEPENDS "${RADIO_SRC_DIR}/tests/*.cpp")

# Needs only the headers of SDL
if(TARGET SDL2::SDL2)
  set_source_files_properties(simu_display.cpp PROPERTIES INCLUDE_DIRECTORIES
    "$<TARGET_PROPERTY:SDL2::SDL2,INTERFACE_INCLUDE_DIRECTORIES>")
else()
  list(FILTER TEST_SRC_FILES EXCLUDE REGEX "/simu_display\\.cpp$")
endif()

# The firmware's printf and strtof, under their own names (the simulator
# and the rest of the tests use the host C library)
set(FIRMWARE_FLOAT_SRC
  ${RADIO_SRC_DIR}/thirdparty/printf/printf.c
  ${RADIO_SRC_DIR}/thirdparty/printf/strtof.c
)
set_source_files_properties(${FIRMWARE_FLOAT_SRC} PROPERTIES
  COMPILE_DEFINITIONS "PRINTF_INCLUDE_CONFIG_H=1;PRINTF_ALIAS_STANDARD_FUNCTION_NAMES_HARD=0"
  INCLUDE_DIRECTORIES ${RADIO_SRC_DIR}/thirdparty
)

set(TEST_SRC_FILES ${TEST_SRC_FILES}
  ${SIMU_SRC}
  ${FIRMWARE_FLOAT_SRC}
)

add_executable(gtests-radio EXCLUDE_FROM_ALL
  ${TEST_SRC_FILES}
)
target_compile_options(gtests-radio PRIVATE ${SIMU_SRC_OPTIONS})

target_link_libraries(gtests-radio gtests-radio-lib)
message(STATUS "Added optional gtests target")
