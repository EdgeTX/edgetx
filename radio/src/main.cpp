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

#include "hal/adc_driver.h"
#include "hal/storage.h"
#include "hal/abnormal_reboot.h"
#include "hal/usb_driver.h"
#include "hal/audio_driver.h"

#include "edgetx.h"
#include "lua/lua_states.h"

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
#include "targets/st16/g11p_idle_sleep.h"
#include "targets/st16/g11p_meter.h"
extern "C" void vApplicationIdleHook(void)
{
  g11pIdleSleep();
}
#endif

#if defined(LIBOPENUI)
#include "LvglWrapper.h"
#include "view_main.h"
#include "startup_shutdown.h"
#include "theme_manager.h"
#include "etx_lv_theme.h"
#endif

#if defined(CLI)
#include "cli.h"
#endif

#if defined(LUA)
#include "lua/lua_event.h"
#endif

#if defined(AUDIO)
uint8_t currentSpeakerVolume = 255;
uint8_t requiredSpeakerVolume = 255;
#endif

uint8_t currentBacklightBright = 0;
uint8_t requiredBacklightBright = 0;
uint8_t mainRequestFlags = 0;

static bool _usbDisabled = false;

#if defined(LIBOPENUI)
static Menu* _usbMenu = nullptr;

void closeUsbMenu()
{
  if (_usbMenu && !usbPlugged()) {
    // USB has been unplugged meanwhile
    _usbMenu->deleteLater();
  }
}

void openUsbMenu()
{
  if (_usbMenu || _usbDisabled) return;

  _usbMenu = new Menu();

  _usbMenu->setCloseHandler([]() { _usbMenu = nullptr; });

  _usbMenu->setCancelHandler([]() {
    if (usbPlugged() && (getSelectedUsbMode() == USB_UNSELECTED_MODE)) {
      TRACE("disable USB");
      _usbDisabled = true;
    }
  });

  _usbMenu->setTitle("USB");
  _usbMenu->addLine(STR_USB_JOYSTICK, [] {
    TRACE("USB set joystick");
    setSelectedUsbMode(USB_JOYSTICK_MODE);
  });
  _usbMenu->addLine(STR_USB_MASS_STORAGE, [] {
    TRACE("USB mass storage");
    setSelectedUsbMode(USB_MASS_STORAGE_MODE);
  });
#if defined(USB_SERIAL)
  _usbMenu->addLine(STR_USB_SERIAL, [] {
    TRACE("USB serial");
    setSelectedUsbMode(USB_SERIAL_MODE);
  });
#endif
}

#else

void onUSBConnectMenu(const char *result)
{
  if (result == STR_USB_MASS_STORAGE) {
    setSelectedUsbMode(USB_MASS_STORAGE_MODE);
  } else if (result == STR_USB_JOYSTICK) {
    setSelectedUsbMode(USB_JOYSTICK_MODE);
  }
#if defined(USB_SERIAL)
  else if (result == STR_USB_SERIAL) {
    setSelectedUsbMode(USB_SERIAL_MODE);
  }
#endif
  else if (result == STR_EXIT) {
    _usbDisabled = true;
  }
}

void openUsbMenu()
{
  if (popupMenuHandler != onUSBConnectMenu) {
    POPUP_MENU_TITLE(STR_SELECT_MODE);
#if defined(USB_SERIAL)
    POPUP_MENU_START(onUSBConnectMenu, 3, STR_USB_JOYSTICK, STR_USB_MASS_STORAGE, STR_USB_SERIAL);
#else
    POPUP_MENU_START(onUSBConnectMenu, 2, STR_USB_JOYSTICK, STR_USB_MASS_STORAGE);
#endif
  }
}

void closeUsbMenu()
{
  CLEAR_POPUP();
}

#endif

#if defined(COLORLCD)
static UsbSDConnected* usbConnectedWindow = nullptr;
#endif

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
extern bool g11pBeginUsbReload();
extern bool g11pUsbSettingsMatch();
extern bool g11pUsbStorageRelease(bool resume);

