# AT32F403A family: CPU settings, Artery headers, AT32 drivers and the
# FreeRTOS ARM_CM4F port

# 127 MB that no other target needs: "update = none" in .gitmodules
set(AT32_LIBRARY_DIR ${THIRDPARTY_DIR}/AT32F403A_407_Firmware_Library)
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${AT32_LIBRARY_DIR}/libraries)
  message(FATAL_ERROR "The driver library of the AT32F403A is missing. Fetch it with\n"
    "  git submodule update --init --checkout radio/src/thirdparty/AT32F403A_407_Firmware_Library")
endif()

set(CPU_FAMILY AT32)
set(MCU cortex-m4)
set(FPU_FLAGS "-mfloat-abi=hard -mfpu=fpv4-sp-d16")

add_definitions(-DAT32 -DAT32F403ARCT7)

include_directories(
  ${THIRDPARTY_DIR}/CMSIS/Include
  ${AT32_LIBRARY_DIR}/libraries/cmsis/cm4/device_support
  ${AT32_LIBRARY_DIR}/libraries/drivers/inc
  ${AT32_LIBRARY_DIR}/middlewares/usbd_drivers/inc
  targets/common/arm/at32
)

add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>)

set(AT32_DRIVER_SRC
  targets/common/arm/at32/system_clock.c
  targets/common/arm/at32/vectors_at32f403a.c
  targets/common/arm/at32/at32_gpio.cpp
  targets/common/arm/at32/delays_driver.cpp
  targets/common/arm/at32/timers_driver.cpp
  targets/common/arm/at32/mixer_scheduler_driver.cpp
  targets/common/arm/at32/at32_usart_driver.cpp
  targets/common/arm/at32/at32_serial_driver.cpp
  targets/common/arm/at32/at32_adc.cpp
  targets/common/arm/at32/watchdog_driver.cpp
  targets/common/arm/at32/abnormal_reboot.cpp
  targets/common/arm/at32/flash_driver.cpp
  targets/common/arm/at32/cpu_id.cpp
)

# For a target with RT_USB_JOYSTICK, which makes usb_descriptor.h
set(AT32_USB_JOYSTICK_SRC
  targets/common/arm/at32/usb_joystick_driver.cpp
  ${AT32_LIBRARY_DIR}/libraries/drivers/src/at32f403a_407_acc.c
  ${AT32_LIBRARY_DIR}/libraries/drivers/src/at32f403a_407_usb.c
  ${AT32_LIBRARY_DIR}/middlewares/usbd_drivers/src/usbd_core.c
  ${AT32_LIBRARY_DIR}/middlewares/usbd_drivers/src/usbd_int.c
  ${AT32_LIBRARY_DIR}/middlewares/usbd_drivers/src/usbd_sdr.c
)

add_library(freertos OBJECT EXCLUDE_FROM_ALL
  ${RTOS_DIR}/list.c
  ${RTOS_DIR}/queue.c
  ${RTOS_DIR}/tasks.c
  ${RTOS_DIR}/event_groups.c
  ${RTOS_DIR}/timers.c
  ${RTOS_DIR}/stream_buffer.c
  ${RTOS_DIR}/portable/GCC/ARM_CM4F/port.c
)

target_include_directories(freertos
  PUBLIC  ${RTOS_DIR}/portable/GCC/ARM_CM4F
  PRIVATE ${RTOS_DIR}/include
)
