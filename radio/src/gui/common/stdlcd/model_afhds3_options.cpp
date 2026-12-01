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

// AFHDS3 receiver options (same settings as the colour UI options page).
// Values are not stored in the model: edits flag the matching receiver
// command as dirty and the AFHDS3 driver sends it to the module.

#include "edgetx.h"
#include "pulses/afhds3.h"
#include "pulses/afhds3_config.h"
#include "telemetry/sensor_names.h"

extern uint8_t g_moduleIdx;

// values are right aligned to this column
#define AFHDS3_OPT_RIGHT (LCD_W - MENUS_SCROLLBAR_WIDTH - 2)

#define AFHDS3_OPT_MAX_ROWS \
  (2 * AFHDS3_MAX_CHANNELS + SES_NPT_NB_MAX_PORTS + 1)

enum Afhds3OptRow {
  AFHDS3_OPT_PWM_FREQ,
  AFHDS3_OPT_PWM_SYNC,
  AFHDS3_OPT_CH1_OUTPUT,  // V0
  AFHDS3_OPT_SERIAL_BUS,  // V0
  AFHDS3_OPT_PORT,        // V1
  AFHDS3_OPT_SIGNAL_OUTPUT,
};

// V0: freq, sync, CH1 output, serial bus, signal output
// V1: freq + sync per channel, ports, signal output
static Afhds3OptRow afhds3OptRow(const afhds3::Config_u* cfg,
                                 uint8_t channels, uint8_t row, uint8_t& idx)
{
  idx = 0;
  if (cfg->version == 0) {
    static const Afhds3OptRow v0Rows[] = {
        AFHDS3_OPT_PWM_FREQ, AFHDS3_OPT_PWM_SYNC, AFHDS3_OPT_CH1_OUTPUT,
        AFHDS3_OPT_SERIAL_BUS, AFHDS3_OPT_SIGNAL_OUTPUT};
    return v0Rows[row];
  }
  if (row < 2 * channels) {
    idx = row / 2;
    return (row & 1) ? AFHDS3_OPT_PWM_SYNC : AFHDS3_OPT_PWM_FREQ;
  }
  row -= 2 * channels;
  if (row < SES_NPT_NB_MAX_PORTS) {
    idx = row;
    return AFHDS3_OPT_PORT;
  }
  return AFHDS3_OPT_SIGNAL_OUTPUT;
}

static uint8_t afhds3OptRowsCount(const afhds3::Config_u* cfg,
                                  uint8_t channels)
{
  if (cfg->version == 0) return 5;
  return 2 * channels + SES_NPT_NB_MAX_PORTS + 1;
}

// draw a choice right aligned, edit it when selected
static int editRightChoice(coord_t y, const char* const* values, int value,
                           int vmin, int vmax, LcdFlags attr, event_t event,
                           IsValueAvailable isValueAvailable = nullptr)
{
  // the receiver may report values the UI doesn't list (e.g. WS ports)
  if (value < vmin || value > vmax)
    lcdDrawText(AFHDS3_OPT_RIGHT, y, "---", attr | RIGHT);
  else
    lcdDrawTextAtIndex(AFHDS3_OPT_RIGHT, y, values, value - vmin,
                       attr | RIGHT);
  if (attr) {
    value = checkIncDec(event, value, vmin, vmax, 0, isValueAvailable);
  }
  return value;
}

static uint8_t editRightCheckBox(coord_t y, uint8_t value, LcdFlags attr,
                                 event_t event)
{
  drawCheckBox(AFHDS3_OPT_RIGHT - FW, y, value, attr);
  if (attr) {
    value = checkIncDec(event, value, 0, 1, 0);
  }
  return value;
}

static uint8_t s_afhds3EditedPort;

static bool isAfhds3PortTypeAvailable(int type)
{
  auto cfg = afhds3::getConfig(g_moduleIdx);
  // keep the current value reachable (iBUS2 hub port is shown as iBUS2)
  if (afhds3::getDisplayPortType(cfg->v1.NewPortTypes[s_afhds3EditedPort]) ==
      type)
    return true;
  return afhds3::isPortTypeAllowed(cfg, s_afhds3EditedPort, type);
}

