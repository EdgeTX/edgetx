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

#include "edgetx.h"

#define MODEL_SPECIAL_FUNC_1ST_COLUMN          (4*FW+2)
#define MODEL_SPECIAL_FUNC_2ND_COLUMN          (8*FW+2)
#define MODEL_SPECIAL_FUNC_3RD_COLUMN          (21*FW)
#define MODEL_SPECIAL_FUNC_4TH_COLUMN          (31*FW-3)
#define MODEL_SPECIAL_FUNC_4TH_COLUMN_ONOFF    (34*FW-3)

#define SD_LOGS_PERIOD_MIN      1     // 0.1s  fastest period 
#define SD_LOGS_PERIOD_MAX      255   // 25.5s slowest period 
#define SD_LOGS_PERIOD_DEFAULT  10    // 1s    default period for newly created SF 

void onCustomFunctionsFileSelectionMenu(const char * result)
{
  int  sub = menuVerticalPosition;
  CustomFunctionData * cfn;
  uint8_t eeFlags;

  if (menuHandlers[menuLevel] == menuModelSpecialFunctions) {
    cfn = customFnAddress(sub);
    eeFlags = EE_MODEL;
  }
  else {
    cfn = globalFnAddress(sub);
    eeFlags = EE_GENERAL;
  }

  uint8_t func = CFN_FUNC(cfn);

  if (result == STR_UPDATE_LIST) {
    char directory[256];
    if (func == FUNC_PLAY_SCRIPT) {
      strcpy(directory, SCRIPTS_FUNCS_PATH);
    }
    else {
      strcpy(directory, SOUNDS_PATH);
      strncpy(directory+SOUNDS_PATH_LNG_OFS, currentLanguagePack->id, 2);
    }
    if (!sdListFiles(directory, func==FUNC_PLAY_SCRIPT ? SCRIPTS_EXT : SOUNDS_EXT, sizeof(cfn->play.name), nullptr)) {
      POPUP_WARNING(func==FUNC_PLAY_SCRIPT ? STR_NO_SCRIPTS_ON_SD : STR_NO_SOUNDS_ON_SD);
    }
  }
  else if (result != STR_EXIT) {
    // The user choosed a file in the list
    memcpy(cfn->play.name, result, sizeof(cfn->play.name));
    storageDirty(eeFlags);
    if (func == FUNC_PLAY_SCRIPT) {
      LUA_LOAD_MODEL_SCRIPTS();
    }
  }
}

void onCustomFunctionsMenu(const char * result)
{
  int sub = menuVerticalPosition;
  CustomFunctionData * cfn;
  uint8_t eeFlags;

  if (menuHandlers[menuLevel] == menuModelSpecialFunctions) {
    cfn = customFnAddress(sub);
    eeFlags = EE_MODEL;
  }
  else {
    cfn = globalFnAddress(sub);
    eeFlags = EE_GENERAL;
  }

  if (result == STR_COPY) {
    clipboard.type = CLIPBOARD_TYPE_CUSTOM_FUNCTION;
    clipboard.data.cfn = *cfn;
  }
  else if (result == STR_PASTE) {
    bool stored = (eeFlags == EE_MODEL)
                      ? customFnStore(sub, clipboard.data.cfn)
                      : globalFnStore(sub, clipboard.data.cfn);
    if (!stored) {
      POPUP_WARNING(STR_MODEL_MEMORY_FULL);
      return;
    }
    storageDirty(eeFlags);
  }
  else if (result == STR_CLEAR) {
    if (eeFlags == EE_MODEL)
      clearCustomFn(sub);
    else
      clearGlobalFn(sub);
  }
  else if (result == STR_INSERT) {
    bool inserted = (eeFlags == EE_MODEL) ? insertCustomFn(sub)
                                          : insertGlobalFn(sub);
    if (!inserted) POPUP_WARNING(STR_MODEL_MEMORY_FULL);
  }
  else if (result == STR_DELETE) {
    if (eeFlags == EE_MODEL) {
      deleteCustomFn(sub);
    } else {
      deleteGlobalFn(sub);
    }
  }
}