static void g11pFinishStorage(bool failed)
{
  // The mixer normally services the watchdog and the ADC during USB. Pause
  // just for the reload, before storageReadAll clears the radio settings.
  usbStop();
  setSelectedUsbMode(USB_UNSELECTED_MODE);
  watchdogSuspend(2000);
  pulsesStop();
  const bool allowed = g11pBeginUsbReload();
  edgeTxResume(); // postModelLoad restarts the mixer under the RF lock
  const bool same = g11pUsbSettingsMatch();
  usbConnectedWindow->deleteLater();
  usbConnectedWindow = nullptr;
  if (!g11pUsbStorageRelease(allowed && same))
    POPUP_BUBBLE("RF off: restart TX", 6000, 300);
  else if (failed)
    POPUP_BUBBLE("USB SD start failed", 4000, 300);
}
#endif

void handleUsbConnection()
{
#if defined(STM32) && !defined(SIMU)

  static bool _pluggedUsb = false;

  if (_pluggedUsb && !usbPlugged()) {
    TRACE("USB unplugged");
    closeUsbMenu();
    _pluggedUsb = false;
#if defined(RADIO_G11P) && !defined(BOOT)
    // Cable removed between a menu selection and the next USB start.
    if (!usbStarted()) setSelectedUsbMode(USB_UNSELECTED_MODE);
#endif
  } else if (!_pluggedUsb && usbPlugged()) {
    TRACE("USB plugged");
    _pluggedUsb = true;
    _usbDisabled = false;
  }

  if (!_usbDisabled && !usbStarted() && usbPlugged()) {
    if (getSelectedUsbMode() == USB_UNSELECTED_MODE) {
      if (g_eeGeneral.USBMode == USB_UNSELECTED_MODE) {
        openUsbMenu();
      } else {
        setSelectedUsbMode(g_eeGeneral.USBMode);
      }
    }

    // Mode might have been selected in previous block
    // so re-evaluate the condition
    if (getSelectedUsbMode() != USB_UNSELECTED_MODE) {
      if (getSelectedUsbMode() == USB_MASS_STORAGE_MODE) {
        edgeTxClose(false);
#if defined(COLORLCD)
        usbConnectedWindow = new UsbSDConnected();
#endif
      }
#if defined(USB_SERIAL)
      else if (getSelectedUsbMode() == USB_SERIAL_MODE) {
        serialInit(SP_VCP, serialGetMode(SP_VCP));
      }
#endif

      usbStart();
#if defined(RADIO_G11P) && !defined(BOOT)
      if (usbConnectedWindow && !usbStarted()) {
        _usbDisabled = true;
        g11pFinishStorage(true);
        return;
      }
#endif
      TRACE("USB started");
    }
  }

  if (usbStarted() && !usbPlugged()) {
#if defined(RADIO_G11P) && !defined(BOOT)
    if (usbConnectedWindow) {
      g11pFinishStorage(false);
      return;
    }
#endif
    usbStop();
    TRACE("USB stopped");
    if (getSelectedUsbMode() == USB_MASS_STORAGE_MODE) {
      edgeTxResume();
#if defined(COLORLCD)
      usbConnectedWindow->deleteLater();
      usbConnectedWindow = nullptr;
#else
      pushEvent(EVT_ENTRY);
#endif
    } else if (getSelectedUsbMode() == USB_SERIAL_MODE) {
      serialStop(SP_VCP);
    }
    TRACE("reset selected USB mode");
    setSelectedUsbMode(USB_UNSELECTED_MODE);
  }
#endif  // defined(STM32) && !defined(SIMU)
}

void checkSpeakerVolume()
{
#if defined(AUDIO)
  if (currentSpeakerVolume != requiredSpeakerVolume) {
    currentSpeakerVolume = requiredSpeakerVolume;
#if !defined(SOFTWARE_VOLUME)
    audioSetVolume(currentSpeakerVolume);
#endif
  }
#endif
}

#if defined(USE_HATS_AS_KEYS)
void checkHatsAsKeys()
{
  uint8_t hatsMode = g_model.hatsMode == HATSMODE_GLOBAL ? g_eeGeneral.hatsMode
                                                         : g_model.hatsMode;

  static bool oldHatsModeKeys = hatsMode == HATSMODE_KEYS_ONLY;

  if (hatsMode == HATSMODE_TRIMS_ONLY) {
    setHatsAsKeys(false);
  }

  if (hatsMode == HATSMODE_KEYS_ONLY) {
    setHatsAsKeys(true);
  }

  bool hatsModeKeys = getHatsAsKeys();

  if (hatsModeKeys == oldHatsModeKeys) return;

  oldHatsModeKeys = !oldHatsModeKeys;

  audioKeyPress();
  POPUP_BUBBLE(hatsModeKeys ? STR_HATSMODE_KEYS : STR_HATSMODE_TRIMS, 2000);
}
#endif

