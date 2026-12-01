
cmake_minimum_required(VERSION 3.13)
project(EdgeTX)

set(VERSION_MAJOR "2")
set(VERSION_MINOR "12")
set(VERSION_REVISION "6")
set(CODENAME "Queen Anne's Revenge")
string(TIMESTAMP BUILD_YEAR "%Y")

if(MINGW OR WIN32)
  set(CMAKE_OBJECT_PATH_MAX 200)
endif()

if(DEFINED ENV{EDGETX_VERSION_TAG})
  set(VERSION_TAG "$ENV{EDGETX_VERSION_TAG}")
else()
  if(DEFINED ENV{EDGETX_VERSION_PREFIX})
    set(VERSION_PREFIX "$ENV{EDGETX_VERSION_PREFIX}-")
  else()
    set(VERSION_PREFIX "pre-") # Default prefix for when not tagged
  endif()
  if(DEFINED ENV{EDGETX_VERSION_SUFFIX})
    set(VERSION_SUFFIX "-$ENV{EDGETX_VERSION_SUFFIX}")
  else()
    set(VERSION_SUFFIX "-selfbuild") # Default suffix for when not in automated build environments
  endif()
endif()

set(VERSION_FAMILY ${VERSION_MAJOR}.${VERSION_MINOR})
set(VERSION ${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_REVISION})

# rs-dfu release used by Companion (cmake/FetchRsDfu.cmake)
set(RS_DFU_VERSION "v0.7.3")

option(EdgeTX_SUPERBUILD "Cross-compile EdgeTX for each toolchain" ON)
include(ExternalProject)

