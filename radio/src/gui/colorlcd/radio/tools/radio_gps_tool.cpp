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

#include <algorithm>

#include "button.h"
#include "choice.h"
#include "edgetx.h"
#include "fonts.h"
#include "page.h"
#include "radio_tools.h"

class RadioGpsTool: public Page
{
public:
  explicit RadioGpsTool();

  // Kind of URI encoded in the QR code
  enum UriType {
    URI_GEO_RFC5870,      // geo:lat,lon
    URI_GEO_ANDROID,      // geo:0,0?q=lat,lon
    URI_GOOGLE_MAPS,      // https://www.google.com/maps/search/?api=1&query=lat,lon
    URI_APPLE_MAPS,       // https://maps.apple.com/place?coordinate=lat,lon
    URI_COMAPS,           // cm://map?ll=lat,lon
    URI_GURU_MAPS,        // guru://show?place=lat,lon
    URI_TYPE_COUNT
  };

protected:
  int8_t gpsSensorID;
  StaticText* gpsLabel = nullptr;
  QRCode* gpsQR = nullptr;

  // Remembered across page openings while the radio is powered on
  static uint8_t uriType;

  static LAYOUT_VAL_SCALED(QR_SZ, 150)
  static LAYOUT_VAL_SCALED(BTN_SZ, 80)
  static LAYOUT_VAL_SCALED(CHOICE_W, 170)

  void buildHeader(Window * window);
  void buildBody(Window * window);
  void init();
  void refresh();
};

// Every supported URI is "<prefix>lat,lon"
static const char* const uriTypePrefixes[RadioGpsTool::URI_TYPE_COUNT] = {
    "geo:",                       // RFC 5870
    "geo:0,0?q=",                 // Android search form
    "https://www.google.com/maps/search/?api=1&query=",  // Maps URLs API
    "https://maps.apple.com/place?coordinate=",  // iOS 18.4+
    "cm://map?ll=",               // CoMaps
    "guru://show?place=",         // Guru Maps
};

uint8_t RadioGpsTool::uriType = RadioGpsTool::URI_GEO_RFC5870;

RadioGpsTool::RadioGpsTool() :
    Page(ICON_RADIO_TOOLS)
{
  init();
  buildHeader(header);
  buildBody(body);
}

void RadioGpsTool::buildHeader(Window* window)
{
  header->setTitle(STR_MENUTOOLS);
  header->setTitle2(STR_GPS_MODEL_LOCATOR);
}

void RadioGpsTool::buildBody(Window* window)
{
  window->padAll(PAD_ZERO);

  // Three bands, top to bottom: coordinates label, QR code, controls.
  // The QR code takes whatever is left between the other two (capped at
  // QR_SZ), so it can never overlap them whatever the screen size.
  coord_t labelY = PAD_LARGE;
  coord_t labelH = getFontHeight(FONT(L));
  coord_t bottomY = window->height() - EdgeTxStyles::UI_ELEMENT_HEIGHT - PAD_LARGE * 2;

  coord_t qrAreaY = labelY + labelH + PAD_LARGE;
  coord_t qrAreaH = bottomY - PAD_LARGE - qrAreaY;
  coord_t qrSz = std::min({QR_SZ, qrAreaH, (coord_t)(window->width() - PAD_LARGE * 2)});
  if (qrSz < 0) qrSz = 0;

  gpsLabel = new StaticText(window, {PAD_LARGE, labelY, LV_SIZE_CONTENT, 0}, "", COLOR_THEME_PRIMARY1_INDEX, FONT(L));
  gpsQR = new QRCode(window, (window->width() - qrSz) / 2, qrAreaY + (qrAreaH - qrSz) / 2, qrSz, "");

  new Choice(window, {PAD_LARGE, bottomY, CHOICE_W, 0},
             STR_GPS_URI_TYPES, 0, URI_TYPE_COUNT - 1,
             [=]() { return uriType; },
             [=](int value) {
               uriType = value;
               refresh();
             });

  new TextButton(window,
                {window->width() - BTN_SZ - PAD_LARGE * 2, bottomY, BTN_SZ, 0},
                STR_REFRESH, [=]() {
                  refresh();
                  return 0;
                });
  refresh();
}

void RadioGpsTool::init()
{
  gpsSensorID = -1;
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    if (isGPSSensor(i+1)) {
      gpsSensorID = i;
      return;
    }
  }
}

// Coordinates are micro-degrees; integer math keeps all 6 decimals
static void formatCoord(char* buf, size_t len, int32_t value)
{
  uint32_t v = (value < 0) ? -(uint32_t)value : (uint32_t)value;
  snprintf(buf, len, "%s%u.%06u", value < 0 ? "-" : "",
           (unsigned)(v / 1000000), (unsigned)(v % 1000000));
}

void RadioGpsTool::refresh()
{
  if (gpsSensorID >= 0) {
    TelemetryItem& gpsItem = telemetryItems[gpsSensorID];
    char lat[16], lon[16], gps_uri[96];
    formatCoord(lat, sizeof(lat), gpsItem.gps.latitude);
    formatCoord(lon, sizeof(lon), gpsItem.gps.longitude);
    if (uriType >= URI_TYPE_COUNT) uriType = URI_GEO_RFC5870;
    snprintf(gps_uri, sizeof(gps_uri), "%s%s,%s", uriTypePrefixes[uriType], lat, lon);
    gpsQR->setData(gps_uri);
    gpsQR->show();
    gpsLabel->setText(getGPSSensorValue(gpsItem, 0));
  } else {
    gpsQR->hide();
    gpsLabel->setText(STR_NODATA);
  }
}

static bool isModelGPSSensorPresent()
{
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    if (isGPSSensor(i+1)) return true;
  }
  return false;
}

static void run(const std::string&)
{
  new RadioGpsTool();
}

const BuiltinTool radioGpsTool(STR_DEF(STR_GPS_MODEL_LOCATOR), []() { return isModelGPSSensorPresent(); }, run);
