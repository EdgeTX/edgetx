find_package(Git)

# Flag that silences author (formerly "dev") warnings in sub-builds. CMake 4.4
# deprecated -Wno-dev in favour of -Wno-author, which older versions accept but
# ignore, so the flag has to follow the running CMake version.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.4)
  set(NO_AUTHOR_WARNINGS_FLAG -Wno-author)
else()
  set(NO_AUTHOR_WARNINGS_FLAG -Wno-dev)
endif()

macro(git_id RESULT)
  set(${RESULT} 0)
  if (GIT_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" "--git-dir=${PROJECT_SOURCE_DIR}/.git" "rev-parse" "--short=8" "HEAD" OUTPUT_VARIABLE proc_out ERROR_VARIABLE proc_err)
    if(proc_err)
      message(WARNING "Git failed with error: ${proc_err}")
    else()
      string(REGEX REPLACE "(.*)\n" "\\1" ${RESULT} ${proc_out})
    endif()
  elseif(NOT GIT_FOUND)
    message(WARNING "Git executable not found, revision number not available.")
  else()
    message(STATUS "Git repository not found, revision number not available.")
  endif()
endmacro(git_id)


macro(PrintTargetReport targetName)
  if(CMAKE_CXX_COMPILER MATCHES "/(clang-)?cl\\.exe$")
    set(cpp_version ${CMAKE_CXX_COMPILER_VERSION})
  else()
    execute_process(COMMAND ${CMAKE_CXX_COMPILER} -dumpversion OUTPUT_VARIABLE cpp_version)
  endif()
  if(cpp_version)
    string(STRIP "v${cpp_version}" cpp_version)
  else()
    set(cpp_version "WARNING: COMPILER NOT FOUND!")
  endif()
  message("TARGET ${targetName}: cpp compiler ${CMAKE_CXX_COMPILER} ${cpp_version}")

  if(VERBOSE_CMAKELISTS)
    get_directory_property(DirOpts COMPILE_OPTIONS)
    get_directory_property(DirDefs COMPILE_DEFINITIONS)
    string(REPLACE ";" " " DirOpts "${DirOpts}")
    string(REPLACE ";" "; " DirDefs "${DirDefs}")
    string(TOUPPER "${CMAKE_BUILD_TYPE}" build_type)
    message("\twith cpp flags: ${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${build_type}} ${DirOpts}")
    message("\twith link flags: ${CMAKE_EXE_LINKER_FLAGS}")
    message("\twith defs: ${DirDefs}")
    message("--------------")
  endif()
endmacro(PrintTargetReport)

function(AddCompilerFlags output)
  get_property(flags DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY COMPILE_DEFINITIONS)
  foreach(flag ${flags})
    set(ARGS ${ARGS} -D${flag})
  endforeach()

  get_property(dirs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY INCLUDE_DIRECTORIES)
  foreach(dir ${dirs})
    set(ARGS ${ARGS} -I${dir})
  endforeach()

  # Add hotfix for arm64

  set(${output} ${${output}} ${ARGS} PARENT_SCOPE)
endfunction()

function(GenerateDatacopy source output)

  set(GEN_DATACOPY ${RADIO_DIRECTORY}/util/generate_datacopy.py)
  set(GEN_DATACOPY_DEPEND
    ${CMAKE_CURRENT_SOURCE_DIR}/${source} ${GEN_DATACOPY}
    ${CMAKE_CURRENT_BINARY_DIR}/hal_settings.h)

  # Fetch defines / include directories in use
  AddCompilerFlags(GEN_DATACOPY_ARGS)

  # Hack to get rid of warnings in StdPeriph lib

  set(GEN_DATACOPY_ARGS
    # source file MUST be the first argument
    ${CMAKE_CURRENT_SOURCE_DIR}/${source}
    -DBACKUP ${GEN_DATACOPY_ARGS} ${SYSROOT_ARG})

  set(GEN_DATACOPY_CMD
    ${PYTHON_EXECUTABLE} ${GEN_DATACOPY} ${GEN_DATACOPY_ARGS})

  add_custom_command(
    OUTPUT ${output}
    COMMAND ${GEN_DATACOPY_CMD} > ${output}
    DEPENDS ${GEN_DATACOPY_DEPEND} ${CMAKE_BINARY_DIR}/CMakeCache.txt
    )
endfunction()

function(AddHardwareDefTarget output)

  AddCompilerFlags(HW_DEF_ARGS)

  set(HW_DEF_SRC ${RADIO_DIRECTORY}/src/targets/${TARGET_DIR}/hal.h)

  # hal.h includes headers generated into the binary dir (hal_settings.h,
  # hal_pwm_sticks.h), which is not yet an include directory at this point
  set(HW_DEF_GENERATED
    ${CMAKE_CURRENT_BINARY_DIR}/hal_settings.h
    ${CMAKE_CURRENT_BINARY_DIR}/hal_pwm_sticks.h)
  set(HW_DEF_ARGS ${HW_DEF_ARGS} -I${CMAKE_CURRENT_BINARY_DIR})

  separate_arguments(flags UNIX_COMMAND ${CMAKE_CXX_FLAGS})
  foreach(flag ${flags})
    set(HW_DEF_ARGS ${HW_DEF_ARGS} ${flag})
  endforeach()

  set(GEN_HW_DEFS ${CMAKE_CXX_COMPILER} ${HW_DEF_ARGS} -x c++-header -E -dM ${HW_DEF_SRC})

  add_custom_command(OUTPUT ${output}.h
    COMMAND ${GEN_HW_DEFS} > ${output}.h
    DEPENDS ${HW_DEF_SRC} ${HW_DEF_GENERATED}
  )
endfunction()

function(AddHWGenTarget input template output)

  # Script
  set(GEN_JSON ${PYTHON_EXECUTABLE} ${RADIO_DIRECTORY}/util/hw_defs/generate_hw_def.py)

  # Inputs
  set(INPUT_JSON ${RADIO_SRC_DIR}/boards/hw_defs/${input})
  set(TEMPLATE ${RADIO_DIRECTORY}/util/hw_defs/${template}.jinja)
  set(GEN_PY_DEPS
    ${RADIO_DIRECTORY}/util/hw_defs/generator.py
    ${RADIO_DIRECTORY}/util/hw_defs/legacy_names.py
  )

  # Command
  set(GEN_JSON ${GEN_JSON} -t ${TEMPLATE} -T ${FLAVOUR} ${INPUT_JSON})

  add_custom_command(OUTPUT ${output}
    COMMAND ${GEN_JSON} > ${output}
    DEPENDS ${INPUT_JSON} ${TEMPLATE} ${GEN_PY_DEPS} ${CMAKE_BINARY_DIR}/CMakeCache.txt
  )

  add_custom_target(${template} DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/${output})
endfunction()

macro(AddHeadersSources)
  foreach(name
    ${${PROJECT_NAME}_NAMES})

    set(${PROJECT_NAME}_SRCS
      ${${PROJECT_NAME}_SRCS}
      ${name}.cpp
    )

    set(${PROJECT_NAME}_HDRS
      ${${PROJECT_NAME}_HDRS}
      ${name}.h
    )
  endforeach()
endmacro()

# Collect all user-specified command-line cache variables into a list
# suitable for forwarding to ExternalProject or sub-project cmake invocations.
# Optional EXCLUDE parameter: regex to skip matching variable names.
#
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
function(CollectCommandLineArgs out_var)
  cmake_parse_arguments(_cla "" "EXCLUDE" "" ${ARGN})
  set(_args "")
  get_cmake_property(_cache_vars CACHE_VARIABLES)
  foreach(_var ${_cache_vars})
    if(_cla_EXCLUDE AND _var MATCHES "${_cla_EXCLUDE}")
      continue()
    endif()
    get_property(_help CACHE ${_var} PROPERTY HELPSTRING)
    get_property(_type CACHE ${_var} PROPERTY TYPE)
    # Untyped -D values are UNINITIALIZED. Check that as well as the help string,
    # because CMake gives some built-in variables (e.g. CMAKE_PREFIX_PATH) their
    # own help string even when they are set on the command line. Typed built-ins
    # fail both checks, so those in ALWAYS_FORWARD_VARS are forwarded by name.
    if(_help STREQUAL "No help, variable specified on the command line."
       OR _type STREQUAL "UNINITIALIZED"
       OR _var IN_LIST ALWAYS_FORWARD_VARS)
      if(_type STREQUAL "UNINITIALIZED")
        set(_type)
      else()
        set(_type :${_type})
      endif()
      # Escape CMake's ';' so a multi-path value (CMAKE_PREFIX_PATH) stays one argument
      # instead of splitting; callers pair this with LIST_SEPARATOR | to restore it.
      string(REPLACE ";" "|" _value "${${_var}}")
      list(APPEND _args "-D${_var}${_type}=${_value}")
    endif()
  endforeach()
  set(${out_var} ${_args} PARENT_SCOPE)
endfunction()
