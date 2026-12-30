# The RT firmware as a program for the tests in tests/rtif, see main.cpp

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${WARNING_FLAGS}")

add_executable(rt-host EXCLUDE_FROM_ALL
  main.cpp
  module_emu.cpp
  os_stepped.cpp
  step_io.cpp
  test_images.cpp
  ${RADIO_SRC_DIR}/targets/simu/abnormal_reboot.cpp
  ${RADIO_SRC_DIR}/targets/simu/adc_driver.cpp
  ${RADIO_SRC_DIR}/targets/simu/backlight_driver.cpp
  ${RADIO_SRC_DIR}/targets/simu/bt_driver.cpp
  ${RADIO_SRC_DIR}/targets/simu/led_driver.cpp
  ${RADIO_SRC_DIR}/targets/simu/switch_driver.cpp
  $<TARGET_OBJECTS:radiolib_native>
)
if(PCB STREQUAL AX12)
  target_sources(rt-host PRIVATE ${RADIO_SRC_DIR}/targets/ax12/rt_boot.cpp
    ${RADIO_SRC_DIR}/targets/ax12/rt_module.cpp
    ${RADIO_SRC_DIR}/targets/ax12/rt_ui.cpp
    ${RADIO_SRC_DIR}/targets/ax12/boot_frames.cpp)
endif()
add_dependencies(rt-host simu_keys simu_switches hal_settings hal_pwm_sticks
  hal_keys hal_keys_lock hal_adc_inputs lua_inputs lua_mixsrc lua_keys
  yaml_inputs)

# The linker has to remove what the RT does not use, as in the firmware
set(RT_HOST_OPTIONS -O1 -g -ffunction-sections -fdata-sections)
# GCC defines the left shift of a negative value, and the mixer uses it
set(RT_HOST_SANITIZERS -fsanitize=address,undefined -fno-sanitize=shift-base
    -fno-sanitize-recover=all)
target_compile_definitions(radiolib_native PRIVATE USE_WATCHDOG
  "RTIF_PASSTHRU_BAUDS=9600,115200,400000" RTIF_MODULE_BRIDGE RT_USB_JOYSTICK)
target_compile_options(radiolib_native PRIVATE
  ${RT_HOST_OPTIONS} ${RT_HOST_SANITIZERS})
# evalFlightModeMixes() copies its activeMixes also in the modes that do not set
# them. The next normal run of the mixer corrects this.
set_source_files_properties(${RADIO_SRC_DIR}/mixer.cpp
  TARGET_DIRECTORY radiolib_native
  PROPERTIES COMPILE_OPTIONS -fno-sanitize=bool)
# setFailSafe() writes 16 bits to odd addresses, which the targets can do
set_source_files_properties(${RADIO_SRC_DIR}/pulses/afhds3.cpp
  TARGET_DIRECTORY radiolib_native
  PROPERTIES COMPILE_OPTIONS -fno-sanitize=alignment)
if(PCB STREQUAL AX12)
  set_source_files_properties(${RADIO_SRC_DIR}/pulses/crossfire.cpp
    TARGET_DIRECTORY radiolib_native
    PROPERTIES COMPILE_OPTIONS
    "-include;${CMAKE_CURRENT_SOURCE_DIR}/crossfire_irq.h;-I${RADIO_SRC_DIR}/targets/common/arm/stm32")
endif()
target_compile_options(rt-host PRIVATE -DSIMU -DNATIVE_THREADS -DRT_USB_JOYSTICK
  ${RT_HOST_OPTIONS} ${RT_HOST_SANITIZERS})
target_link_options(rt-host PRIVATE -Wl,--gc-sections -Wl,--wrap=malloc
  ${RT_HOST_SANITIZERS})