void checkStorageUpdate()
{
#if defined(RTC_BACKUP_RAM) && !defined(SIMU)
  if (TIME_TO_BACKUP_RAM()) {
    if (!UNEXPECTED_SHUTDOWN()) {
      rambackupWrite();
    }
    rambackupDirtyMsk = 0;
  }
#endif
  if (TIME_TO_WRITE()) {
    storageCheck(false);
  }
}

#define BAT_AVG_SAMPLES 8

void checkBatteryAlarms()
{
  // TRACE("checkBatteryAlarms()");
  if (IS_TXBATT_WARNING()) {
    AUDIO_TX_BATTERY_LOW();
    // TRACE("checkBatteryAlarms(): battery low");
  }
}

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
namespace g11p_meter {
static volatile uint8_t reported = 0;
uint8_t runtimePercent() { return reported; }
} // namespace g11p_meter
#endif

void checkBattery()
{
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  static g11p_meter::Voltage voltage;
  static g11p_meter::Display meter;
  const uint16_t cv = getBatteryVoltage();
  g_vbat100mV = voltage.update(cv, g_vbat100mV);
  // Use the filtered ADC reading, not the decivolt-rounded alarm value.
  const int value = meter.update(cv, (90 + g_eeGeneral.vBatMin) * 10,
                                 (120 + g_eeGeneral.vBatMax) * 10);
  g11p_meter::reported = value < 0 ? 0 : uint8_t(value);
#else
  static uint32_t batSum;
  static uint8_t sampleCount;
  // filter battery voltage by averaging it
  if (g_vbat100mV == 0) {
    g_vbat100mV = (getBatteryVoltage() + 5) / 10;
    batSum = 0;
    sampleCount = 0;
  } else {
    batSum += getBatteryVoltage();
    // TRACE("checkBattery(): sampled = %d", getBatteryVoltage());
    if (++sampleCount >= BAT_AVG_SAMPLES) {
      g_vbat100mV = (batSum + BAT_AVG_SAMPLES * 5) / (BAT_AVG_SAMPLES * 10);
      batSum = 0;
      sampleCount = 0;
      // TRACE("checkBattery(): g_vbat100mV = %d", g_vbat100mV);
    }
  }
#endif
}

#if defined(RADIO_G11P) && defined(AFHDS3) && !defined(BOOT) && !defined(SIMU)
#include "pulses/afhds3.h"
#endif
void periodicTick_1s()
{
  checkBattery();
#if defined(RADIO_G11P) && defined(AFHDS3) && !defined(BOOT) && !defined(SIMU)
  const int change = afhds3::antDataNotice();
  if (change && !g_model.disableTelemetryWarning && !usbConnectedWindow &&
      isModuleAFHDS3(INTERNAL_MODULE)) {
    POPUP_BUBBLE(change < 0 ? "ANT voltage stale" : "ANT voltage back", 3000, 300);
    if (change < 0) AUDIO_ERROR_MESSAGE(AU_ERROR);
  }
#endif
}

void periodicTick_10s()
{
  checkBatteryAlarms();
#if defined(LUA)
  checkLuaMemoryUsage();
#endif
}

void periodicTick()
{
  static uint8_t count10s;
  static uint32_t lastTime;
  if ((get_tmr10ms() - lastTime) >= 100) {
    lastTime += 100;
    periodicTick_1s();
    if (++count10s >= 10) {
      count10s = 0;
      periodicTick_10s();
    }
  }
}

#if defined(GUI) && defined(COLORLCD)
void guiMain(event_t evt)
{
#if defined(LUA)
  uint32_t t0 = get_tmr10ms();
  static uint32_t lastLuaTime = 0;
  uint16_t interval = (lastLuaTime == 0 ? 0 : (t0 - lastLuaTime));
  lastLuaTime = t0;
  if (interval > maxLuaInterval) {
    maxLuaInterval = interval;
  }

  luaDoGc(lsWidgets, false);

  DEBUG_TIMER_START(debugTimerLua);
  luaTask(false);
  DEBUG_TIMER_STOP(debugTimerLua);

  t0 = get_tmr10ms() - t0;
  if (t0 > maxLuaDuration) {
    maxLuaDuration = t0;
  }
#endif

  LvglWrapper::instance()->run();
  MainWindow::instance()->run();

  bool mainViewRequested = (mainRequestFlags & (1u << REQUEST_MAIN_VIEW));
  if (mainViewRequested) {
    auto viewMain = ViewMain::instance();
    if (g_model.view < viewMain->getMainViewsCount()) {
      viewMain->setCurrentMainView(g_model.view);
      storageDirty(EE_MODEL);
    } else {
      g_model.view = viewMain->getCurrentMainView();
    }
    mainRequestFlags &= ~(1u << REQUEST_MAIN_VIEW);
  }

  bool screenshotRequested = (mainRequestFlags & (1u << REQUEST_SCREENSHOT));
  if (screenshotRequested) {
    writeScreenshot();
    mainRequestFlags &= ~(1u << REQUEST_SCREENSHOT);
  }
}
#elif defined(GUI)

