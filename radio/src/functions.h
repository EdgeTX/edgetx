/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

enum Functions {
  FUNC_OVERRIDE_CHANNEL,
  FUNC_TRAINER,
  FUNC_INSTANT_TRIM,
  FUNC_RESET,
  FUNC_SET_TIMER,
  FUNC_ADJUST_GVAR,
  FUNC_VOLUME,
  FUNC_SET_FAILSAFE,
  FUNC_RANGECHECK,
  FUNC_BIND,
  FUNC_PLAY_SOUND,
  FUNC_PLAY_TRACK,
  FUNC_PLAY_VALUE,
  FUNC_PLAY_SCRIPT,
  FUNC_BACKGND_MUSIC,
  FUNC_BACKGND_MUSIC_PAUSE,
  FUNC_VARIO,
  FUNC_HAPTIC,
  FUNC_LOGS,
  FUNC_BACKLIGHT,
  FUNC_SCREENSHOT,
  FUNC_RACING_MODE,
#if defined(COLORLCD) || defined(CFN_ONLY)
  FUNC_DISABLE_TOUCH,
#endif
  FUNC_SET_SCREEN,
  FUNC_DISABLE_AUDIO_AMP,
  FUNC_RGB_LED,
#if defined(VIDEO_SWITCH) || defined(CFN_ONLY)
  FUNC_LCD_TO_VIDEO,
#endif
#if defined(FUNCTION_SWITCHES) || defined(CFN_ONLY)
  FUNC_PUSH_CUST_SWITCH,
#endif
  FUNC_DISABLE_KEYS,
  FUNC_TEST, // MUST remain last
#if defined(DEBUG)
  FUNC_MAX SKIP
#else
  FUNC_MAX SKIP = FUNC_TEST
#endif
};

#if !defined(CFN_ONLY)

#include "definitions.h"
#include "edgetx_helpers.h"

/*
 * SpecialFunction structure
 */

PACK(struct CustomFunctionData {
  int16_t  swtch:10 CUST(r_swtchSrc,w_swtchSrc);
  uint16_t func:6 ENUM(Functions); // TODO: 6 bits for Functions?
  CUST_ATTR(def,r_customFn,w_customFn);
  PACK(union {
    NOBACKUP(PACK(struct {
      char name[LEN_FUNCTION_NAME];
    }) play);

    PACK(struct {
      int16_t val;
      uint8_t mode;
      uint8_t param;
      int32_t val2;
    }) all;

    NOBACKUP(PACK(struct {
      int32_t val1;
      int32_t val2;
    }) clear);
  }) NAME(fp) SKIP;
  uint8_t active : 1 SKIP;
  int8_t repeat:7 SKIP;

  bool isEmpty() const
  {
    return swtch == 0;
  }
});

#if !defined(YAML_GENERATOR)

enum ResetFunctionParam {
  FUNC_RESET_TIMER1,
  FUNC_RESET_TIMER2,
  FUNC_RESET_TIMER3,
  FUNC_RESET_FLIGHT,
  FUNC_RESET_TELEMETRY,
  FUNC_RESET_TRIMS,
  FUNC_RESET_PARAM_FIRST_TELEM,
  FUNC_RESET_PARAM_LAST_TELEM = FUNC_RESET_PARAM_FIRST_TELEM + MAX_TELEMETRY_SENSORS,
  FUNC_RESET_PARAMS_COUNT SKIP,
  FUNC_RESET_PARAM_LAST SKIP = FUNC_RESET_PARAMS_COUNT-1,
};

enum AdjustGvarFunctionParam {
  FUNC_ADJUST_GVAR_CONSTANT,
  FUNC_ADJUST_GVAR_SOURCE,
  FUNC_ADJUST_GVAR_SOURCERAW,
  FUNC_ADJUST_GVAR_GVAR,
  FUNC_ADJUST_GVAR_INCDEC,
};

enum FunctionsActive {
  FUNCTION_TRAINER_STICK1,
  FUNCTION_TRAINER_CHANNELS = FUNCTION_TRAINER_STICK1 + MAX_STICKS,
  FUNCTION_VARIO,
  FUNCTION_LOGS,
  FUNCTION_BACKGND_MUSIC,
  FUNCTION_BACKGND_MUSIC_PAUSE,
  FUNCTION_BACKLIGHT,
  FUNCTION_RACING_MODE,
  FUNCTION_DISABLE_TOUCH,
  FUNCTION_DISABLE_AUDIO_AMP,
  FUNCTION_VOLUME,
  FUNCTION_DISABLE_KEYS,
};

