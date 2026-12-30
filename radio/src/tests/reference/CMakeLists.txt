# EdgeTX without a split as a program for the comparisons in tests/rtif_ui, see
# main.cpp. It has the data layout and the scheduler of the split roles.

# Calibration of the inputs and debouncing of the keys as on a radio. The
# simulator and the unit tests are built without them, so this program has its
# own objects of these sources. It does not link for boards with FLYSKY_GIMBAL,
# because their driver is not in a native build.
set(SOURCES_AS_ON_A_RADIO
  ${RADIO_SRC_DIR}/hal/adc_driver.cpp ${RADIO_SRC_DIR}/keys.cpp)
set_source_files_properties(${SOURCES_AS_ON_A_RADIO}
  PROPERTIES COMPILE_OPTIONS -USIMU)

# The tasks and the clock come from os_stepped.cpp and step_io.cpp, the modules
# from module_emu.cpp
set(REFERENCE_OBJECTS
  $<TARGET_OBJECTS:radiolib_native> $<TARGET_OBJECTS:simu_drivers>)
set(REPLACED "os/[a-z]+_native|mixer_scheduler|module_drivers|timers_driver")
string(APPEND REPLACED "|hal/adc_driver|keys")
set(REFERENCE_OBJECTS
  $<FILTER:${REFERENCE_OBJECTS},EXCLUDE,/\(${REPLACED}\)\\.>)

add_executable(reference EXCLUDE_FROM_ALL
  main.cpp
  ${RADIO_SRC_DIR}/tests/mixer.cpp
  ${RADIO_SRC_DIR}/tests/rt_host/module_emu.cpp
  ${RADIO_SRC_DIR}/tests/rt_host/os_stepped.cpp
  ${RADIO_SRC_DIR}/tests/rt_host/step_io.cpp
  ${RADIO_SRC_DIR}/tests/rtif_ui/ui_sounds.cpp
  ${SOURCES_AS_ON_A_RADIO}
  ${REFERENCE_OBJECTS}
)
add_dependencies(reference radiolib_native simu_drivers)
target_compile_definitions(reference PRIVATE
  SIMU NATIVE_THREADS TIMER_TASK_PRIO=3 TASK_STACK_SIZE=8*1024*1024)
target_link_options(reference PRIVATE -Wl,--wrap=_Z10audioEventj
  -Wl,--wrap=_Z14audioTrimPressi)
target_link_libraries(reference gtest)
