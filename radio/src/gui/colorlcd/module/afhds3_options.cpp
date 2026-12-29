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

#include "afhds3_options.h"

#include "choice.h"
#include "edgetx.h"
#include "getset_helpers.h"
#include "numberedit.h"
#include "toggleswitch.h"
#include "telemetry/sensor_names.h"

static const lv_coord_t col_dsc[] = {LV_GRID_FR(2), LV_GRID_FR(3),
                                     LV_GRID_TEMPLATE_LAST};

#define SET_DIRTY()

struct PWMfrequencyChoice : public Window {
  // channelIdx is ignored for V0 (one frequency for all outputs)
  PWMfrequencyChoice(Window* parent, uint8_t moduleIdx, uint8_t channelIdx);

 private:
  NumberEdit* num_edit = nullptr;
};

PWMfrequencyChoice::PWMfrequencyChoice(Window* parent, uint8_t moduleIdx,
                                       uint8_t channelIdx) :
    Window(parent, rect_t{})
{
  padAll(PAD_TINY);
  setFlexLayout(LV_FLEX_FLOW_ROW, PAD_TINY, LV_SIZE_CONTENT);

  bool v0 = afhds3::getConfig(moduleIdx)->version == 0;
  new Choice(
      this, rect_t{}, v0 ? STR_AFHDS3_PWM_FREQS_V0 : STR_AFHDS3_PWM_FREQS_V1,
      0, v0 ? afhds3::PWM_PRESET_V0_CUSTOM : afhds3::PWM_PRESET_V1_CUSTOM,
      [=] { return afhds3::getPwmFreqPreset(moduleIdx, channelIdx); },
      [=](int32_t newValue) {
        afhds3::setPwmFreqPreset(moduleIdx, channelIdx, newValue);
        if (num_edit)
          num_edit->show(afhds3::isPwmFreqCustom(moduleIdx, channelIdx));
      });

  num_edit = new NumberEdit(
      this, {0, 0, EdgeTxStyles::EDIT_FLD_WIDTH_NARROW, 0},
      AFHDS3_PWM_FREQ_MIN, AFHDS3_PWM_FREQ_MAX,
      [=] { return afhds3::getPwmCustomFreq(moduleIdx, channelIdx); },
      [=](int16_t newVal) {
        afhds3::setPwmCustomFreq(moduleIdx, channelIdx, newVal);
      });
  num_edit->show(afhds3::isPwmFreqCustom(moduleIdx, channelIdx));
}