#define MASK_CFN_TYPE  uint64_t  // current max = 64 customizable switches
#define MASK_FUNC_TYPE uint32_t  // current max = 32 functions

struct CustomFunctionsContext {
  MASK_FUNC_TYPE activeFunctions;
  MASK_FUNC_TYPE activeUIFunctions;
  MASK_CFN_TYPE  activeSwitches;
  MASK_CFN_TYPE  activeUISwitches;
  tmr10ms_t lastFunctionTime[MAX_SPECIAL_FUNCTIONS];

  inline bool isFunctionActive(uint8_t func)
  {
    return (activeFunctions | activeUIFunctions) & ((MASK_FUNC_TYPE)1 << func);
  }

  inline bool isFunctionSwitchActive(uint8_t functionIdx)
  {
    return (activeSwitches | activeUISwitches) & ((MASK_CFN_TYPE)1 << functionIdx);
  }

  void reset()
  {
    memclear(this, sizeof(*this));
  }
};

extern CustomFunctionsContext modelFunctionsContext;
extern CustomFunctionsContext globalFunctionsContext;

inline bool isFunctionActive(uint8_t func)
{
  return globalFunctionsContext.isFunctionActive(func) || modelFunctionsContext.isFunctionActive(func);
}

void evalFunctions(CustomFunctionData * functions, CustomFunctionsContext & functionsContext);
void evalUISpecialFunctions(bool runActions);
void suspendUISpecialFunctions(bool suspend);

inline void customFunctionsReset()
{
  globalFunctionsContext.reset();
  modelFunctionsContext.reset();
}

const char* funcGetLabel(uint8_t func);
uint8_t getFuncSortIdx(uint8_t func);
extern Functions cfn_sorted[];

#define IS_PLAY_FUNC(func)             ((func) >= FUNC_PLAY_SOUND && func <= FUNC_PLAY_VALUE)

#if defined(HAPTIC)
  #define IS_HAPTIC_FUNC(func)         ((func) == FUNC_HAPTIC)
#else
  #define IS_HAPTIC_FUNC(func)         (0)
#endif

#define HAS_REPEAT_PARAM(func)         (IS_PLAY_FUNC(func) || IS_HAPTIC_FUNC(func) || func == FUNC_PLAY_SCRIPT || func == FUNC_RGB_LED || func == FUNC_SET_SCREEN)

#define CFN_EMPTY(p)                   (!(p)->swtch)
#define CFN_SWITCH(p)                  ((p)->swtch)
#define CFN_FUNC(p)                    ((p)->func)
#define CFN_ACTIVE(p)                  ((p)->active)
#define CFN_CH_INDEX(p)                ((p)->all.param)
#define CFN_CS_INDEX(p)                ((p)->all.param)
#define CFN_GVAR_INDEX(p)              ((p)->all.param)
#define CFN_TIMER_INDEX(p)             ((p)->all.param)
#define CFN_PLAY_REPEAT(p)             ((p)->repeat)
#define CFN_PLAY_REPEAT_MUL            1
#define CFN_PLAY_REPEAT_NOSTART        -1
#define CFN_GVAR_MODE(p)               ((p)->all.mode)
#define CFN_PARAM(p)                   ((p)->all.val)
#define CFN_VAL2(p)                    ((p)->all.val2)
#define CFN_RESET(p)                   ((p)->active=0, (p)->clear.val1=0, (p)->clear.val2=0)
#define CFN_GVAR_CST_MIN               -GVAR_MAX
#define CFN_GVAR_CST_MAX               GVAR_MAX
#define MODEL_GVAR_MIN(idx)            (CFN_GVAR_CST_MIN + g_model.gvars[idx].min)
#define MODEL_GVAR_MAX(idx)            (CFN_GVAR_CST_MAX - g_model.gvars[idx].max)

void instantTrim();

#if defined(OVERRIDE_CHANNEL_FUNCTION)
#define OVERRIDE_CHANNEL_UNDEFINED -4096
extern safetych_t safetyCh[MAX_OUTPUT_CHANNELS];
#endif

#endif //!defined(YAML_GENERATOR)

#endif //!defined(CFN_ONLY)