static void drawPwmFreqRow(coord_t y, uint8_t channel, LcdFlags attr,
                           event_t event)
{
  auto cfg = afhds3::getConfig(g_moduleIdx);
  bool v0 = cfg->version == 0;
  bool custom = afhds3::isPwmFreqCustom(g_moduleIdx, channel);

  if (v0) {
    lcdDrawText(0, y, "PWM ");
    lcdDrawText(lcdNextPos, y, STR_POWERMETER_FREQ);
  } else {
    lcdDrawText(0, y, STR_CH);
    lcdDrawNumber(lcdNextPos, y, channel + 1);
  }

  // [preset] [custom Hz]
  LcdFlags presetAttr = (custom && menuHorizontalPosition != 0) ? 0 : attr;
  LcdFlags freqAttr = (custom && menuHorizontalPosition == 1) ? attr : 0;

  coord_t x = AFHDS3_OPT_RIGHT;
  if (custom) {
    lcdDrawNumber(x, y, afhds3::getPwmCustomFreq(g_moduleIdx, channel),
                  freqAttr | RIGHT);
    x = lcdLastLeftPos - FW / 2;
  }
  uint8_t preset = afhds3::getPwmFreqPreset(g_moduleIdx, channel);
  lcdDrawTextAtIndex(x, y,
                     v0 ? STR_AFHDS3_PWM_FREQS_V0 : STR_AFHDS3_PWM_FREQS_V1,
                     preset, presetAttr | RIGHT);

  if (attr) {
    if (presetAttr) {
      uint8_t newPreset = checkIncDec(
          event, preset, 0,
          v0 ? afhds3::PWM_PRESET_V0_CUSTOM : afhds3::PWM_PRESET_V1_CUSTOM, 0);
      if (checkIncDec_Ret) {
        afhds3::setPwmFreqPreset(g_moduleIdx, channel, newPreset);
      }
    } else if (freqAttr) {
      uint16_t freq = checkIncDec(
          event, afhds3::getPwmCustomFreq(g_moduleIdx, channel),
          AFHDS3_PWM_FREQ_MIN, AFHDS3_PWM_FREQ_MAX, 0);
      if (checkIncDec_Ret) {
        afhds3::setPwmCustomFreq(g_moduleIdx, channel, freq);
      }
    }
  }
}

static void drawPwmSyncRow(coord_t y, uint8_t channel, LcdFlags attr,
                           event_t event)
{
  auto cfg = afhds3::getConfig(g_moduleIdx);

  lcdDrawText(cfg->version == 0 ? 0 : INDENT_WIDTH, y, "PWM ");
  lcdDrawText(lcdNextPos, y, STR_SYNC);

  if (cfg->version == 0) {
    uint8_t sync =
        editRightCheckBox(y, cfg->v0.PWMFrequency.Synchronized, attr, event);
    if (attr && checkIncDec_Ret) {
      cfg->v0.PWMFrequency.Synchronized = sync;
      DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_FREQUENCY_V0);
    }
  } else {
    // packed struct: no references to its fields
    uint32_t bits = cfg->v1.PWMFrequenciesV1.Synchronized;
    uint8_t sync = editRightCheckBox(y, (bits >> channel) & 1, attr, event);
    if (attr && checkIncDec_Ret) {
      bits = (bits & ~(1u << channel)) | ((uint32_t)sync << channel);
      cfg->v1.PWMFrequenciesV1.Synchronized = bits;
      DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_FREQUENCY_V1);
    }
  }
}

static void drawSignalOutputRow(coord_t y, uint8_t channels, LcdFlags attr,
                                event_t event)
{
  auto cfg = afhds3::getConfig(g_moduleIdx);
  uint8_t value = afhds3::getSignalOutput(cfg);
  if (value > channels) value = 0;

  lcdDrawText(0, y, STR_SIGNAL_OUTPUT);
  if (value == 0) {
    lcdDrawText(AFHDS3_OPT_RIGHT, y, STR_OFF, attr | RIGHT);
  } else {
    lcdDrawNumber(AFHDS3_OPT_RIGHT, y, value, attr | RIGHT);
    lcdDrawText(lcdLastLeftPos, y, STR_CH, attr | RIGHT);
  }

  if (attr) {
    value = checkIncDec(event, value, 0, channels, 0);
    if (checkIncDec_Ret) {
      afhds3::setSignalOutput(cfg, value);
    }
  }
}

