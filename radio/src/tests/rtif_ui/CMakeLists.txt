# Tests of the UI role, which run it as a program without a window. "run.sh ui"
# in tests/rtif builds and runs them.

include(GoogleTest)

# rotable_findentry() reads 4 bytes of a name, wherever it is and also if it is
# shorter
set_source_files_properties(${RADIO_SRC_DIR}/thirdparty/Lua/src/ltable.c
  TARGET_DIRECTORY radiolib_native
  PROPERTIES COMPILE_OPTIONS -fno-sanitize=all)

# The base class of ModuleSubTypeChoice calls it before its own constructor
set_source_files_properties(
  ${RADIO_SRC_DIR}/gui/colorlcd/module/module_setup.cpp
  TARGET_DIRECTORY radiolib_native
  PROPERTIES COMPILE_OPTIONS -fno-sanitize=vptr)

# It reads the global variables and trims of a packed struct through a pointer
set_source_files_properties(
  ${RADIO_SRC_DIR}/storage/yaml/yaml_datastructs.cpp
  TARGET_DIRECTORY radiolib_native
  PROPERTIES COMPILE_OPTIONS -fno-sanitize=alignment)

# The RT of these tests has a USB joystick
target_compile_definitions(radiolib_native PRIVATE RT_USB_JOYSTICK)

# The tasks and the clock come from os_stepped.cpp
set(UI_OBJECTS $<TARGET_OBJECTS:radiolib_native> $<TARGET_OBJECTS:simu_drivers>)
set(UI_OBJECTS $<FILTER:${UI_OBJECTS},EXCLUDE,/os/[a-z]+_native\\.>)

add_executable(ui-tests EXCLUDE_FROM_ALL
  ${RADIO_SRC_DIR}/tests/rt_host/os_stepped.cpp
  compare_models.cpp
  test_ui_compare.cpp
  test_ui_end.cpp
  test_ui_events.cpp
  test_ui_files.cpp
  test_ui_joystick.cpp
  test_ui_live.cpp
  test_ui_lost.cpp
  test_ui_lua.cpp
  test_ui_luamix.cpp
  test_ui_mirror.cpp
  test_ui_model.cpp
  test_ui_multi.cpp
  test_ui_owned.cpp
  test_ui_requests.cpp
  test_ui_rt.cpp
  test_ui_start.cpp
  test_ui_store.cpp
  test_ui_sync.cpp
  test_ui_texts.cpp
  test_ui_warnings.cpp
  ui_program.cpp
  ui_sounds.cpp
  ${UI_OBJECTS}
)

# With the RT firmware of another build, see "run.sh other"
add_executable(ui-other-build EXCLUDE_FROM_ALL
  ${RADIO_SRC_DIR}/tests/rt_host/os_stepped.cpp
  test_other_build.cpp
  ui_program.cpp
  ui_sounds.cpp
  ${UI_OBJECTS}
)

foreach(TARGET ui-tests ui-other-build)
  add_dependencies(${TARGET} radiolib_native simu_drivers)
  target_compile_definitions(${TARGET} PRIVATE
    SIMU NATIVE_THREADS TIMER_TASK_PRIO=3 TASK_STACK_SIZE=8*1024*1024
    RTIF_UI_SETTINGS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/settings")
  target_link_libraries(${TARGET} gtest_main)
  target_link_options(${TARGET} PRIVATE -Wl,--wrap=_Z10audioEventj
    -Wl,--wrap=_Z14audioTrimPressi -Wl,--wrap=fsync
    -Wl,--wrap=_Z8readKeysv)
endforeach()

# For targets/ax12/tests/test_rt_update.py
if(RT_IMAGE)
  add_executable(ui-console EXCLUDE_FROM_ALL
    ui_console.cpp
    $<TARGET_OBJECTS:radiolib_native>
    $<TARGET_OBJECTS:simu_drivers>
  )
  add_dependencies(ui-console radiolib_native simu_drivers)
  target_compile_definitions(ui-console PRIVATE SIMU NATIVE_THREADS)
  target_link_options(ui-console PRIVATE -Wl,--wrap=fsync)
endif()

# The program can only start once, so each test has its own process
enable_testing()
gtest_discover_tests(ui-tests DISCOVERY_MODE PRE_TEST)