bool handleGui(event_t event)
{
  bool refreshNeeded;
#if defined(LUA)
  bool isTelemView =
      menuHandlers[menuLevel] == menuViewTelemetry &&
      TELEMETRY_SCREEN_TYPE(selectedTelemView) == TELEMETRY_SCREEN_TYPE_SCRIPT;
  bool isStandalone = scriptInternalData[0].reference == SCRIPT_STANDALONE;
  if ((isTelemView || isStandalone) && event) {
    luaPushEvent(event);
  }
  refreshNeeded = luaTask(true);
  if (isTelemView)
    menuHandlers[menuLevel](event);
  else if (scriptInternalData[0].reference != SCRIPT_STANDALONE)
#endif
  // No foreground Lua script is running - clear the screen show normal menu
  {
    lcdClear();
    menuHandlers[menuLevel](event);
    drawStatusLine();
    refreshNeeded = true;
  }
  return refreshNeeded;
}

void guiMain(event_t evt)
{
  bool refreshNeeded = menuEvent || warningText || (popupMenuItemsCount > 0);
#if defined(LUA)
  // TODO better lua stopwatch
  uint32_t t0 = get_tmr10ms();
  static uint32_t lastLuaTime = 0;
  uint16_t interval = (lastLuaTime == 0 ? 0 : (t0 - lastLuaTime));
  lastLuaTime = t0;
  if (interval > maxLuaInterval) {
    maxLuaInterval = interval;
  }

  // run Lua scripts that don't use LCD (to use CPU time while LCD DMA is
  // running)
  luaTask(false);

  t0 = get_tmr10ms() - t0;
  if (t0 > maxLuaDuration) {
    maxLuaDuration = t0;
  }
#endif  // #if defined(LUA)

  // wait for LCD DMA to finish before continuing, because code from this point
  // is allowed to change the contents of LCD buffer
  //
  // WARNING: make sure no code above this line does any change to the LCD
  // display buffer!
  //
  lcdRefreshWait();

  if (menuEvent) {
    // we have a popupMenuActive entry or exit event
    if (menuEvent == EVT_ENTRY_UP) {
      menuVerticalPosition = menuVerticalPositions[menuLevel];
      menuVerticalOffset = menuVerticalOffsets[menuLevel];
    } else {
      menuVerticalPosition = 0;
      menuVerticalOffset = 0;
    }

    menuHorizontalPosition = 0;
    evt = menuEvent;
    menuEvent = 0;
  }

  if (isEventCaughtByPopup()) {
    refreshNeeded |= handleGui(0);
  } else {
    refreshNeeded |= handleGui(evt);
    evt = 0;
  }

  if (warningText) {
    // show warning on top of the normal menus
    DISPLAY_WARNING(evt);
  } else if (popupMenuItemsCount > 0) {
    // show popup menu on top of the normal menus
    const char *result = runPopupMenu(evt);
    if (result) {
      TRACE("popupMenuHandler(%s)", result);
      auto handler = popupMenuHandler;
      if (result != STR_UPDATE_LIST) CLEAR_POPUP();
      handler(result);
    }
  }

  if (refreshNeeded) lcdRefresh();

  if (mainRequestFlags & (1u << REQUEST_SCREENSHOT)) {
    writeScreenshot();
    mainRequestFlags &= ~(1u << REQUEST_SCREENSHOT);
  }
}
#endif

#if !defined(SIMU)
void initLoggingTimer();
#endif

