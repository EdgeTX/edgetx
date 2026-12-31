#
# LVGL fonts
#

if (BITMAPS_DIR STREQUAL 320x240)
set(FONT_DIR sml)
elseif (BITMAPS_DIR STREQUAL 800x480)
set(FONT_DIR lrg)
else()
set(FONT_DIR std)
endif()

file(GLOB LVGL_FONTS
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/..
  lvgl/${FONT_DIR}/lv_font_*.c)

# Use the 2 bpp variant of the largest fonts (CN, JP, TW) to save flash
if (CPU_TYPE STREQUAL STM32F4 AND FONT_DIR STREQUAL std)
  file(GLOB LVGL_FONTS_2BPP
    RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/..
    lvgl/std_2bpp/lv_font_*.c)

  foreach(font ${LVGL_FONTS_2BPP})
    get_filename_component(font_name ${font} NAME)
    list(REMOVE_ITEM LVGL_FONTS fonts/lvgl/std/${font_name})
  endforeach()
  list(APPEND LVGL_FONTS ${LVGL_FONTS_2BPP})
endif()

set(LVGL_FONT_SOURCES ${LVGL_FONTS} PARENT_SCOPE)

set(LVGL_FONT_SOURCES_MINIMAL
  fonts/lvgl/${FONT_DIR}/lv_font_bl.c
  PARENT_SCOPE
)

