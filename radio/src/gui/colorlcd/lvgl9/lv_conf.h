#pragma once
#define LV_CONF_H

#define LV_COLOR_DEPTH 16
#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565
#define LV_USE_PRIVATE_API 1
#define LV_USE_SNAPSHOT 1
#define LV_USE_QRCODE 1
#define LV_USE_FLEX 1
#define LV_USE_GRID 1
#define LV_DEF_REFR_PERIOD 30
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_BASIC 0
#define LV_USE_THEME_MONO 0

#ifdef SIMU
#define LV_MEM_SIZE (8 * 1024 * 1024)
#define LV_USE_BIDI 1
#define LV_USE_ARABIC_PERSIAN_CHARS 1
#else
#define LV_USE_BIDI TRANSLATION_IS_RTL
#define LV_USE_ARABIC_PERSIAN_CHARS TRANSLATION_NEEDS_AP
#if defined(SDRAM_32M)
#define LV_MEM_SIZE (8 * 1024 * 1024)
#elif defined(SDRAM_16M)
#define LV_MEM_SIZE (4 * 1024 * 1024)
#else
#define LV_MEM_SIZE (2 * 1024 * 1024)
#endif
#ifdef __cplusplus
extern "C"
#endif
char* get_lvgl_mem(int);
#define LV_MEM_POOL_ALLOC get_lvgl_mem
#endif