void perMain()
{
  DEBUG_TIMER_START(debugTimerPerMain1);

  checkSpeakerVolume();

  if (
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
      !usbConnectedWindow &&
#endif
      (!usbPlugged() || (getSelectedUsbMode() == USB_UNSELECTED_MODE))) {
    checkStorageUpdate();

#if !defined(SIMU)       // use FreeRTOS software timer if radio firmware
    initLoggingTimer();  // initialize software timer for logging
#else
    logsWrite();  // call logsWrite the old way for simu
#endif
  }

  handleUsbConnection();

#if defined(SHARED_DSC_HEADPHONE_JACK)
  handleJackConnection();
#endif

  checkTrainerSettings();
  periodicTick();
  DEBUG_TIMER_STOP(debugTimerPerMain1);

  if (mainRequestFlags & (1u << REQUEST_FLIGHT_RESET)) {
    TRACE("Executing requested Flight Reset");
    flightReset();
    mainRequestFlags &= ~(1u << REQUEST_FLIGHT_RESET);
  }

  checkBacklight();

#if defined(USE_HATS_AS_KEYS)
  checkHatsAsKeys();
#endif

#if defined(RTC_BACKUP_RAM)
  if (UNEXPECTED_SHUTDOWN()) {
#if defined(COLORLCD)
    drawFatalErrorScreen(STR_EMERGENCY_MODE);
#else
    lcdClear();
    menuMainView(0);
    lcdRefresh();
#endif
    return;
  }
#endif

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  // Use actual ownership, not a second GPIO read. A detach edge cannot
  // remount the SD card while the MSC driver is still running.
  if (usbConnectedWindow) {
    LvglWrapper::instance()->run();
    usbConnectedWindow->checkEvents();
    return;
  }
#endif

  if ((!usbPlugged() || (getSelectedUsbMode() == USB_UNSELECTED_MODE)) &&
      SD_CARD_PRESENT() && !sdMounted()) {
    sdMount();
  }

  // In case the SD card is removed during the session
  if ((!usbPlugged() || (getSelectedUsbMode() == USB_UNSELECTED_MODE)) &&
      !SD_CARD_PRESENT() && !UNEXPECTED_SHUTDOWN()) {
    // TODO: implement for b/w
#if defined(COLORLCD)
    drawFatalErrorScreen(STR_NO_SDCARD);
    return;
#endif
  }

#if !defined(RADIO_G11P) || defined(BOOT) || defined(SIMU)
  if (usbPlugged() && getSelectedUsbMode() == USB_MASS_STORAGE_MODE) {
#if defined(LIBOPENUI)
    LvglWrapper::instance()->run();
    usbConnectedWindow->checkEvents();
#else
    // disable access to menus
    lcdClear();
    menuMainView(0);
    lcdRefresh();
#endif
    return;
  }
#endif

#if defined(MULTIMODULE)
  checkFailsafeMulti();
#endif

#if !defined(LIBOPENUI)
  event_t evt = getEvent();
#endif

#if defined(KEYS_GPIO_REG_BIND) && defined(BIND_KEY)
  bindButtonHandler(evt);
#endif

#if defined(GUI)
  DEBUG_TIMER_START(debugTimerGuiMain);
#if defined(LIBOPENUI)
  guiMain(0);
  // For color screens show a popup deferred from another task
  show_ui_popup();
  // Show GVAR popup
  if (gvarDisplayTimer > 0) {
    char s[30], *p;
    p = strAppendStringWithIndex(s, STR_GV, gvarLastChanged + 1);
    p = strAppend(p, " ", 1);
    p = strAppend(p, g_model.gvars[gvarLastChanged].name, LEN_GVAR_NAME);
    p = strAppend(p, " = ", 3);
    p = strAppendSigned(p, GVAR_VALUE(gvarLastChanged, getGVarFlightMode(mixerCurrentFlightMode, gvarLastChanged)));
    POPUP_BUBBLE(s, gvarDisplayTimer * 10, 200);
    gvarDisplayTimer = 0;
  }
#else
  guiMain(evt);
#endif
  DEBUG_TIMER_STOP(debugTimerGuiMain);
#endif

#if defined(PCBX9E) && !defined(SIMU)
  toplcdRefreshStart();
  setTopFirstTimer(getValue(MIXSRC_FIRST_TIMER + g_model.toplcdTimer));
  setTopSecondTimer(g_eeGeneral.globalTimer + sessionTimer);
  setTopRssi(TELEMETRY_RSSI());
  setTopBatteryValue(g_vbat100mV);
  setTopBatteryState(GET_TXBATT_BARS(10), IS_TXBATT_WARNING());
  toplcdRefreshEnd();
#endif

#if defined(INTERNAL_GPS)
  gpsWakeup();
#endif
}
