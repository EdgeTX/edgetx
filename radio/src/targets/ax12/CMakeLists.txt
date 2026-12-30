# RadioMaster AX12, a split radio. Firmware: the RT role on the RC MCU
# (AT32F403ARCT7). Native: the Android UI (targets/ax12/ui), built like the
# other colour LCD targets.

# boardId in the header of the RT image
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/targets/ax12/board.h AX12_RT_BOARD_ID
  REGEX "^#define RT_BOARD_ID [0-9]+$")
string(REGEX REPLACE "^#define RT_BOARD_ID " "" AX12_RT_BOARD_ID "${AX12_RT_BOARD_ID}")
if(NOT AX12_RT_BOARD_ID)
  message(FATAL_ERROR "RT_BOARD_ID not found in targets/ax12/board.h")
endif()

if(NATIVE_BUILD)
  include(targets/ax12/ui/CMakeLists.txt)
  return()
endif()

if(NOT SPLIT_ROLE STREQUAL RT)
  message(FATAL_ERROR "The firmware of the AX12 needs SPLIT_ROLE RT. Its UI is "
    "an Android app, see android/README.md")
endif()

include(targets/common/arm/at32/CMakeLists.txt)

# Board variables as targets/ax12/ui/CMakeLists.txt without the UI parts; ARCH
# ARM, LUA_INPUTS and VARIO as the STM32 CMake gives every ARM target.
set(ARCH ARM)
set(CPU_TYPE AT32)
set(CPU_TYPE_FULL AT32F403ARCT7)
set(HSE_VALUE 12000000)
set(FLAVOUR ax12)
set(TARGET_DIR ax12)
set(MODULE_SIZE_STD ON)
set(INTERNAL_MODULES CRSF CACHE STRING "Internal modules")
set(DEFAULT_INTERNAL_MODULE CROSSFIRE CACHE STRING "Default internal module")
set(HARDWARE_EXTERNAL_MODULE YES)
set(FUNCTION_SWITCHES YES)
add_definitions(-DPCBAX12 -DFUNCTION_SWITCHES -DLUA_INPUTS -DVARIO -DRT_USB_JOYSTICK
  -DMULTI_PROTOLIST)
set(FLEXSW "2" CACHE STRING "Max flex inputs usable as switches")
set(PPM_LIMITS_SYMETRICAL YES)
add_definitions(-DTHREADSAFE_MALLOC)

# no board libraries: radio/src/CMakeLists.txt adds the generated headers
# as their dependencies, and the firmware depends on board
add_custom_target(board)
add_custom_target(board_bl)
add_dependencies(board hal_usb_descriptor)

# Flash layout (targets/ax12/layout.ld has the same values and asserts them):
# link address of the program, and the range that it may write, the RT flash
# store [MIN, END). The data pages of the original firmware above END are never
# written.
set(AX12_APP_START 0x08004000)
set(AX12_FLASH_WRITE_MIN 0x08038800)
set(AX12_FLASH_WRITE_END 0x0803D800)

# rtos.c and syscalls.c as the STM32 CMake adds to every firmware
set(FIRMWARE_SRC ${FIRMWARE_SRC}
  rtos.c
  syscalls.c
  rt_image_header.cpp
  io/multi_protolist.cpp
  targets/ax12/board.cpp
  targets/ax12/analog_inputs.cpp
  targets/ax12/key_driver.cpp
  ${AT32_DRIVER_SRC}
  ${AT32_USB_JOYSTICK_SRC}
  targets/ax12/rt_board.cpp
  targets/ax12/rt_boot.cpp
  targets/ax12/rt_module.cpp
  targets/ax12/rt_ui.cpp
  targets/ax12/boot_frames.cpp
)

# For radio/src/CMakeLists.txt, when the firmware target and its .bin exist: the
# bounds for the flash driver, the layout for the linker script, and the image
# header in the .bin
function(rt_firmware_image)
  target_compile_definitions(firmware PRIVATE
    FLASH_WRITE_MIN=${AX12_FLASH_WRITE_MIN}u
    FLASH_WRITE_END=${AX12_FLASH_WRITE_END}u
  )
  target_link_options(firmware PRIVATE -L${CMAKE_CURRENT_SOURCE_DIR}/targets/ax12
    -Wl,--defsym=AX12_APP_START=${AX12_APP_START}
    -Wl,--defsym=AX12_FLASH_WRITE_MIN=${AX12_FLASH_WRITE_MIN}
    -Wl,--defsym=AX12_FLASH_WRITE_END=${AX12_FLASH_WRITE_END}
  )
  set_property(TARGET firmware APPEND PROPERTY LINK_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/ax12/rt.ld
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/ax12/layout.ld)
  add_custom_command(TARGET firmware POST_BUILD
    COMMAND ${PYTHON_EXECUTABLE} ${RADIO_DIRECTORY}/util/rt_image_header.py
      --board-id ${AX12_RT_BOARD_ID}
      --build-id ${CMAKE_CURRENT_BINARY_DIR}/rtif_build_id.h
      firmware.elf firmware.bin
    COMMAND ${CMAKE_SIZE_UTIL} firmware.elf
    WORKING_DIRECTORY $<TARGET_FILE_DIR:firmware>
  )
endfunction()
