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
#include "battery_driver.h"
#include "boards/generic_stm32/rgb_leds.h"
#include "bsp_io.h"
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
#include "g11p_charge_screen.h"
#endif

#define  __BATTERY_DRIVER_C__

#define BATTERY_W 140
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
#define BATTERY_H 120
#define BATTERY_TOP 32
#else
#define BATTERY_H (LCD_H - 120)
#define BATTERY_TOP ((LCD_H - BATTERY_H)/2)
#endif
#define BATTERY_CONNECTOR_W 32
#define BATTERY_CONNECTOR_H 10
#define BATTERY_BORDER 4
#define BATTERY_W_INNER (BATTERY_W - 2*BATTERY_BORDER)
#define BATTERY_H_INNER (BATTERY_H - 2*BATTERY_BORDER)
#define BATTERY_TOP_INNER (BATTERY_TOP + BATTERY_BORDER)

#define UCHARGER_SAMPLING_CNT              10
#define UCHARGER_CHARGING_SAMPLING_CNT     10

typedef struct
{
  bool hasCharger : 1;
  bool isChargeEnd : 1;
  bool isChargerDetectionReady : 1;
  bool isChargingDetectionReady : 1;
  bool isHighCurrent : 1;
  uint8_t chargerSamplingCount;
  uint8_t chargingSamplingCount;
  uint8_t chargeEndSamplingCount;
} STRUCT_BATTERY_CHARGER;

STRUCT_BATTERY_CHARGER uCharger; // USB charger

void chargerDetection(STRUCT_BATTERY_CHARGER* charger, uint8_t chargerPinActive, uint8_t samplingCountThreshold)
{
  if ((charger->hasCharger && chargerPinActive) || (!charger->hasCharger && !chargerPinActive))
  {
    charger->chargerSamplingCount = 0;
  }
  else
  {
    charger->chargerSamplingCount++;
    if (charger->chargerSamplingCount >= samplingCountThreshold)
    {
      charger->chargerSamplingCount = 0;
      charger->hasCharger = !charger->hasCharger;
      charger->isChargerDetectionReady = true;
    }
  }
}

void resetChargeEndDetection(STRUCT_BATTERY_CHARGER* charger)
{
  charger->isChargeEnd = false;
  charger->isChargingDetectionReady = false;
  charger->chargingSamplingCount = 0;
  charger->isHighCurrent = false;
}

void chargeEndDetection(STRUCT_BATTERY_CHARGER* charger, uint8_t chargeEndPinActive, uint8_t samplingCountThreshold)
{
  if (charger->isChargeEnd)
  {
    if (chargeEndPinActive)
    {
      charger->chargingSamplingCount = 0;
      if (charger->isChargingDetectionReady)
      {
        charger->chargeEndSamplingCount = 0;
      }
      else
      {
        charger->chargeEndSamplingCount++;
        if (charger->chargeEndSamplingCount >= samplingCountThreshold)
        {
          charger->chargeEndSamplingCount = 0;
          charger->isChargingDetectionReady = true;
        }
      }
    }
    else
    {
      charger->chargeEndSamplingCount = 0;
      charger->chargingSamplingCount++;
      if (charger->chargingSamplingCount >= samplingCountThreshold)
      {
        charger->chargingSamplingCount = 0;
        charger->isChargeEnd = false;
        charger->isChargingDetectionReady = true;
      }
    }
  }
  else
  {
    if (!chargeEndPinActive)
    {
      charger->chargeEndSamplingCount = 0;
      if (charger->isChargingDetectionReady)
      {
        charger->chargingSamplingCount = 0;
      }
      else
      {
        charger->chargingSamplingCount++;
        if (charger->chargingSamplingCount >= samplingCountThreshold)
        {
          charger->chargingSamplingCount = 0;
          charger->isChargingDetectionReady = true;
        }
      }
    }
    else
    {
      charger->chargingSamplingCount = 0;
      charger->chargeEndSamplingCount++;
      if (charger->chargeEndSamplingCount >= samplingCountThreshold)
      {
        charger->chargeEndSamplingCount = 0;
        charger->isChargeEnd = true;
        charger->isChargingDetectionReady = true;
      }
    }
  }
}

