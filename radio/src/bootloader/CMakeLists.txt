
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

set(BOOTLOADER_SRC ${BOOTLOADER_SRC}
  ${RADIO_SRC_DIR}/os/time_nortos.cpp
  ${RADIO_SRC_DIR}/os/sleep_nortos.cpp
  ${RADIO_SRC_DIR}/keys.cpp
  ${RADIO_SRC_DIR}/strhelpers.cpp
  ${RADIO_SRC_DIR}/stamp.cpp
  ${RADIO_SRC_DIR}/syscalls.c
  ${RADIO_SRC_DIR}/crc.cpp
  boot.cpp
)

if(FIRMWARE_FORMAT_UF2)
  set(BOOTLOADER_SRC ${BOOTLOADER_SRC}
    boot_uf2.cpp
    boot_dfu.cpp
    ${RADIO_SRC_DIR}/io/uf2.cpp
    ${RADIO_SRC_DIR}/drivers/uf2_ghostfat.cpp
  )
else()
  set(BOOTLOADER_SRC ${BOOTLOADER_SRC}
    boot_menu.cpp
    bin_fw_files.cpp
  )
  # exFAT detection does not fit in the 32 KB bootloader of F2/F4 radios
  if(NOT TARGET_LINKER_DIR MATCHES "^stm32f(20x|40x|413)$")
    set(BOOTLOADER_EXFAT_CHECK ON)
    set(BOOTLOADER_SRC ${BOOTLOADER_SRC} ${RADIO_SRC_DIR}/sd_exfat_detect.cpp)
  endif()
  if(BOOTLOADER_DFU)
    set(BOOTLOADER_SRC ${BOOTLOADER_SRC} boot_dfu.cpp)
  endif()
endif()

if(DEBUG_SEGGER_RTT)
  set(BOOTLOADER_SRC ${BOOTLOADER_SRC}
    ${RADIO_SRC_DIR}/thirdparty/Segger/SEGGER/SEGGER_RTT.c
  )
endif()

# TODO: this shouldn't be needed at all
remove_definitions(-DDISK_CACHE)
remove_definitions(-DLUA)
remove_definitions(-DCLI)
remove_definitions(-DSEMIHOSTING)
remove_definitions(-DUSB_SERIAL)

if(NOT NO_LTO)
  message("-- Use LTO to compile bootloader")
  target_compile_options(stm32cube_ll PRIVATE -flto)
  target_compile_options(stm32usb PRIVATE -flto)
  target_compile_options(stm32usb_device_bl PRIVATE -flto)
  target_compile_options(stm32usb_device_fw PRIVATE -flto)
  target_compile_options(stm32_drivers PRIVATE -flto)
  target_compile_options(stm32_drivers_w_dbg_fw PRIVATE -flto)
  target_compile_options(stm32_drivers_w_dbg_bl PRIVATE -flto)
  target_compile_options(board_bl PRIVATE -flto)
endif()

add_executable(bootloader EXCLUDE_FROM_ALL ${BOOTLOADER_SRC})
add_dependencies(bootloader ${BITMAPS_TARGET})

target_compile_definitions(stm32_drivers_w_dbg_bl PUBLIC BOOT)
target_compile_definitions(bootloader PUBLIC BOOT)
if(BOOTLOADER_EXFAT_CHECK)
  target_compile_definitions(bootloader PRIVATE BOOTLOADER_EXFAT_CHECK)
endif()
target_compile_definitions(board_bl PUBLIC BOOT)

if(ARCH STREQUAL ARM)
  target_link_libraries(bootloader PUBLIC cmsis)
endif()

target_link_options(bootloader BEFORE PRIVATE
  -L${LINKER_DIR}/${TARGET_LINKER_DIR}/bootloader
  -T${LINKER_DIR}/bootloader.ld
  -Wl,-Map=bootloader.map,--cref,--no-warn-mismatch,--gc-sections
  -lm --specs=nano.specs
)

if (DEFINED TARGET_EXTRAM_START)
  target_link_options(bootloader PRIVATE
    -Wl,--defsym=__EXTRAM_START__=${TARGET_EXTRAM_START}
  )
endif()

if (DEFINED TARGET_EXTRAM_SIZE)
  target_link_options(bootloader PRIVATE
    -Wl,--defsym=__EXTRAM_SIZE__=${TARGET_EXTRAM_SIZE}
  )
endif()

if (DEFINED TARGET_PSRAM_START)
  target_link_options(bootloader PRIVATE
    -Wl,--defsym=__PSRAM_START__=${TARGET_PSRAM_START}
  )
endif()

if (ENABLE_BOOTLOADER_DEBUG)
  target_compile_definitions(board_bl PRIVATE -DDEBUG)
  target_compile_definitions(bootloader PRIVATE -DDEBUG)
  target_sources(bootloader PRIVATE
    ${RADIO_SRC_DIR}/serial.cpp
  )
  # uncomment to enable TRACE in drivers
  # target_compile_definitions(stm32_drivers_w_dbg_bl PRIVATE -DDEBUG)
endif()

target_include_directories(bootloader
  PRIVATE ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_command(
  TARGET bootloader POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O binary bootloader.elf ${CMAKE_BINARY_DIR}/bootloader.bin
)

if(Python3_FOUND)
  add_custom_command(
    TARGET bootloader POST_BUILD
    COMMAND ${PYTHON_EXECUTABLE} ${RADIO_DIRECTORY}/util/bin2lbm.py ${CMAKE_BINARY_DIR}/bootloader.bin bootloader.lbm
  )
endif()

PrintTargetReport("bootloader")
