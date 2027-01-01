# RadioMaster AX12 Android UI: the colour LCD UI at the 1280x720 panel, with
# its own layout scale, fonts (fonts/lvgl/xlg) and bitmaps (bitmaps/1280x720).
# Native builds only (included by targets/ax12/CMakeLists.txt). From the
# TX16SMK3 target, without the hardware the AX12 lacks and without the
# firmware-only settings.

# declared here: the common arm file that also declares some of them is
# included later (radio/src/CMakeLists.txt)
option(UNEXPECTED_SHUTDOWN "Enable the Unexpected Shutdown screen" ON)
option(PXX1 "PXX1 protocol support" ON)
option(PXX2 "PXX2 protocol support" ON)
option(AFHDS3 "AFHDS3 TX Module" ON)
option(MULTIMODULE "DIY Multiprotocol TX Module (https://github.com/pascallanger/DIY-Multiprotocol-TX-Module)" ON)
option(GHOST "Ghost TX Module" OFF)  # the RT is built without it, too
option(MODULE_SIZE_STD "Standard size TX Module" ON)
option(DISK_CACHE "Enable SD card disk cache" ON)

option(RT_SERIAL_PORT "UI role: the RT is the RC MCU, else a program on the PC" ON)
if(RT_SERIAL_PORT)
  # The simulator compiles it (targets/simu)
  set(RT_PORT_SRC
    ${RADIO_SRC_DIR}/targets/ax12/ui/rt_iap.cpp
    ${RADIO_SRC_DIR}/targets/ax12/ui/rt_serial_port.cpp)
endif()

set(PWR_BUTTON "PRESS" CACHE STRING "Pwr button type (PRESS/SWITCH)")
# CPU type is a data-limits profile, not the AX12 MCU (AT32F403A): STM32H7
# selects the TX16SMK3 limits (MAX_GVARS 15, MAX_TELEMETRY_SENSORS 99).
# CPU_TYPE_FULL only satisfies the vector-file check in
# targets/common/arm/stm32/h7/CMakeLists.txt.
set(CPU_TYPE STM32H7)
set(CPU_TYPE_FULL STM32H750xB)
set(SDCARD YES)
set(STORAGE_MODELSLIST YES)
# the RC MCU has no vibrator; here only for the RT as a program on the PC
if(NOT SPLIT_ROLE STREQUAL RT)
  set(HAPTIC YES)
endif()
set(GUI_DIR colorlcd)
set(BITMAPS_DIR 1280x720)
set(TARGET_DIR ax12/ui)
set(RTC_BACKUP_RAM YES)
set(PPM_LIMITS_SYMETRICAL YES)
set(HARDWARE_EXTERNAL_MODULE YES)
set(FUNCTION_SWITCHES YES)
set(FLEXSW "2" CACHE STRING "Max flex inputs usable as switches")

# LVGL memory pool (lv_conf.h), as TX16SMK3
set(SIZE_TARGET_MEM_DEFINE "MEM_SIZE_SDRAM1=32768")

set(FLAVOUR ax12)

# defines existing internal modules
set(INTERNAL_MODULES CRSF CACHE STRING "Internal modules")
set(DEFAULT_INTERNAL_MODULE CROSSFIRE CACHE STRING "Default internal module")

set(BITMAPS_TARGET bm1280_bitmaps)
set(FONTS_TARGET x12_fonts)
set(HARDWARE_TOUCH YES)
set(RADIO_DEPENDENCIES ${RADIO_DEPENDENCIES} ${BITMAPS_TARGET})
set(SOFTWARE_KEYBOARD ON)
set(LUA_KEY_BAR ON)

add_definitions(
  -DPCBAX12 -DPCBHORUS
  -DHARDWARE_TOUCH -DHARDWARE_KEYS -DSOFTWARE_KEYBOARD
  -DAUDIO -DVOICE -DRTCLOCK
  -DPWR_BUTTON_${PWR_BUTTON}
  -DFUNCTION_SWITCHES
  -DTOUCH_ONLY # no keys: X to leave, button "Reset" without a key name
  -DRT_USB_JOYSTICK # the RT is a USB joystick
  -DLUA_KEY_BAR # on-screen keys for Lua tools (lua_key_bar.h)
)