uint16_t get_battery_charge_state()
{
  uint16_t state = CHARGE_UNKNOWN;

  chargerDetection(&uCharger, IS_UCHARGER_ACTIVE(), UCHARGER_SAMPLING_CNT);
  if (uCharger.isChargerDetectionReady)
  {
    if (uCharger.hasCharger)  // USB charger can be detected properly no matter it is enabled or not
    {
#if !defined(RADIO_G11P)
      ENABLE_UCHARGER();
#endif
      chargeEndDetection(&uCharger, IS_UCHARGER_CHARGE_END_ACTIVE(), UCHARGER_CHARGING_SAMPLING_CNT);
#if !defined(RADIO_G11P) || defined(SIMU) || defined(BOOT)
      // G11P PH6/PD4 and stock feedback events do not prove battery current
      // or termination. Keep the existing sampling and enable path above.
      if (uCharger.isChargingDetectionReady)
      {
        if (uCharger.isChargeEnd)
        {
          state = CHARGE_FINISHED;
        }
        else
        {
          state = CHARGE_STARTED;
        }
      }
#endif
    }
    else
    {
      resetChargeEndDetection(&uCharger);

      // Disable USB charger if it is not present, so that wireless charger can be detected properly
//      DISABLE_UCHARGER();
    }
  }

  return state;
}

bool isChargerActive()
{  
  while (!uCharger.isChargerDetectionReady)
  {
    get_battery_charge_state();
    delay_ms(10);
  }
  return uCharger.hasCharger;
}

void battery_charge_init()
{
  // USB charger status pins
  gpio_init(UCHARGER_GPIO, GPIO_IN, GPIO_PIN_SPEED_LOW);
  gpio_init(UCHARGER_CHARGE_END_GPIO, GPIO_IN_PD, GPIO_PIN_SPEED_LOW);

  // USB charger state init
#if !defined(RADIO_G11P)
  ENABLE_UCHARGER();
#endif
  uCharger.hasCharger = !IS_UCHARGER_ACTIVE();  // Init for sampling count works
  uCharger.isChargerDetectionReady = false;
  resetChargeEndDetection(&uCharger);
}

void ledChargingInfo(uint16_t chargeState) {
#if defined(LED_STRIP_GPIO) && defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  // The generic charge state is deliberately unknown on this board. Indicate
  // controller activity, never infer completion from the meter or USB voltage.
  (void)chargeState;
  static_assert(LED_STRIP_LENGTH == 2, "G11P uses two logical LED groups");
  static uint8_t next = 0;
  const auto state = g11pGetChargeScreenState();
  const bool running = state.active && !state.stopped;
  for (uint8_t i = 0; i < LED_STRIP_LENGTH; ++i)
    rgbSetLedColor(i, state.stopped ? 20 : 0, running && i == next ? 20 : 0, 0);
  rgbLedColorApply();
  next = running ? 1 - next : 0;
#elif defined(LED_STRIP_GPIO)
  static int ledIdx = LED_CHARGING_END;
  if (ledIdx == LED_CHARGING_END)
    ledIdx = LED_CHARGING_START;
  else
    ledIdx += LED_CHARGING_START > LED_CHARGING_END ? -1 : 1;
  for (uint8_t i = 0; i < LED_STRIP_LENGTH; i++) {
    uint8_t green = 0;
    if (CHARGE_FINISHED == chargeState) {
      if (LED_CHARGING_START > LED_CHARGING_END && i <= LED_CHARGING_START && i >= LED_CHARGING_END)
      {
        green = 20;
      }
      if (LED_CHARGING_START <= LED_CHARGING_END && i >= LED_CHARGING_START && i <= LED_CHARGING_END)
      {
        green = 20;
      }
    } else if (ledIdx == i) {
      green = 20;
    }
    rgbSetLedColor(i, 0, green, 0);
  }
  rgbLedColorApply();
#endif
}