AFHDS3_Options::AFHDS3_Options(uint8_t moduleIdx) : Page(ICON_MODEL_SETUP)
{
  cfg = afhds3::getConfig(moduleIdx);
  afhds3::resetPwmFreqPresets(moduleIdx);

  std::string title =
      moduleIdx == INTERNAL_MODULE ? STR_INTERNALRF : STR_EXTERNALRF;
  header->setTitle(title);

  title = "AFHDS3 (";
#if defined(AFHDS3_FRM301_EXT)
  title += (moduleIdx == INTERNAL_MODULE ? "INRM301"
            : afhds3::isFRM301(moduleIdx) ? "FRM301" : "FRM303");
#else
  title += (moduleIdx == INTERNAL_MODULE ? "INRM301" : "FRM303");
#endif
  title += ")";
  header->setTitle2(title);

  body->setFlexLayout(LV_FLEX_FLOW_COLUMN, PAD_TINY);

  FlexGridLayout grid(col_dsc, PAD_TINY);

  uint8_t channels = afhds3::getPhyModeChannels(cfg->v1.PhyMode);

  if (cfg->version == 0) {
    auto vCfg = &cfg->v0;

    auto line = body->newLine(grid);
    std::string temp_str = "PWM ";
    temp_str += STR_POWERMETER_FREQ;
    new StaticText(line, rect_t{}, temp_str);
    new PWMfrequencyChoice(line, moduleIdx, 0);
    line = body->newLine(grid);

    temp_str = "PWM ";
    temp_str += STR_SYNC;
    new StaticText(line, rect_t{}, temp_str);
    new ToggleSwitch(line, rect_t{}, GET_SET_AND_SYNC(cfg, vCfg->PWMFrequency.Synchronized,
                 afhds3::DirtyConfig::DC_RX_CMD_FREQUENCY_V0));
    line = body->newLine(grid);

    temp_str = STR_CH;
    temp_str += " 1";
    new StaticText(line, rect_t{}, temp_str );
    new Choice(line, rect_t{}, STR_FLYSKY_PULSE_PROTO,
               afhds3::SES_ANALOG_OUTPUT_PWM, afhds3::SES_ANALOG_OUTPUT_PPM,
               GET_SET_AND_SYNC(cfg, vCfg->AnalogOutput, afhds3::DirtyConfig::DC_RX_CMD_OUT_PWM_PPM_MODE));

    line = body->newLine(grid);
    new StaticText(line, rect_t{}, STR_SERIAL_BUS);
    new Choice(line, rect_t{}, STR_AFHDS3_BUS_TYPES_V0, 0, 2,
               GET_SET_AND_SYNC(cfg, cfg->others.ExternalBusType, afhds3::DirtyConfig::DC_RX_CMD_BUS_TYPE_V0));
  } else {
    auto vCfg = &cfg->v1;
    for (uint8_t i = 0; i < channels; i++) {
      std::string temp_str = STR_CH;
      temp_str += " " + std::to_string(i+1);
      auto line = body->newLine(grid);
      new StaticText(line, rect_t{}, temp_str);
      new PWMfrequencyChoice(line, moduleIdx, i);
      line = body->newLine(grid);

      temp_str = "PWM";
      temp_str += " ";
      temp_str += STR_SYNC;
      new StaticText(line, rect_t{}, temp_str);
      new ToggleSwitch(
          line, rect_t{}, GET_DEFAULT((vCfg->PWMFrequenciesV1.Synchronized&1<<i)>>i),
          [=](uint8_t newVal) {
            vCfg->PWMFrequenciesV1.Synchronized &= ~(1<<i);
            vCfg->PWMFrequenciesV1.Synchronized |= (newVal?1:0)<<i;
            DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_FREQUENCY_V1);
          });
    }

    for (uint8_t i = 0; i < SES_NPT_NB_MAX_PORTS; i++) {
      auto line = body->newLine(grid);
      std::string portName = "NP";
      portName += 'A' + i;
      new StaticText(line, rect_t{}, portName.c_str());
      auto portType = new Choice(
          line, rect_t{}, STR_AFHDS3_PORT_TYPES_V1, afhds3::SES_NPT_PWM,
          afhds3::SES_NPT_IBUS2,
          GET_DEFAULT(afhds3::getDisplayPortType(vCfg->NewPortTypes[i])),
          [=](int32_t newValue) { afhds3::setPortType(cfg, i, newValue); });
      // only offer types that don't conflict with the other ports
      portType->setAvailableHandler([=](int value) {
        return afhds3::getDisplayPortType(vCfg->NewPortTypes[i]) == value ||
               afhds3::isPortTypeAllowed(cfg, i, value);
      });
    }
  }
  auto line = body->newLine(grid);
  new StaticText(line, rect_t{}, STR_SIGNAL_OUTPUT);
  std::vector<std::string> signed_strength_ch;
  signed_strength_ch.emplace_back(STR_OFF);
  for (int i = 0; i < channels; i++) {
    std::string temstr = STR_CH;
    temstr += " " + std::to_string(i + 1);
    signed_strength_ch.emplace_back(temstr);
  }
  new Choice(line, rect_t{}, signed_strength_ch, 0, channels,
             [=] { return afhds3::getSignalOutput(cfg); },
             [=](int32_t newValue) { afhds3::setSignalOutput(cfg, newValue); });
}