# Settings that the menus do not show, because Android or nobody uses them
add_definitions(
  -DNO_ADC_SETTINGS       # battery calibration, RTC battery check, jitter filter
  -DNO_BACKLIGHT_SETTINGS # Android owns the brightness and the timeout
  -DNO_CLOCK_SETTINGS     # Android owns date, time and timezone
  -DNO_HAPTIC_SETTINGS    # the vibration of the radio cannot be felt
  -DNO_POWER_SETTINGS     # Android owns the power button
  -DNO_TASK_STATISTICS    # no data for mixer time, memory and stacks
  -DNO_USB_SETTINGS       # Android owns USB, also as a serial port
)

# The RT firmware that the app carries (rt_bundle.h). An image that is damaged,
# for another board or from another state of the sources stops the build.
set(RT_IMAGE "" CACHE FILEPATH "UI role: firmware.bin of the RT for the app")
if(RT_IMAGE)
  if(NOT SPLIT_ROLE STREQUAL UI OR NOT RT_SERIAL_PORT)
    message(FATAL_ERROR "RT_IMAGE needs SPLIT_ROLE UI and RT_SERIAL_PORT")
  endif()
  set(RT_IMAGE_TOOL ${RADIO_DIRECTORY}/util/rt_image_header.py)
  set(RT_BUILD_ID ${CMAKE_CURRENT_BINARY_DIR}/rtif_build_id.h)
  set(RT_BUNDLE_IMAGE ${CMAKE_CURRENT_BINARY_DIR}/rt_image.bin)
  set(RT_BUNDLE_PARKING ${CMAKE_CURRENT_BINARY_DIR}/rt_parking_page.bin)
  add_custom_command(
    OUTPUT ${RT_BUNDLE_IMAGE} ${RT_BUNDLE_PARKING}
    COMMAND ${PYTHON_EXECUTABLE} ${RT_IMAGE_TOOL} --board-id ${AX12_RT_BOARD_ID}
      --build-id ${RT_BUILD_ID} --check ${RT_IMAGE}
    COMMAND ${PYTHON_EXECUTABLE} ${RT_IMAGE_TOOL} --parking-page ${RT_BUNDLE_PARKING}
    COMMAND ${CMAKE_COMMAND} -E copy ${RT_IMAGE} ${RT_BUNDLE_IMAGE}
    DEPENDS ${RT_IMAGE} ${RT_IMAGE_TOOL} ${RT_BUILD_ID}
  )
  add_definitions(-DRT_UPDATE)
  set(SRC ${SRC} targets/ax12/ui/rt_bundle.cpp targets/ax12/ui/rt_original.cpp
    targets/ax12/ui/rt_update.cpp)
  set_source_files_properties(targets/ax12/ui/rt_bundle.cpp PROPERTIES
    COMPILE_DEFINITIONS
      "RT_BUNDLE_IMAGE=\"${RT_BUNDLE_IMAGE}\";RT_BUNDLE_PARKING=\"${RT_BUNDLE_PARKING}\""
    OBJECT_DEPENDS "${RT_BUNDLE_IMAGE};${RT_BUNDLE_PARKING}")
endif()

if(NOT UNEXPECTED_SHUTDOWN)
  add_definitions(-DNO_UNEXPECTED_SHUTDOWN)
endif()

if(DISK_CACHE)
  set(SRC ${SRC} disk_cache.cpp)
  add_definitions(-DDISK_CACHE)
endif()

# no board libraries in the native build; radio/src/CMakeLists.txt adds the
# generated headers as their dependencies
add_custom_target(board)
add_custom_target(board_bl)

include_directories(${RADIO_SRC_DIR}/fonts/colorlcd gui/${GUI_DIR} gui/${GUI_DIR}/layouts)

set(SRC
  ${SRC}
  io/frsky_firmware_update.cpp
  io/multi_firmware_update.cpp
  )

if (MULTIMODULE)
  add_definitions(-DMULTI_PROTOLIST)
  set(SRC ${SRC}
    io/multi_protolist.cpp
    )
endif()
