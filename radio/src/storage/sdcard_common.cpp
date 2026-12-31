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
#include "storage.h"
#include "sdcard_common.h"
#include "modelslist.h"
#include "model_init.h"
#include "mixer_program/model_programs.h"

#include "hal/abnormal_reboot.h"

#if defined(SIMU)
extern bool simuCreateDefaultSettings;
#endif

#if defined(COLORLCD)
  #include "layout.h"
  #include "theme_manager.h"
#endif

void getModelPath(char * path, const char * filename, const char* pathName)
{
  unsigned int len = strlen(pathName);
  strcpy(path, pathName);
  path[len] = '/';
  strcpy(&path[len + 1], filename);
}

#if defined(STORAGE_MODELSLIST)
static void forceSave()
{
  storageDirty(EE_GENERAL);
  storageDirty(EE_MODEL);
  storageCheck(true);
}
#endif

// Whether the file of the current model exists
static bool currentModelFileExists()
{
#if defined(STORAGE_MODELSLIST)
  char path[sizeof(MODELS_PATH) + LEN_MODEL_FILENAME + 1];
  getModelPath(path, g_eeGeneral.currModelFilename, MODELS_PATH);
  FILINFO fno;
  return f_stat(path, &fno) == FR_OK;
#else
  return modelExists(g_eeGeneral.currModel);
#endif
}

// After storageFormat(): write the default radio settings, and the default
// model only where there is no model file yet. Radio settings that cannot be
// read are no reason to lose a model: the current model is loaded from its
// file afterwards.
static void saveDefaults()
{
  storageDirty(EE_GENERAL);
  if (currentModelFileExists()) {
    storageDirtyMsk &= ~EE_MODEL;  // set by setModelDefaults()
  } else {
    storageDirty(EE_MODEL);
  }
  storageCheck(true);
}

static void storageFormat()
{
  sdCheckAndCreateDirectory(RADIO_PATH);
  sdCheckAndCreateDirectory(MODELS_PATH);
  generalDefault();
  setModelDefaults();
}

static void storageEraseAll()
{
  TRACE("storageEraseAll");

  // g_eeGeneral was zeroed, so restore display defaults
#if defined(COLORLCD)
  // the theme has not been loaded before
  ThemePersistance::instance()->loadDefaultTheme();
  g_eeGeneral.blOffBright = 20;
#elif defined(LCD_CONTRAST_DEFAULT)
  g_eeGeneral.contrast = LCD_CONTRAST_DEFAULT;
#endif

  // Init backlight mode before entering alert screens
  requiredBacklightBright = BACKLIGHT_FORCED_ON;

  ALERT(STR_STORAGE_WARNING, STR_BAD_RADIO_DATA, AU_BAD_RADIODATA);
  ALERT(STR_STORAGE_WARNING, STR_STORAGE_FORMAT, AU_NONE);

  storageFormat();
  saveDefaults();
}

void storageCheck(bool immediately)
{
  // Don't write anything to SD card if in EM
  if (UNEXPECTED_SHUTDOWN()) return;

  static constexpr uint8_t retryLimit = 10;

  static uint8_t retryRadioCount = 0;
  if (storageDirtyMsk & EE_GENERAL) {
    if (retryRadioCount < retryLimit) {
      TRACE("SD card write radio settings");
      const char * error = writeGeneralSettings();
      if (error) {
        TRACE("writeGeneralSettings error=%s", error);
        retryRadioCount += 1;
      } else {
        storageDirtyMsk &= ~EE_GENERAL;
        retryRadioCount = 0;
      }
    } else {
      // Reset timeout to next check
      storageDirtyTime10ms = get_tmr10ms();
      retryRadioCount = retryLimit / 2; // Retry again after timeout; but fewer times
      // TODO: provide some mechanism to alert user that SD card has serious error
    }
  }

#if defined(STORAGE_MODELSLIST)
  static uint8_t retryLabelsCount = 0;
  if (storageDirtyMsk & EE_LABELS) {
    if (retryLabelsCount < retryLimit) {
      TRACE("SD card write labels");
      const char * error = modelCellManager.save();
      if (error) {
        TRACE("writeLabels error=%s", error);
        retryLabelsCount += 1;
      } else {
        storageDirtyMsk &= ~EE_LABELS;
        retryLabelsCount = 0;
      }
    } else {
      // Reset timeout to next check
      storageDirtyTime10ms = get_tmr10ms();
      retryLabelsCount = retryLimit / 2; // Retry again after timeout; but fewer times
      // TODO: provide some mechanism to alert user that SD card has serious error
    }
  }
#endif

  static uint8_t retryModelCount = 0;
  if (storageDirtyMsk & EE_MODEL) {
    if (retryModelCount < retryLimit) {
      TRACE("SD card write model settings");
      const char * error = writeModel();
#if defined(STORAGE_MODELSLIST)
      modelCellManager.updateCurrentModelCell();
#endif
      if (error) {
        TRACE("writeModel error=%s", error);
        retryModelCount += 1;
      } else {
        storageDirtyMsk &= ~EE_MODEL;
        retryModelCount = 0;
      }
    } else {
      // Reset timeout to next check
      storageDirtyTime10ms = get_tmr10ms();
      retryModelCount = retryLimit / 2; // Retry again after timeout; but fewer times
      // TODO: provide some mechanism to alert user that SD card has serious error
    }
  }
}