void menuModelAfhds3Options(event_t event)
{
  auto cfg = afhds3::getConfig(g_moduleIdx);
  uint8_t channels = afhds3::getPhyModeChannels(cfg->v1.PhyMode);
  uint8_t rows = afhds3OptRowsCount(cfg, channels);

  if (event == EVT_ENTRY) {
    afhds3::resetPwmFreqPresets(g_moduleIdx);
  }

  // freq rows get a second column when "Custom" is selected
  uint8_t mstate_tab[AFHDS3_OPT_MAX_ROWS];
  for (uint8_t r = 0; r < rows; r++) {
    uint8_t idx;
    auto type = afhds3OptRow(cfg, channels, r, idx);
    mstate_tab[r] = (type == AFHDS3_OPT_PWM_FREQ &&
                     afhds3::isPwmFreqCustom(g_moduleIdx, idx))
                        ? 1
                        : 0;
  }
  check(event, 0, nullptr, 0, mstate_tab, rows - 1, rows);
  title(STR_MODULE_OPTIONS);

  if (menuVerticalPosition >= rows) menuVerticalPosition = rows - 1;

  for (uint8_t i = 0; i < NUM_BODY_LINES; i++) {
    uint8_t k = i + menuVerticalOffset;
    if (k >= rows) break;

    coord_t y = MENU_HEADER_HEIGHT + 1 + i * FH;
    LcdFlags attr = (menuVerticalPosition == k)
                        ? (s_editMode > 0 ? BLINK | INVERS : INVERS)
                        : 0;
    uint8_t idx;

    switch (afhds3OptRow(cfg, channels, k, idx)) {
      case AFHDS3_OPT_PWM_FREQ:
        drawPwmFreqRow(y, idx, attr, event);
        break;

      case AFHDS3_OPT_PWM_SYNC:
        drawPwmSyncRow(y, idx, attr, event);
        break;

      case AFHDS3_OPT_CH1_OUTPUT: {
        lcdDrawText(0, y, STR_CH);
        lcdDrawText(lcdNextPos, y, "1");
        uint8_t out = editRightChoice(
            y, STR_FLYSKY_PULSE_PROTO, cfg->v0.AnalogOutput,
            afhds3::SES_ANALOG_OUTPUT_PWM, afhds3::SES_ANALOG_OUTPUT_PPM, attr,
            event);
        if (attr && checkIncDec_Ret) {
          cfg->v0.AnalogOutput = out;
          DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_OUT_PWM_PPM_MODE);
        }
        break;
      }

      case AFHDS3_OPT_SERIAL_BUS: {
        lcdDrawText(0, y, STR_SERIAL_BUS);
        uint8_t bus = editRightChoice(y, STR_AFHDS3_BUS_TYPES_V0,
                                      cfg->others.ExternalBusType, 0, 2, attr,
                                      event);
        if (attr && checkIncDec_Ret) {
          cfg->others.ExternalBusType = bus;
          DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_BUS_TYPE_V0);
        }
        break;
      }

      case AFHDS3_OPT_PORT: {
        char name[] = "NPA";
        name[2] += idx;
        lcdDrawText(0, y, name);
        s_afhds3EditedPort = idx;
        uint8_t type = editRightChoice(
            y, STR_AFHDS3_PORT_TYPES_V1,
            afhds3::getDisplayPortType(cfg->v1.NewPortTypes[idx]),
            afhds3::SES_NPT_PWM, afhds3::SES_NPT_IBUS2, attr, event,
            isAfhds3PortTypeAvailable);
        if (attr && checkIncDec_Ret) {
          afhds3::setPortType(cfg, idx, type);
        }
        break;
      }

      case AFHDS3_OPT_SIGNAL_OUTPUT:
        drawSignalOutputRow(y, channels, attr, event);
        break;
    }
  }
}

// AFHDS3 iBUS2 sensor calibration (same settings as the colour UI page)

enum Afhds3SensorRow {
  AFHDS3_SENSOR_IMU,   // GPS sensor: gyro calibration
  AFHDS3_SENSOR_DIST,  // GPS sensor: distance reset
  AFHDS3_SENSOR_ALT,   // GPS or pressure sensor: altitude reset
  AFHDS3_SENSOR_IBC,   // IBC01: voltage calibration
  AFHDS3_SENSOR_ROWS_MAX
};

static bool isIbus2SensorOnline(const afhds3::Config_u* cfg, uint8_t sensor)
{
  return cfg->others.sensorOnLine & (1 << sensor);
}