void onAdjustGvarSourceLongEnterPress(const char * result)
{
  CustomFunctionData * cfn = customFnAddress(menuVerticalPosition);

  if (result == STR_CONSTANT) {
    CFN_GVAR_MODE(cfn) = FUNC_ADJUST_GVAR_CONSTANT;
    CFN_PARAM(cfn) = 0;
    storageDirty(EE_MODEL);
  }
  else if (result == STR_MIXSOURCE) {
    CFN_GVAR_MODE(cfn) = FUNC_ADJUST_GVAR_SOURCE;
    CFN_PARAM(cfn) = 0;
    storageDirty(EE_MODEL);
  }
  else if (result == STR_MIXSOURCERAW) {
    CFN_GVAR_MODE(cfn) = FUNC_ADJUST_GVAR_SOURCERAW;
    CFN_PARAM(cfn) = 0;
    storageDirty(EE_MODEL);
  }
  else if (result == STR_GLOBALVAR) {
    CFN_GVAR_MODE(cfn) = FUNC_ADJUST_GVAR_GVAR;
    CFN_PARAM(cfn) = 0;
    storageDirty(EE_MODEL);
  }
  else if (result == STR_INCDEC) {
    CFN_GVAR_MODE(cfn) = FUNC_ADJUST_GVAR_INCDEC;
    CFN_PARAM(cfn) = 0;
    storageDirty(EE_MODEL);
  }
}

enum CustomFunctionsItems {
  ITEM_CUSTOM_FUNCTIONS_SWITCH,
  ITEM_CUSTOM_FUNCTIONS_FUNCTION,
  ITEM_CUSTOM_FUNCTIONS_PARAM1,
  ITEM_CUSTOM_FUNCTIONS_PARAM2,
  ITEM_CUSTOM_FUNCTIONS_REPEAT,
  ITEM_CUSTOM_FUNCTIONS_ENABLE,
  ITEM_CUSTOM_FUNCTIONS_COUNT,
  ITEM_CUSTOM_FUNCTIONS_LAST = ITEM_CUSTOM_FUNCTIONS_COUNT - 1
};

static bool isAssignableFunctionAvailableSorted(int value)
{
  return isAssignableFunctionAvailable(cfn_sorted[value]);
}