static Window* chargeWindow = nullptr;

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
static lv_obj_t* stockRect(lv_obj_t* parent, int x, int y, int w, int h,
                           int radius, uint32_t rgb)
{
  auto obj = lv_obj_create(parent);
  lv_obj_remove_style_all(obj);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_radius(obj, radius, 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(rgb), 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  return obj;
}
static void drawStockGauge()
{
  constexpr int w = 124, h = 164, rim = 6;
  constexpr int x = (LCD_W - w) / 2, y = (LCD_H - h) / 2;
  static lv_obj_t *outline, *fill, *label, *shadow;
  if (!chargeWindow) {
    chargeWindow = new Window(MainWindow::instance(), {0, 0, LCD_W, LCD_H});
    auto root = chargeWindow->getLvObj();
    lv_obj_set_style_pad_all(root, 0, 0);
    lv_obj_set_style_border_width(root, 0, 0);
    lv_obj_set_style_bg_color(root, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    stockRect(root, x + (w - 36) / 2, y - 7, 36, 12, 5, 0xc4cbd0);
    outline = stockRect(root, x, y, w, h, 12, 0xc6cdd2);
    stockRect(root, x + 2, y + 2, w - 4, h - 4, 10, 0x87969f);
    stockRect(root, x + 4, y + 4, w - 8, h - 8, 8, 0x101715);
    fill = stockRect(root, x + rim, y + rim, w - rim * 2, 1, 5, 0x00853b);
    shadow = lv_label_create(root);
    label = lv_label_create(root);
    for (auto item : {shadow, label}) {
      lv_obj_remove_style_all(item);
      lv_obj_set_style_text_font(item, getFont(FONT(XL)), 0);
      lv_obj_set_style_text_color(item, item == label ? lv_color_white() : lv_color_hex(0x062711), 0);
      lv_obj_set_style_text_align(item, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_width(item, LCD_W);
      lv_obj_align(item, LV_ALIGN_CENTER, 0, item == label ? 0 : 2);
    }
  }
  const int pct = g11pStandbyPercent();
  const auto state = g11pGetChargeScreenState();
  const bool valid = pct >= 0 && pct <= 100;
  lv_obj_set_style_bg_color(outline, lv_color_hex(state.stopped ? 0xff514a :
                                                valid ? 0xc6cdd2 : 0xffbd54), 0);
  lv_obj_set_style_bg_color(fill, lv_color_hex(state.stopped ? 0x912427 : 0x00853b), 0);
  const int height = valid ? ((h - rim * 2) * pct + 50) / 100 : 0;
  if (height) {
    lv_obj_set_y(fill, y + h - rim - height);
    lv_obj_set_height(fill, height);
    lv_obj_clear_flag(fill, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(fill, LV_OBJ_FLAG_HIDDEN);
  }
  char value[8] = "--%";
  if (valid) snprintf(value, sizeof(value), "%d%%", pct);
  lv_label_set_text(shadow, value);
  lv_label_set_text(label, value);
}
#endif

void drawChargingInfo(uint16_t chargeState) {
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  (void)chargeState;
  drawStockGauge();
#else
  static lv_obj_t* battBox = nullptr;
  int h;
  LcdColorIndex color = COLOR_THEME_EDIT_INDEX;
  static int progress = -1;
  static StaticText* stateText = nullptr;
  const char* text;
  switch (chargeState) {
    case CHARGE_STARTED:
      progress += 1;
      if (progress > 4) progress = 0;
      text = STR_BATTERYCHARGING;
      h = ((BATTERY_H_INNER * progress) / 4);
      break;
    case CHARGE_FINISHED:
      text = STR_BATTERYFULL;
      h = BATTERY_H_INNER;
      break;
    default:
      text = STR_BATTERYNONE;
      h = BATTERY_H_INNER;
      color = COLOR_THEME_PRIMARY1_INDEX;
      break;
  }

  if (chargeWindow == nullptr) {
    chargeWindow = new Window(MainWindow::instance(), {0, 0, LCD_W, LCD_H});
    etx_solid_bg(chargeWindow->getLvObj(), COLOR_THEME_PRIMARY1_INDEX);

    stateText = new StaticText(chargeWindow, {0, LCD_H - 50, LCD_W, 50}, "", COLOR_THEME_PRIMARY2_INDEX, CENTERED);

    lv_obj_t* box = lv_obj_create(chargeWindow->getLvObj());
    lv_obj_set_pos(box, (LCD_W - BATTERY_W) / 2, BATTERY_TOP);
    lv_obj_set_size(box, BATTERY_W, BATTERY_H);
    lv_obj_set_style_border_opa(box, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(box, 2, LV_PART_MAIN);
    etx_border_color(box, COLOR_THEME_PRIMARY2_INDEX);
    
    box = lv_obj_create(chargeWindow->getLvObj());
    lv_obj_set_pos(box, (LCD_W - BATTERY_CONNECTOR_W) / 2, BATTERY_TOP - BATTERY_CONNECTOR_H);
    lv_obj_set_size(box, BATTERY_CONNECTOR_W, BATTERY_CONNECTOR_H);
    etx_solid_bg(box, COLOR_THEME_PRIMARY2_INDEX);

    battBox = lv_obj_create(chargeWindow->getLvObj());
  }

  stateText->setText(text);

  lv_obj_set_pos(battBox, (LCD_W - BATTERY_W_INNER) / 2, BATTERY_TOP_INNER + BATTERY_H_INNER - h);
  lv_obj_set_size(battBox, BATTERY_W_INNER, h);
  etx_solid_bg(battBox, color);

#endif
  LvglWrapper::instance()->run();
  lv_refr_now(nullptr);

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  boardBacklightOn = true;
  backlightEnable(50);
#else
  BACKLIGHT_ENABLE();
#endif
}

void battery_charge_end()
{
  if (!chargeWindow) return;
  chargeWindow->clear();
  delete chargeWindow;
  chargeWindow = nullptr;
}

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
#define CHARGE_INFO_DURATION 5000 // ms
#else
#define CHARGE_INFO_DURATION 5000 // ms
#endif

//this method should be called by timer interrupt or by GPIO interrupt
void handle_battery_charge(uint32_t last_press_time)
{
#if !defined(SIMU)
  static uint32_t updateTime = 0;
  static uint16_t lastState = CHARGE_UNKNOWN;
  static uint32_t info_until = 0;
  static bool lcdInited = false;

  uint32_t now = timersGetMsTick();
  uint16_t chargeState = get_battery_charge_state();
#if defined(RADIO_G11P) && !defined(BOOT)
  // The status sampler may still be debouncing a falling PH6. Never show a
  // positive charging/full indication solely because standby saw VBUS.
  if (!IS_UCHARGER_ACTIVE()) chargeState = CHARGE_UNKNOWN;
  if (!lcdInited || last_press_time != 0 || lastState != chargeState)
    info_until = now + CHARGE_INFO_DURATION;
  lastState = chargeState;
#else
  if (chargeState != CHARGE_UNKNOWN) {

    if (lastState != chargeState) {
      //avoid positive check when none and unknown
      if (lastState + chargeState > 1) {
        //charge state changed - last state known
        info_until = now + (CHARGE_INFO_DURATION);
      }
    }
    //power buttons pressed
    else if (now - last_press_time < POWER_ON_DELAY) {
      info_until = now + CHARGE_INFO_DURATION;
    }
    lastState = chargeState;
  }
#endif

  if (!lcdInited) {
    lcdInited = true;
    backlightInit();
#if defined(RADIO_G11P) && !defined(BOOT)
    // Initialise the display and activate MainWindow before adding the overlay.
    LvglWrapper::instance();
#else
    lcdInitDisplayDriver();
#endif
  }

  if (updateTime == 0 || ((timersGetMsTick() - updateTime) >= 500))
  {
    updateTime = timersGetMsTick();
    ledChargingInfo(chargeState);

    if(now > info_until) {
      info_until = 0;
#if defined(RADIO_G11P) && !defined(BOOT)
      boardBacklightOn = false;
      lcdOff();
#else
      BACKLIGHT_DISABLE();
      if(lcdInited) {
        lcdOff();
      }
#endif
    } else {
#if !defined(RADIO_G11P) || defined(BOOT)
      if (lcdInited) {
        lcdOn();
      }
#endif
      drawChargingInfo(chargeState);

      // DEBUG INFO - TODO delete or replace with LVGL objects
#if 0
      char buffer[1024];

      sprintf(buffer, "%d,%d,%d,%d", uCharger.isChargerDetectionReady, uCharger.hasCharger, IS_UCHARGER_ACTIVE(), uCharger.chargerSamplingCount);
      lcd->drawSizedText(100, 10, buffer, strlen(buffer), CENTERED | COLOR_THEME_PRIMARY2);
    
      sprintf(buffer, "%d,%d,%d,%d,%d,", uCharger.isChargingDetectionReady, uCharger.isChargeEnd, IS_UCHARGER_CHARGE_END_ACTIVE(), uCharger.chargingSamplingCount, uCharger.chargeEndSamplingCount);
      lcd->drawSizedText(100, 40, buffer, strlen(buffer), CENTERED | COLOR_THEME_PRIMARY2);

      sprintf(buffer, "%d", isChargerActive());
      lcd->drawSizedText(100, 130, buffer, strlen(buffer), CENTERED | COLOR_THEME_PRIMARY2);
#endif
    }

  }
#endif
}