#if defined(STORAGE_MODELSLIST)
const char * createModel()
{
  preModelLoad();

  char filename[LEN_MODEL_FILENAME+1];
  memset(filename, 0, sizeof(filename));
  strcpy(filename, MODEL_FILENAME_PATTERN);

  int index = findNextFileIndex(filename, LEN_MODEL_FILENAME, MODELS_PATH);
  if (index > 0) {
    setModelDefaults(index);
    memcpy(g_eeGeneral.currModelFilename, filename, sizeof(g_eeGeneral.currModelFilename));
    forceSave();
  }
  modelProgramsClear();

  postModelLoad(false);

  return g_eeGeneral.currModelFilename;
}
#endif

const char* loadModel(const char* filename, bool alarms, const char* filePath)
{
  preModelLoad();

  const char* error = readModel(filename, (uint8_t*)&g_model, sizeof(g_model), filePath);
  if (error) {
    TRACE("loadModel error=%s", error);

    // just get some clean memory state in "g_model"
    // so the mixer can run safely
    memset(&g_model, 0, sizeof(g_model));
    applyDefaultTemplate();

    storageCheck(true);
  }

  // A template has no programs
  if (error || strcmp(filePath, MODELS_PATH))
    modelProgramsClear();
  else
    modelProgramsLoad(filename);

  postModelLoad(error ? false : alarms);
  return error;
}

void storageReadAll()
{
  TRACE("storageReadAll");

  memset(&g_eeGeneral, 0, sizeof(g_eeGeneral));

#if defined(STORAGE_MODELSLIST)
  // Wipe models list in case
  // it's being reloaded after USB connection
  modelCellManager.clear();
#endif

  // Some radio defaults overriden by config loading:
  // - screens disabled by default:
  g_eeGeneral.modelCustomScriptsDisabled = true;
  
  if (loadRadioSettings() != nullptr) {
#if defined(SIMU)
    if (simuCreateDefaultSettings) {
      // Web simulator first run: silently create defaults without
      // STORAGE WARNING alert or calibration screen.
      simuCreateDefaultSettings = false;
      storageFormat();
      g_eeGeneral.chkSum = evalChkSum();
      saveDefaults();
    } else
#endif
    storageEraseAll();
  }
#if !defined(STORAGE_MODELSLIST)
  // also after new radio settings: the models are still there
  loadModelHeaders();
#endif

  if (g_eeGeneral.uiLanguage[0] == 0)
    generalDefaultUILanguage();
  currentLanguagePackIdx = getLanguageId(g_eeGeneral.ttsLanguage);
  currentLanguagePack = languagePacks[currentLanguagePackIdx];
#if defined(ALL_LANGS)
  uint8_t uiLangIdx = getLanguageId(g_eeGeneral.uiLanguage);
  currentLangStrings = langStrings[uiLangIdx];
  extern void setLanguageFont(int n);
  setLanguageFont(uiLangIdx);
#endif

#if defined(STORAGE_MODELSLIST)
  // and reload the list
  modelCellManager.load();

  // Current model filename is empty...
  // Let's fix it!
  if (strlen(g_eeGeneral.currModelFilename) == 0) {

    // sizeof(currModelFilename) == LEN_MODEL_FILENAME + 1
    // make sure it is terminated (see doc for strncpy())
    strncpy(g_eeGeneral.currModelFilename, DEFAULT_MODEL_FILENAME, LEN_MODEL_FILENAME);
    g_eeGeneral.currModelFilename[LEN_MODEL_FILENAME] = '\0';

    storageDirty(EE_GENERAL);
    storageCheck(true);
  }

  if (loadModel(g_eeGeneral.currModelFilename, false) != nullptr) {
    TRACE("No current model or SD card error");
  }
#else
  if (loadModel(g_eeGeneral.currModel, false) != nullptr) {
    TRACE("No current model or SD card error");
  }
#endif
}

#if !defined(COLORLCD)
void checkModelIdUnique(uint8_t index, uint8_t module)
{
  //TODO
}
#endif