AFHDS3_Sensors::AFHDS3_Sensors(uint8_t moduleIdx) : Page(ICON_MODEL_SETUP)
{
  cfg = afhds3::getConfig(moduleIdx);
  std::string title =
      moduleIdx == INTERNAL_MODULE ? STR_INTERNALRF : STR_EXTERNALRF;
  header->setTitle(title);

  title = "AFHDS3 (";
  title += STR_TELEMETRY_SENSORS;
  title += ")";
  header->setTitle2(title);

  body->setFlexLayout(LV_FLEX_FLOW_COLUMN, PAD_TINY);

  FlexGridLayout grid(col_dsc, PAD_TINY);

  std::string temp_str;
  auto line = body->newLine(grid);

  // also covers V0 receivers, which have no iBUS2 ports
  if (!afhds3::isIbus2Mode(cfg)) {
    new StaticText(line, rect_t{}, STR_IBUS2_SENSORS_MODE_ONLY);
    return;
  }

  if (cfg->others.sensorOnLine & (1 << afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_GPS)) 
  {
    temp_str = STR_IMU;
    temp_str += " ";
    temp_str += STR_CURRENTSENSOR;
    new StaticText(line, rect_t{}, temp_str);
    auto imu_btn = new TextButton(line, rect_t{}, STR_CALIBRATION);
    imu_btn->setPressHandler([=]() -> uint8_t {
      DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_CALIB_GYRO);
      return 0;
    });

    temp_str = STR_SENSOR_DIST;
    temp_str += " ";
    temp_str += STR_CURRENTSENSOR;
    line = body->newLine(grid);
    new StaticText(line, rect_t{}, temp_str);
    auto dist_btn = new TextButton(line, rect_t{}, STR_RESET);
    dist_btn->setPressHandler([=]() -> uint8_t {
      DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_CALIB_DIST);
      return 0;
    });
  }

  if (cfg->others.sensorOnLine & (1 << afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_GPS) || cfg->others.sensorOnLine & (1 << afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_PRES)) {
    line = body->newLine(grid);
    new StaticText(line, rect_t{}, STR_ALTSENSOR);
    auto alt_btn = new TextButton(line, rect_t{}, STR_RESET);
    alt_btn->setPressHandler([=]() -> uint8_t {
      DIRTY_CMD(cfg, afhds3::DirtyConfig::DC_RX_CMD_CALIB_ALT);
      return 0;
    });
  }

  // if (cfg->others.sensorOnLine & (1 << afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_RPM)) {
  //   temp_str = "RPM";
  //   temp_str += " ";
  //   temp_str += STR_CURRENTSENSOR;
  //   line = body->newLine(grid);
  //   new StaticText(line, rect_t{}, temp_str);
  //   new NumberEdit(line, rect_t{0, 0, EdgeTxStyles::EDIT_FLD_WIDTH_NARROW, 0}, 1, 12, GET_SET_DEFAULT(cfg->others.calibData[afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_RPM]));
  // }

  if (cfg->others.sensorOnLine & (1 << afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_IBC)) {
    // temp_str = "IBC01";
    // temp_str += " Auto ";
    // temp_str += "Clear";
    // line = body->newLine(grid);
    // new StaticText(line, rect_t{}, temp_str);
    // new ToggleSwitch(line, rect_t{}, GET_SET_DEFAULT(cfg->others.calibData[afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_IBC]));

    temp_str = "IBC01";
    temp_str += " ";
    temp_str += STR_CALIBRATION;
    line = body->newLine(grid);
    new StaticText(line, rect_t{}, temp_str);
    auto edit = new NumberEdit(line, rect_t{0, 0, EdgeTxStyles::EDIT_FLD_WIDTH_NARROW, 0}, 0, 120, GET_SET_DEFAULT(cfg->others.calibData[afhds3::DirtyIbus2Sensor::IBUS2_SENSOR_IBC]), PREC1);
    edit->setSuffix("v");
  }
}