void menuSpecialFunctions(event_t event, CustomFunctionData * functions, CustomFunctionsContext * functionsContext)
{
  int sub = menuVerticalPosition;
  uint8_t eeFlags = (functionsContext == &modelFunctionsContext) ? EE_MODEL : EE_GENERAL;
  bool isModelFn = (eeFlags == EE_MODEL);

  // A function adjusting a GVar needs it allocated (the mixer cannot):
  // done once the field being edited is committed
  if (s_editMode <= 0) gvarsAllocReferenced();

  // Reclaim trailing empty slots when exiting edit mode
  if (event == EVT_KEY_BREAK(KEY_EXIT) || event == EVT_KEY_LONG(KEY_EXIT)) {
    if (isModelFn) customFnRemoveEmpty();
    else           globalFnRemoveEmpty();
  }

  if (menuHorizontalPosition<0 && event==EVT_KEY_LONG(KEY_ENTER)) {
    CustomFunctionData *cfn = isModelFn ? customFnAddress(sub) : globalFnAddress(sub);
    uint8_t fnCount = isModelFn ? getCustomFnCount() : getGlobalFnCount();
    if (!CFN_EMPTY(cfn))
      POPUP_MENU_ADD_ITEM(STR_COPY);
    if (clipboard.type == CLIPBOARD_TYPE_CUSTOM_FUNCTION && isAssignableFunctionAvailable(clipboard.data.cfn.func))
      POPUP_MENU_ADD_ITEM(STR_PASTE);
    if (!CFN_EMPTY(cfn) && fnCount < MAX_SPECIAL_FUNCTIONS)
      POPUP_MENU_ADD_ITEM(STR_INSERT);
    if (!CFN_EMPTY(cfn))
      POPUP_MENU_ADD_ITEM(STR_CLEAR);
    for (int i=sub+1; i<fnCount; i++) {
      CustomFunctionData *fi = isModelFn ? customFnAddress(i) : globalFnAddress(i);
      if (!CFN_EMPTY(fi)) {
        POPUP_MENU_ADD_ITEM(STR_DELETE);
        break;
      }
    }
    POPUP_MENU_START(onCustomFunctionsMenu);
  }

  for (int i=0; i<NUM_BODY_LINES; i++) {
    coord_t y = MENU_HEADER_HEIGHT + 1 + i*FH;
    int k = i+menuVerticalOffset;

    drawStringWithIndex(0, y, isModelFn ? STR_SF : STR_GF, k+1, (sub==k && menuHorizontalPosition<0) ? INVERS : 0);

    // Grow arena on demand when editing
    if (sub==k && s_editMode>0) {
      if (isModelFn) {
        if (!customFnAllocAt(k)) {  // arena full
          s_editMode = 0;
          POPUP_WARNING(STR_MODEL_MEMORY_FULL);
        }
        functions = customFnAddress(0);  // base may have shifted
      } else {
        if (!globalFnAllocAt(k)) {  // arena full
          s_editMode = 0;
          POPUP_WARNING(STR_MODEL_MEMORY_FULL);
        }
        functions = globalFnAddress(0);  // base may have shifted
      }
    }
    CustomFunctionData * cfn = isModelFn ? customFnAddress(k) : globalFnAddress(k);
    uint8_t func = CFN_FUNC(cfn);
    for (uint8_t j=0; j<6; j++) {
      uint8_t attr = ((sub==k && menuHorizontalPosition==j) ? ((s_editMode>0) ? BLINK|INVERS : INVERS) : 0);
      uint8_t active = (attr && s_editMode>0);
      switch (j) {
        case ITEM_CUSTOM_FUNCTIONS_SWITCH:
          if(cfn->swtch.isNone()) CFN_ACTIVE(cfn) = 0; // Disable new function by default
          drawSwitch(MODEL_SPECIAL_FUNC_1ST_COLUMN, y, cfn->swtch, attr | (functionsContext->isFunctionSwitchActive(k) ? BOLD : 0));
          if (active || AUTOSWITCH_ENTER_LONG()) {
            if (event == EVT_KEY_LONG(KEY_ENTER)) killEvents(event);
            cfn->swtch = checkIncDecSwitch(event, cfn->swtch, SWMASK_ALL, eeFlags, isSwitchAvailableInCustomFunctions);
          }
          if (func == FUNC_OVERRIDE_CHANNEL && !isModelFn) {
            func = CFN_FUNC(cfn) = func+1;
          }
          break;

        case ITEM_CUSTOM_FUNCTIONS_FUNCTION:
          if (CFN_SWITCH(cfn)) {
            lcdDrawText(MODEL_SPECIAL_FUNC_2ND_COLUMN, y, funcGetLabel(func), attr);
            if (active) {
              Functions newFunc = cfn_sorted[checkIncDec(event, getFuncSortIdx(CFN_FUNC(cfn)), 0, FUNC_MAX-1, eeFlags, isAssignableFunctionAvailableSorted)];
              // If changing from Lua script then reload to remove old reference
              if ((CFN_FUNC(cfn) == FUNC_PLAY_SCRIPT || CFN_FUNC(cfn) == FUNC_RGB_LED) && newFunc != FUNC_PLAY_SCRIPT && newFunc != FUNC_RGB_LED)
                LUA_LOAD_MODEL_SCRIPTS();
              func = CFN_FUNC(cfn) = newFunc;
              if (checkIncDec_Ret) CFN_RESET(cfn);
            }
          }
          else {
            j = ITEM_CUSTOM_FUNCTIONS_LAST; // skip other fields
            if (sub==k && menuHorizontalPosition > 0) {
              repeatLastCursorMove(event);
            }
          }
          break;

        case ITEM_CUSTOM_FUNCTIONS_PARAM1:
        {
          int8_t maxParam = MAX_OUTPUT_CHANNELS-1;
#if defined(OVERRIDE_CHANNEL_FUNCTION)
          if (func == FUNC_OVERRIDE_CHANNEL) {
            putsChn(lcdNextPos, y, CFN_CH_INDEX(cfn)+1, attr);
          }
          else
#endif
          if (func == FUNC_TRAINER) {
            maxParam = MAX_STICKS + 1;
            uint8_t param = CFN_CH_INDEX(cfn);
            if (param == 0)
              lcdDrawText(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, STR_STICKS, attr);
            else if (param == MAX_STICKS + 1)
              lcdDrawText(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, STR_CHANS, attr);
            else
              drawSource(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, SourceRef_(SOURCE_TYPE_STICK, (uint16_t)(param - 1)), attr);
          }
#if defined(GVARS)
          else if (func == FUNC_ADJUST_GVAR) {
            if (validateSFGV(cfn)) storageDirty(eeFlags);
            maxParam = getGVarCount()-1;
            drawStringWithIndex(lcdNextPos + 2, y, STR_GV, CFN_GVAR_INDEX(cfn)+1, attr);
            if (active) CFN_GVAR_INDEX(cfn) = checkIncDec(event, CFN_GVAR_INDEX(cfn), 0, maxParam, eeFlags);
            break;
          }
#endif
          else if (func == FUNC_SET_TIMER) {
            if (timersSetupCount()> 0) {
              maxParam = TIMERS-1;
              drawStringWithIndex(lcdNextPos, y, STR_TIMER, CFN_TIMER_INDEX(cfn)+1, attr);
              if (active) CFN_TIMER_INDEX(cfn) = checkIncDec(event, CFN_TIMER_INDEX(cfn), 0, maxParam, eeFlags, isTimerSourceAvailable);
            } else {
              lcdDrawText(lcdNextPos + FW, y, STR_NO_TIMERS, 0);
              if (attr)
                repeatLastCursorHorMove(event);
            }
            break;
          }
          else if (attr) {
            repeatLastCursorMove(event);
          }
          if (active) CHECK_INCDEC_MODELVAR_ZERO(event, CFN_CH_INDEX(cfn), maxParam);
          break;
        }

        case ITEM_CUSTOM_FUNCTIONS_PARAM2:
        {
          INCDEC_DECLARE_VARS(eeFlags);
          int16_t val_displayed = CFN_PARAM(cfn);
          int16_t val_min = 0;
          int16_t val_max = 255;
          bool sourceHandled = false;
          if (func == FUNC_RESET) {
            val_max = FUNC_RESET_PARAM_FIRST_TELEM+lastUsedTelemetryIndex();
            int param = CFN_PARAM(cfn);
            if (param < FUNC_RESET_PARAM_FIRST_TELEM) {
              lcdDrawTextAtIndex(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, STR_VFSWRESET, param, attr);
            }
            else {
              TelemetrySensor * sensor = & g_model.telemetrySensors[param-FUNC_RESET_PARAM_FIRST_TELEM];
              lcdDrawSizedText(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, sensor->label, TELEM_LABEL_LEN, attr);
            }
            if (active) INCDEC_ENABLE_CHECK(functionsContext == &globalFunctionsContext ? isSourceAvailableInGlobalResetSpecialFunction : isSourceAvailableInResetSpecialFunction);
          }
#if defined(OVERRIDE_CHANNEL_FUNCTION)
          else if (func == FUNC_OVERRIDE_CHANNEL) {
            getMixSrcRange(SourceRef_(SOURCE_TYPE_CHANNEL, 0), val_min, val_max);
            lcdDrawNumber(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, val_displayed, attr|LEFT);
          }
#endif
#if defined(DANGEROUS_MODULE_FUNCTIONS)
          else if (func >= FUNC_RANGECHECK && func <= FUNC_BIND) {
            val_max = NUM_MODULES-1;
            const char *text[] = {"Int.", "Ext."};
            lcdDrawTextAtIndex(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, text, CFN_PARAM(cfn), attr);
          }
#endif
          else if (func == FUNC_SET_TIMER) {
            if (timersSetupCount() > 0) {
              getMixSrcRange(SourceRef_(SOURCE_TYPE_TIMER, 0), val_min, val_max);
              drawTimer(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, val_displayed, attr|LEFT|TIMEHOUR, attr);
            } else if (attr) {
              repeatLastCursorHorMove(event);
            }
          }
          else if (func == FUNC_PLAY_SOUND) {
            val_max = AU_SPECIAL_SOUND_LAST-AU_SPECIAL_SOUND_FIRST-1;
            lcdDrawTextAtIndex(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, STR_FUNCSOUNDS, val_displayed, attr);
          }
          else if (func == FUNC_SET_SCREEN) {
            val_min = 0;
            val_max = 4;
            lcdDrawNumber(MODEL_SPECIAL_FUNC_3RD_COLUMN + 3*FW, y, val_displayed, attr|LEFT);
          }
#if defined(HAPTIC)
          else if (func == FUNC_HAPTIC) {
            val_max = 3;
            lcdDrawNumber(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, val_displayed, attr|LEFT);
          }
#endif
          else if (func == FUNC_PLAY_TRACK || func == FUNC_BACKGND_MUSIC || func == FUNC_PLAY_SCRIPT) {
            coord_t x = MODEL_SPECIAL_FUNC_3RD_COLUMN;
            if (ZEXIST(cfn->play.name))
              lcdDrawSizedText(x, y, cfn->play.name, sizeof(cfn->play.name), attr);
            else
              lcdDrawTextAtIndex(x, y, STR_VCSWFUNC, 0, attr);
            if (active && event==EVT_KEY_BREAK(KEY_ENTER)) {
              s_editMode = 0;
              char directory[256];
              if (func==FUNC_PLAY_SCRIPT) {
                strcpy(directory, SCRIPTS_FUNCS_PATH);
              }
              else {
                strcpy(directory, SOUNDS_PATH);
                strncpy(directory+SOUNDS_PATH_LNG_OFS, currentLanguagePack->id, 2);
              }
              if (sdListFiles(directory, func==FUNC_PLAY_SCRIPT ? SCRIPTS_EXT : SOUNDS_EXT, sizeof(cfn->play.name), cfn->play.name)) {
                POPUP_MENU_START(onCustomFunctionsFileSelectionMenu);
              }
              else {
                POPUP_WARNING(func==FUNC_PLAY_SCRIPT ? STR_NO_SCRIPTS_ON_SD : STR_NO_SOUNDS_ON_SD);
              }
            }
            break;
          }
          else if (func == FUNC_PLAY_VALUE) {
            drawSource(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, cfn->all.val.source, attr);
            if (active) {
              cfn->all.val.source = checkIncDecSource(event, cfn->all.val.source, SRCMASK_ALL,
                                                      isSourceAvailable);
            }
            break;
          }
          else if (func == FUNC_VOLUME) {
            drawSource(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, cfn->all.val.source, attr);
            if (active) {
              cfn->all.val.source = checkIncDecSource(event, cfn->all.val.source, SRCMASK_ALL,
                                                      isSourceAvailableForBacklightOrVolume);
            }
            break;
          }
          else if (func == FUNC_LOGS) {
            val_min = SD_LOGS_PERIOD_MIN; 
            val_max = SD_LOGS_PERIOD_MAX;

            if (!val_displayed) {
              val_displayed = CFN_PARAM(cfn) = SD_LOGS_PERIOD_DEFAULT;
            }

            lcdDrawNumber(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, val_displayed, attr|PREC1|LEFT);
            lcdDrawChar(lcdLastRightPos, y, 's');
          }
          else if (func == FUNC_BACKLIGHT) {
            drawSource(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, cfn->all.val.source, attr);
            if (active) {
              cfn->all.val.source = checkIncDecSource(event, cfn->all.val.source, SRCMASK_ALL,
                                                      isSourceAvailableForBacklightOrVolume);
            }
            break;
          }
#if defined(GVARS)
          else if (func == FUNC_ADJUST_GVAR) {
            switch (CFN_GVAR_MODE(cfn)) {
              case FUNC_ADJUST_GVAR_CONSTANT:
              {
                val_displayed = (int16_t)CFN_PARAM(cfn);
                getMixSrcRange(SourceRef_(SOURCE_TYPE_GVAR, (uint16_t)CFN_GVAR_INDEX(cfn)), val_min, val_max);
                drawGVarValue(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, CFN_GVAR_INDEX(cfn), val_displayed, attr|LEFT);
                break;
              }
              case FUNC_ADJUST_GVAR_SOURCE:
              case FUNC_ADJUST_GVAR_SOURCERAW:
                drawSource(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, cfn->all.val.source, attr);
                if (active) {
                  cfn->all.val.source = checkIncDecSource(event, cfn->all.val.source, SRCMASK_ALL,
                                                          isSourceAvailable);
                }
                sourceHandled = true;
                break;
              case FUNC_ADJUST_GVAR_GVAR:
                val_max = getGVarCount()-1;
                drawStringWithIndex(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, STR_GV, val_displayed+1, attr);
                break;
              default: // FUNC_ADJUST_GVAR_INC
                getMixSrcRange(SourceRef_(SOURCE_TYPE_GVAR, (uint16_t)CFN_GVAR_INDEX(cfn)), val_min, val_max);
                getGVarIncDecRange(val_min, val_max);
                lcdDrawText(MODEL_SPECIAL_FUNC_3RD_COLUMN, y, (val_displayed < 0 ? "-= " : "+= "), attr);
                drawGVarValue(lcdNextPos, y, CFN_GVAR_INDEX(cfn), abs(val_displayed), attr|LEFT);
                break;
            }
          }
#endif
          else if (attr) {
            repeatLastCursorMove(event);
          }

          if (!sourceHandled && (active || event==EVT_KEY_LONG(KEY_ENTER))) {
            CFN_PARAM(cfn) = CHECK_INCDEC_PARAM(event, val_displayed, val_min, val_max);
            if (func == FUNC_ADJUST_GVAR && attr && event==EVT_KEY_LONG(KEY_ENTER)) {
              if (CFN_GVAR_MODE(cfn) != FUNC_ADJUST_GVAR_CONSTANT)
                POPUP_MENU_ADD_ITEM(STR_CONSTANT);
              if (CFN_GVAR_MODE(cfn) != FUNC_ADJUST_GVAR_SOURCE)
                POPUP_MENU_ADD_ITEM(STR_MIXSOURCE);
              if (CFN_GVAR_MODE(cfn) != FUNC_ADJUST_GVAR_SOURCERAW)
                POPUP_MENU_ADD_ITEM(STR_MIXSOURCERAW);
              if (CFN_GVAR_MODE(cfn) != FUNC_ADJUST_GVAR_GVAR)
                POPUP_MENU_ADD_ITEM(STR_GLOBALVAR);
              if (CFN_GVAR_MODE(cfn) != FUNC_ADJUST_GVAR_INCDEC)
                POPUP_MENU_ADD_ITEM(STR_INCDEC);
              POPUP_MENU_START(onAdjustGvarSourceLongEnterPress);
              s_editMode = EDIT_MODIFY_FIELD;
            }
          }
          break;
        }

        case ITEM_CUSTOM_FUNCTIONS_REPEAT:
          if (HAS_REPEAT_PARAM(func)) {
            if (func == FUNC_PLAY_SCRIPT || func == FUNC_RGB_LED) {
              lcdDrawText(MODEL_SPECIAL_FUNC_4TH_COLUMN+2, y, (CFN_PLAY_REPEAT(cfn) == 0) ? "On" : "1x", attr);
              if (active) CFN_PLAY_REPEAT(cfn) = checkIncDec(event, CFN_PLAY_REPEAT(cfn), 0, 1, eeFlags);
            }
            else {
              if (CFN_PLAY_REPEAT(cfn) == 0) {
                lcdDrawText(MODEL_SPECIAL_FUNC_4TH_COLUMN+2, y, "1x", attr);
              }
              else if (CFN_PLAY_REPEAT(cfn) == CFN_PLAY_REPEAT_NOSTART) {
                lcdDrawChar(MODEL_SPECIAL_FUNC_4TH_COLUMN-1, y, '!', attr);
                lcdDrawText(MODEL_SPECIAL_FUNC_4TH_COLUMN+2, y, "1x", attr);
              }
              else {
                lcdDrawNumber(MODEL_SPECIAL_FUNC_4TH_COLUMN+2+FW, y, CFN_PLAY_REPEAT(cfn)*CFN_PLAY_REPEAT_MUL, attr|RIGHT);
                lcdDrawChar(MODEL_SPECIAL_FUNC_4TH_COLUMN+2+FW, y, 's', attr);
              }
              if (active)
                CFN_PLAY_REPEAT(cfn) = checkIncDec(event, CFN_PLAY_REPEAT(cfn)==CFN_PLAY_REPEAT_NOSTART?-1:CFN_PLAY_REPEAT(cfn),
                                                   -1,
                                                   (func == FUNC_SET_SCREEN ? 0 : 60/CFN_PLAY_REPEAT_MUL),
                                                   eeFlags);
            }
          }
          else if (attr) {
            repeatLastCursorMove(event);
          }
          break;

        case ITEM_CUSTOM_FUNCTIONS_ENABLE:
          drawCheckBox(MODEL_SPECIAL_FUNC_4TH_COLUMN_ONOFF, y, CFN_ACTIVE(cfn),
                       attr);
          if (active) {
            CFN_ACTIVE(cfn) = checkIncDec(event, CFN_ACTIVE(cfn), 0, 1, eeFlags);
            if (checkIncDec_Ret && (func == FUNC_PLAY_SCRIPT)) {
              LUA_LOAD_MODEL_SCRIPTS();
            }
          }
          break;
      }
    }
  }
}

void menuModelSpecialFunctions(event_t event)
{
  uint8_t sfCount = min<uint8_t>(getCustomFnCount() + 1, MAX_SPECIAL_FUNCTIONS);
  MENU(STR_MENUCUSTOMFUNC, menuTabModel, MENU_MODEL_SPECIAL_FUNCTIONS, sfCount, { NAVIGATION_LINE_BY_LINE|5/*repeated*/ });
  return menuSpecialFunctions(event, customFnAddress(0), &modelFunctionsContext);
}