static uint8_t afhds3SensorRows(const afhds3::Config_u* cfg, uint8_t* rows)
{
  uint8_t count = 0;
  if (isIbus2SensorOnline(cfg, afhds3::IBUS2_SENSOR_GPS)) {
    rows[count++] = AFHDS3_SENSOR_IMU;
    rows[count++] = AFHDS3_SENSOR_DIST;
  }
  if (isIbus2SensorOnline(cfg, afhds3::IBUS2_SENSOR_GPS) ||
      isIbus2SensorOnline(cfg, afhds3::IBUS2_SENSOR_PRES)) {
    rows[count++] = AFHDS3_SENSOR_ALT;
  }
  if (isIbus2SensorOnline(cfg, afhds3::IBUS2_SENSOR_IBC)) {
    rows[count++] = AFHDS3_SENSOR_IBC;
  }
  return count;
}

// simple word wrap for messages wider than the screen
static void drawWrappedText(coord_t y, const char* s)
{
  const uint8_t maxChars = LCD_W / FW;
  while (*s && y < LCD_H) {
    uint8_t len = strlen(s);
    if (len > maxChars) {
      len = maxChars;
      while (len > 0 && s[len] != ' ') len--;
      if (len == 0) len = maxChars;
    }
    lcdDrawSizedText(0, y, s, len);
    s += len;
    while (*s == ' ') s++;
    y += FH;
  }
}

// action button: right aligned, triggered with ENTER
static bool editRightButton(coord_t y, const char* label, LcdFlags attr,
                            event_t event)
{
  LcdFlags flags = (attr ? INVERS : 0) | RIGHT;
  if (label[0] == '[') {
    lcdDrawText(AFHDS3_OPT_RIGHT, y, label, flags);
  } else {
    // show plain labels as buttons too, like BUTTON() strings
    lcdDrawText(AFHDS3_OPT_RIGHT, y, "]", flags);
    lcdDrawText(lcdLastLeftPos, y, label, flags);
    lcdDrawText(lcdLastLeftPos, y, "[", flags);
  }
  if (attr && event == EVT_KEY_BREAK(KEY_ENTER)) {
    s_editMode = 0;
    return true;
  }
  return false;
}

void menuModelAfhds3Sensors(event_t event)
{
  auto cfg = afhds3::getConfig(g_moduleIdx);

  // V0 receivers have no iBUS2 ports
  if (!afhds3::isIbus2Mode(cfg)) {
    SIMPLE_SUBMENU(STR_TELEMETRY_SENSORS, 0);
    drawWrappedText(MENU_HEADER_HEIGHT + 1, STR_IBUS2_SENSORS_MODE_ONLY);
    return;
  }

  uint8_t rowTypes[AFHDS3_SENSOR_ROWS_MAX];
  uint8_t rows = afhds3SensorRows(cfg, rowTypes);

  SIMPLE_SUBMENU(STR_TELEMETRY_SENSORS, rows);
  if (rows && menuVerticalPosition >= rows) menuVerticalPosition = rows - 1;

  for (uint8_t i = 0; i < NUM_BODY_LINES; i++) {
    uint8_t k = i + menuVerticalOffset;
    if (k >= rows) break;

    coord_t y = MENU_HEADER_HEIGHT + 1 + i * FH;
    LcdFlags attr = (menuVerticalPosition == k)
                        ? (s_editMode > 0 ? BLINK | INVERS : INVERS)
                        : 0;

    switch (rowTypes[k]) {
      case AFHDS3_SENSOR_IMU:
        lcdDrawText(0, y, STR_IMU);
        if (editRightButton(y, STR_CALIBRATION, attr, event))
          DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_CALIB_GYRO);
        break;

      case AFHDS3_SENSOR_DIST:
        lcdDrawText(0, y, STR_SENSOR_DIST);
        if (editRightButton(y, STR_RESET, attr, event))
          DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_CALIB_DIST);
        break;

      case AFHDS3_SENSOR_ALT:
        lcdDrawText(0, y, STR_ALTSENSOR);
        if (editRightButton(y, STR_RESET, attr, event))
          DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_CALIB_ALT);
        break;

      case AFHDS3_SENSOR_IBC: {
        // sent to the receiver by the driver when the value changes
        short ibc = cfg->others.calibData[afhds3::IBUS2_SENSOR_IBC];
        lcdDrawText(0, y, "IBC01");
        lcdDrawText(AFHDS3_OPT_RIGHT, y, "v", RIGHT);
        lcdDrawNumber(lcdLastLeftPos, y, ibc, attr | PREC1 | RIGHT);
        if (attr) {
          ibc = checkIncDec(event, ibc, 0, 120, 0);
          if (checkIncDec_Ret)
            cfg->others.calibData[afhds3::IBUS2_SENSOR_IBC] = ibc;
        }
        break;
      }
    }
  }
}