if(EdgeTX_SUPERBUILD)
  # Fetch all command line args into CMAKE_ARGS
  # Since CMake 4.4 these built-ins get their own help string even when set on the
  # command line, so a typed -DVAR:TYPE=value is no longer marked as "No help...".
  # Forward them whenever they are in the cache (as CMake 4.3 and earlier did).
  set(ALWAYS_FORWARD_VARS
    BUILD_SHARED_LIBS
    CMAKE_INSTALL_PREFIX
    CMAKE_NO_SYSTEM_FROM_IMPORTED
    CMAKE_POSITION_INDEPENDENT_CODE
    CMAKE_PREFIX_PATH
    CMAKE_VERBOSE_MAKEFILE
  )
  get_cmake_property(CACHE_VARS CACHE_VARIABLES)
  foreach(CACHE_VAR ${CACHE_VARS})
    get_property(CACHE_VAR_HELPSTRING CACHE ${CACHE_VAR} PROPERTY HELPSTRING)
    get_property(CACHE_VAR_TYPE CACHE ${CACHE_VAR} PROPERTY TYPE)
    # Untyped -D values are UNINITIALIZED. Check that as well as the help string,
    # because CMake gives some built-in variables their own help string.
    if(CACHE_VAR_HELPSTRING STREQUAL "No help, variable specified on the command line."
       OR CACHE_VAR_TYPE STREQUAL "UNINITIALIZED"
       OR CACHE_VAR IN_LIST ALWAYS_FORWARD_VARS)
      if(CACHE_VAR_TYPE STREQUAL "UNINITIALIZED")
        set(CACHE_VAR_TYPE)
      else()
        set(CACHE_VAR_TYPE :${CACHE_VAR_TYPE})
      endif()
      # Escape CMake's ';' so a multi-path value (CMAKE_PREFIX_PATH) stays one argument
      # instead of splitting; LIST_SEPARATOR below restores it.
      string(REPLACE ";" "|" CACHE_VAR_VALUE "${${CACHE_VAR}}")
      list(APPEND CMAKE_ARGS "-D${CACHE_VAR}${CACHE_VAR_TYPE}=${CACHE_VAR_VALUE}")
    endif()
  endforeach()
  message("-- CMAKE_ARGS: ${CMAKE_ARGS}")
  message("-- CMAKE_BUILD_TYPE: ${CMAKE_BUILD_TYPE}")

  # Darwin-Initialize.cmake rewrites CMAKE_OSX_DEPLOYMENT_TARGET's helpstring, so the loop
  # above never forwards it - pass it explicitly or sub-builds get the SDK default (#7732).
  set(EDGETX_EP_CACHE_ARGS)
  if(APPLE AND CMAKE_OSX_DEPLOYMENT_TARGET)
    list(APPEND EDGETX_EP_CACHE_ARGS
      -DCMAKE_OSX_DEPLOYMENT_TARGET:STRING=${CMAKE_OSX_DEPLOYMENT_TARGET})
  endif()

  # Add explicit targets for triggering cmake in the external projects
  set_property(DIRECTORY PROPERTY EP_STEP_TARGETS configure clean)

  # Native targets
  ExternalProject_Add(native
    SOURCE_DIR ${CMAKE_SOURCE_DIR}
    BINARY_DIR ${CMAKE_BINARY_DIR}/native
    LIST_SEPARATOR |
    CMAKE_ARGS ${CMAKE_ARGS} -Wno-dev -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    CMAKE_CACHE_ARGS
      ${EDGETX_EP_CACHE_ARGS}
      -DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_SOURCE_DIR}/cmake/toolchain/native.cmake
      -DEdgeTX_SUPERBUILD:BOOL=0
      -DNATIVE_BUILD:BOOL=1
    INSTALL_COMMAND  ""
    EXCLUDE_FROM_ALL TRUE
    )

  # ARM targets
  ExternalProject_Add(arm-none-eabi
    SOURCE_DIR ${CMAKE_SOURCE_DIR}
    BINARY_DIR ${CMAKE_BINARY_DIR}/arm-none-eabi
    LIST_SEPARATOR |
    CMAKE_ARGS ${CMAKE_ARGS} -Wno-dev -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    CMAKE_CACHE_ARGS
      -DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_SOURCE_DIR}/cmake/toolchain/arm-none-eabi.cmake
      -DEdgeTX_SUPERBUILD:BOOL=0
      -DNATIVE_BUILD:BOOL=0
    INSTALL_COMMAND  ""
    EXCLUDE_FROM_ALL TRUE
  )

  add_custom_target(configure
    DEPENDS native-configure arm-none-eabi-configure)

  add_custom_target(libsimulator
    COMMAND ${CMAKE_COMMAND} --build native --target libsimulator
    DEPENDS native-configure
  )

  add_custom_target(simulator
    COMMAND ${CMAKE_COMMAND} --build native --target simulator
    DEPENDS native-configure
  )

  add_custom_target(simu
    COMMAND ${CMAKE_COMMAND} --build native --target simu
    DEPENDS native-configure
  )

  add_custom_target(companion
    COMMAND ${CMAKE_COMMAND} --build native --target companion
    DEPENDS native-configure
  )

  add_custom_target(gtests-radio
    COMMAND ${CMAKE_COMMAND} --build native --target gtests-radio
    DEPENDS native-configure
  )

  add_custom_target(tests-radio
    COMMAND ${CMAKE_COMMAND} --build native --target tests-radio
    DEPENDS native-configure
  )

  add_custom_target(bootloader
    COMMAND ${CMAKE_COMMAND} --build arm-none-eabi --target bootloader
    DEPENDS arm-none-eabi-configure
  )

  add_custom_target(firmware
    COMMAND ${CMAKE_COMMAND} --build arm-none-eabi --target firmware
    DEPENDS arm-none-eabi-configure
  )

  add_custom_target(firmware-size
    COMMAND ${CMAKE_COMMAND} --build arm-none-eabi --target firmware-size
    DEPENDS arm-none-eabi-configure
  )

  # Quit cmake at this point
  return()
endif()

enable_language(ASM)

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${PROJECT_SOURCE_DIR}/cmake)
include(GenericDefinitions)

if (VERSION_TAG)
  message(STATUS "EdgeTX ${VERSION_TAG} @ ${GIT_STR}")
else()
  message(STATUS "EdgeTX ${VERSION_PREFIX}${VERSION}${VERSION_SUFFIX} @ ${GIT_STR}")
endif()

if(NATIVE_BUILD)
  include(NativeTargets)
else()
  # Prevent CMake warnings
  set(IGNORE "${LIBUSB1_ROOT_DIR}" "${OPENSSL_ROOT_DIR}")
endif()

add_subdirectory(${RADIO_SRC_DIR})
