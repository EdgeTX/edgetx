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

#include "board.h"
#include "macros.h"
#include "compounditemmodels.h"
#include "helpers.h"
#include "boardfactories.h"
#include "generalsettings.h"
#include "modeldata.h"

#include <memory>

// TODO remove all those constants
// Update: These are now all only used within this class.
//  External access is only via getCapability(Capability::EEpromSize)
//  and getCapability(Capability::FlashSize)

#define EESIZE_TARANIS                 (32*1024)
#define EESIZE_MAX                     EESIZE_TARANIS

// getFlashSize() (and these macros) is only used by
// radiointerface::getDfuArgs (perhaps can find a better way?)

#define FSIZE_512KB                    (512*1024)
#define FSIZE_1MB                      (1024*1024)
#define FSIZE_2MB                      (2048*1024)
#define FSIZE_MAX                      FSIZE_2MB

// pre v2.10
static const StringTagMappingTable legacyTrimSourcesLut = {
    {std::to_string(Board::TRIM_AXIS_LH), "TrimRud"},
    {std::to_string(Board::TRIM_AXIS_LV), "TrimEle"},
    {std::to_string(Board::TRIM_AXIS_RV), "TrimThr"},
    {std::to_string(Board::TRIM_AXIS_RH), "TrimAil"},
    {std::to_string(Board::TRIM_AXIS_T5), "TrimT5"},
    {std::to_string(Board::TRIM_AXIS_T6), "TrimT6"},
    {std::to_string(Board::TRIM_AXIS_T7), "TrimT7"},
    {std::to_string(Board::TRIM_AXIS_T8), "TrimT8"},
};

static const StringTagMappingTable trimSwitchesLut = {
    {std::to_string(Board::TRIM_SW_LH_DEC), "TrimRudLeft"},
    {std::to_string(Board::TRIM_SW_LH_INC), "TrimRudRight"},
    {std::to_string(Board::TRIM_SW_LV_DEC), "TrimEleDown"},
    {std::to_string(Board::TRIM_SW_LV_INC), "TrimEleUp"},
    {std::to_string(Board::TRIM_SW_RV_DEC), "TrimThrDown"},
    {std::to_string(Board::TRIM_SW_RV_INC), "TrimThrUp"},
    {std::to_string(Board::TRIM_SW_RH_DEC), "TrimAilLeft"},
    {std::to_string(Board::TRIM_SW_RH_INC), "TrimAilRight"},
    {std::to_string(Board::TRIM_SW_T5_DEC), "TrimT5Down"},
    {std::to_string(Board::TRIM_SW_T5_INC), "TrimT5Up"},
    {std::to_string(Board::TRIM_SW_T6_DEC), "TrimT6Down"},
    {std::to_string(Board::TRIM_SW_T6_INC), "TrimT6Up"},
    {std::to_string(Board::TRIM_SW_T7_INC), "TrimT7Up"},
    {std::to_string(Board::TRIM_SW_T7_DEC), "TrimT7Down"},
    {std::to_string(Board::TRIM_SW_T8_INC), "TrimT8Up"},
    {std::to_string(Board::TRIM_SW_T8_DEC), "TrimT8Down"},
};

static const StringTagMappingTable inputTypesLookupTable = {
    {std::to_string(Board::AIT_NONE),    "NONE"},
    {std::to_string(Board::AIT_STICK),   "STICK"},
    {std::to_string(Board::AIT_FLEX),    "FLEX"},
    {std::to_string(Board::AIT_VBAT),    "VBAT"},
    {std::to_string(Board::AIT_RTC_BAT), "RTC_BAT"},
    {std::to_string(Board::AIT_LUX),     "LUX"},
    {std::to_string(Board::AIT_SWITCH),  "SWITCH"},
};

static const StringTagMappingTable flexTypesLookupTable = {
    {std::to_string(Board::FLEX_NONE),        "NONE"},
    {std::to_string(Board::FLEX_POT),         "POT"},
    {std::to_string(Board::FLEX_POT_CENTER),  "POT_CENTER"},
    {std::to_string(Board::FLEX_SLIDER),      "SLIDER"},
    {std::to_string(Board::FLEX_MULTIPOS),    "MULTIPOS"},
    {std::to_string(Board::FLEX_AXIS_X),      "AXIS_X"},
    {std::to_string(Board::FLEX_AXIS_Y),      "AXIS_Y"},
    {std::to_string(Board::FLEX_SWITCH),      "SWITCH"},
    {std::to_string(Board::FLEX_G_FORCE),     "G_FORCE"},   // Companion only
};

static const StringTagMappingTable stickNamesLookupTable = {
    {QCoreApplication::translate("Board", "Rud").toStdString(), "LH"},  // air
    {QCoreApplication::translate("Board", "Ele").toStdString(), "LV"},  // air
    {QCoreApplication::translate("Board", "Thr").toStdString(), "RV"},  // air
    {QCoreApplication::translate("Board", "Ail").toStdString(), "RH"},  // air
    {QCoreApplication::translate("Board", "ST").toStdString(),  "ST"},  // surface
    {QCoreApplication::translate("Board", "TH").toStdString(),  "TH"},  // surface
};

static const StringTagMappingTable switchTypesLookupTable = {
    {std::to_string(Board::SWITCH_NOT_AVAILABLE), "NONE"},
    {std::to_string(Board::SWITCH_TOGGLE),        "TOGGLE"},
    {std::to_string(Board::SWITCH_2POS),          "2POS"},
    {std::to_string(Board::SWITCH_3POS),          "3POS"},
    {std::to_string(Board::SWITCH_ADC),           "ADC"},
};

// not used for yaml
// TODO remove in modules refactor
static const StringTagMappingTable extModuleSizeLookupTable = {
    {std::to_string(Board::EXTMODSIZE_NONE),   "none"},
    {std::to_string(Board::EXTMODSIZE_STD),    "standard"},
    {std::to_string(Board::EXTMODSIZE_SMALL),  "small"},
    {std::to_string(Board::EXTMODSIZE_BOTH),   "both"},
};

// not used for yaml
// TODO elrs and crsf both resolve to crossfire split in modules refactor
static const StringTagMappingTable intModuleTypesLookupTable = {
    {std::to_string(MODULE_TYPE_NONE),              "none"},
    {std::to_string(MODULE_TYPE_CROSSFIRE),         "crsf"},
    {std::to_string(MODULE_TYPE_DSM2),              "dsm2"},
    {std::to_string(MODULE_TYPE_CROSSFIRE),         "elrs"},
    {std::to_string(MODULE_TYPE_FLYSKY_AFHDS2A),    "afhds2a"},
    {std::to_string(MODULE_TYPE_FLYSKY_AFHDS3),     "afhds3"},
    {std::to_string(MODULE_TYPE_GHOST),             "ghost"},
    {std::to_string(MODULE_TYPE_LEMON_DSMP),        "lemondsmp"},
    {std::to_string(MODULE_TYPE_MULTIMODULE),       "multi"},
    {std::to_string(MODULE_TYPE_PPM),               "ppm"},
    {std::to_string(MODULE_TYPE_SBUS),              "sbus"},
    {std::to_string(MODULE_TYPE_ISRM_PXX2),         "isrm"},
    {std::to_string(MODULE_TYPE_R9M_PXX1),          "r9m"},
    {std::to_string(MODULE_TYPE_R9M_PXX2),          "r9maccess"},
    {std::to_string(MODULE_TYPE_R9M_LITE_PXX1),     "r9mlite"},
    {std::to_string(MODULE_TYPE_R9M_LITE_PXX2),     "r9mliteaccess"},
    {std::to_string(MODULE_TYPE_R9M_LITE_PRO_PXX2), "r9mliteproaccess"},
    {std::to_string(MODULE_TYPE_XJT_PXX1),          "xjt"},
    {std::to_string(MODULE_TYPE_XJT_LITE_PXX2),     "xjtlite"},
};

// Companion only
static const StringTagMappingTable switchGroupsLookupTable = {
    {std::to_string(Board::SWITCH_GROUP_NONE), "NONE"},
    {std::to_string(Board::SWITCH_GROUP_NONE), "VOICE"},
};

/*

  class Board

*/

// mapping json tag (1st entry) to legacy tag (2nd entry)
// json tag then used to find inputs index
// only used to decode pre v2.10 yaml configs
StringTagMappingTable Board::getLegacyAnalogsLookupTable(QString boardId)
{
  Board *board = Board::getBoard(boardId);
  StringTagMappingTable tbl;

  tbl.insert(tbl.end(), {
                              {tr("LH").toStdString(), "Rud"},
                              {tr("LV").toStdString(), "Ele"},
                              {tr("RV").toStdString(), "Thr"},
                              {tr("RH").toStdString(), "Ail"},
  });

  tbl.insert(tbl.end(), {

                              {tr("JSx").toStdString(), "MOUSE1"},
                              {tr("JSy").toStdString(), "MOUSE2"},
                              {tr("JSx").toStdString(), "JSx"},
                              {tr("JSy").toStdString(), "JSy"},
                              {tr("TILT_X").toStdString(), "TILT_X"},
                              {tr("TILT_Y").toStdString(), "TILT_Y"},
                              {tr("TILT_X").toStdString(), "GYRO1"},
                              {tr("TILT_Y").toStdString(), "GYRO2"},
                              {tr("G_FORCE").toStdString(), "G_FORCE"},
  });

  if (board->getId() == "x9lite" || board->getId() == "x9lites") {
    tbl.insert(tbl.end(), {
                              {tr("SL1").toStdString(), "S1"},
                              {tr("P1").toStdString(), "POT1"},
                            });
  } else if (board->getId() == "x9e") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "POT1"},
                              {tr("P2").toStdString(), "POT2"},
                              {tr("P3").toStdString(), "POT3"},
                              {tr("P4").toStdString(), "POT4"},
                              {tr("SL1").toStdString(), "SLIDER1"},
                              {tr("SL2").toStdString(), "SLIDER2"},
                              {tr("SL3").toStdString(), "SLIDER3"},
                              {tr("SL4").toStdString(), "SLIDER4"},
                          });
  } else if (board->getId() == "xlites") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "POT1"},
                              {tr("P2").toStdString(), "POT2"},
                          });
  } else if (board->getId() == "boxer") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "POT1"},
                              {tr("P2").toStdString(), "POT2"},
                              {tr("P3").toStdString(), "POT3"},
                          });
  } else if (board->getId() == "pocket") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "P1"},
                          });
  } else if (board->getId() == "lr3pro" || board->getId() == "n14" ||
              board->getId() == "v14" || board->getId() == "v14lcd" ||
              board->getId() == "commando8" || board->getId() == "bumblebee" ||
              board->getId() == "t12" || board->getId() == "t12max" ||
              board->getId() == "t14" || board->getId() == "tpro" ||
              board->getId() == "tpros" || board->getId() == "tprov2" ||
              board->getId() == "gx12" ||
              board->getId() == "t8" || board->getId() == "tx12" ||
              board->getId() == "tx12mk2" || board->getId() == "mt12" ||
              board->getId() == "zorro" ||
              board->getId() == "nv14" || board->getId() == "el18") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "POT1"},
                              {tr("P2").toStdString(), "POT2"},
                          });
  } else if (board->getId() == "x9d" || board->getId() == "x9d+" || board->getId() == "x9d+2019") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "POT1"},
                              {tr("P2").toStdString(), "POT2"},
                              {tr("P3").toStdString(), "POT3"},
                              {tr("SL1").toStdString(), "SLIDER1"},
                              {tr("SL2").toStdString(), "SLIDER2"},
                          });
  } else if (board->getId() == "x12s") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "S1"},
                              {tr("P2").toStdString(), "6POS"},
                              {tr("P3").toStdString(), "S2"},
                              {tr("P4").toStdString(), "S3"},
                              {tr("P5").toStdString(), "S4"},
                              {tr("SL1").toStdString(), "LS"},
                              {tr("SL2").toStdString(), "RS"},
                          });
  } else if (board->getId() == "pl18" || board->getId() == "pl18u") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "POT1"},
                              {tr("P2").toStdString(), "POT2"},
                              {tr("P3").toStdString(), "POT3"},
                              {tr("SL1").toStdString(), "LS"},
                              {tr("SL2").toStdString(), "RS"},
                          });
  } else if (board->getId() == "pl18ev") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "POT1"},
                              {tr("P2").toStdString(), "POT2"},
                              {tr("P3").toStdString(), "POT3"},
                              {tr("SL1").toStdString(), "LS"},
                              {tr("SL2").toStdString(), "RS"},
                              {tr("EXT1").toStdString(), "EXT1"},
                              {tr("EXT2").toStdString(), "EXT2"},
                              {tr("EXT3").toStdString(), "EXT3"},
                              {tr("EXT4").toStdString(), "EXT4"},
                          });
  } else if (board->getId() == "x10" || board->getId() == "x10express" ||
              board->getId() == "f16" || board->getId() == "v12" ||
              board->getId() == "v15" || board->getId() == "v16" ||
              board->getId() == "t15" || board->getId() == "t15pro" ||
              board->getId() == "t15h7" || board->getId() == "t16" ||
              board->getId() == "t18" || board->getId() == "t18h7" ||
              board->getId() == "tx15" || board->getId() == "gx15" ||
              board->getId() == "tx16s" || board->getId() == "tx16smk3" ||
              board->getId() == "gx10") {
    tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "S1"},
                              {tr("P2").toStdString(), "6POS"},
                              {tr("P3").toStdString(), "S2"},
                              {tr("EXT1").toStdString(), "EXT1"},
                              {tr("EXT2").toStdString(), "EXT2"},
                              {tr("EXT3").toStdString(), "EXT3"},
                              {tr("EXT4").toStdString(), "EXT4"},
                              {tr("SL1").toStdString(), "LS"},
                              {tr("SL2").toStdString(), "RS"},
                          });
  } else if (board->getId() == "t20") {
      tbl.insert(tbl.end(), {
                              {tr("P1").toStdString(), "P1"},
                              {tr("P2").toStdString(), "P2"},
                              {tr("SL1").toStdString(), "SL1"},
                              {tr("SL2").toStdString(), "SL2"},
                              {tr("SL3").toStdString(), "SL3"},
                              {tr("SL4").toStdString(), "SL4"},
                            });
  }

  return tbl;
}

std::string Board::getLegacyAnalogMappedInputTag(const char * legacytag, const QString & boardId)
{
  return DataHelpers::getStringTagMappingName(Board::getLegacyAnalogsLookupTable(boardId == Board::BOARD_UNKNOWN ? getCurrentBoard()->getId() : boardId), legacytag);
}

Board::Board(const QString & id) :
  m_id(id),
  m_hwdefn(""),
  m_supported(false),
  m_name(""),
  m_loaded(false),
  m_valid(false),
  m_inputCnt({0, 0, 0, 0, 0, 0, 0, 0, 0}),
  m_switchCnt({0, 0, 0}),
  legacyTrimSourcesLookupTable(legacyTrimSourcesLut),
  trimSwitchesLookupTable(trimSwitchesLut),
  rawSwitchTypesLookupTable(RawSwitch::getRawSwitchTypesLookupTable()),
  rawSourceSpecialTypesLookupTable(RawSource::getSpecialTypesLookupTable())
{
  QJsonDocument *dfltdoc = new QJsonDocument();
  QJsonDocument *bddoc = new QJsonDocument();
  QJsonDocument *hwdoc = new QJsonDocument();

  if (Json::load(dfltdoc, QString("%1/%2.json").arg(BDDEFNSDIR).arg("default"))) {
    QJsonObject dfltobj = dfltdoc->object();
    // required for profile preferences firmware
    if (Json::exists(dfltobj, "modules")) {
      loadModules(dfltobj.value("modules"));
    }
  }

  if (Json::load(bddoc, QString("%1/%2.json").arg(BDDEFNSDIR).arg(id))) {
    QJsonObject bdobj = bddoc->object();
    // ignore intermediate definitions
    if (!Json::valueBool(bdobj, "hidden", false, false)) {
      m_supported = Json::valueBool(bdobj, "supported", true, false);
      m_name = Json::valueString(bdobj, "name", "unknown", false);
      m_hwdefn = Json::valueString(bdobj, "hwdefn", id, false);
      // required for profile preferences firmware
      if (bdobj.contains("modules")) {
        loadModules(bdobj.value("modules"));
      }

      // board unknown.json has no hwdefn
      if (m_id != BOARD_ID_UNKNOWN && Json::load(hwdoc, QString("%1/%2.json").arg(HWDEFNSDIR).arg(m_hwdefn))) {
        QJsonObject hwobj = hwdoc->object();

        if (Json::isObject(hwobj, "identity")) {
          const QJsonObject identobj = hwobj.value("identity").toObject();
          // required for firmware picker dialog
          m_identity.manufacturer = Json::valueStdString(identobj, "manufacturer", "unknown");
        } else {
          qDebug() << "Error - hwdefn:" << m_hwdefn << "does not have a valid identity block";
        }
      }
    } else {
      qDebug() << "Error: attempt to register hidden board id:" << id;
    }
  }

  delete bddoc;
  delete hwdoc;
  delete dfltdoc;
}

Board::~Board()
{
}

Board * Board::getBoard(const QString & id, bool forceLoad)
{
  return BoardFactories::getInstance().getBoard(id, forceLoad);
}

int Board::getCapability(const Capability capability) const
{
  switch (capability) {
    case Capability::Air:
      return !m_hardware.surface;

    case Capability::BacklightLevelMin:
      return m_hardware.backlight.min;

    case Capability::BacklightBright:
      return m_hardware.backlight.onBrightness;

    case Capability::BacklightDelay:
      return m_hardware.backlight.delay;

    case Capability::BacklightMode:
      return m_hardware.backlight.mode;

    case Capability::BacklightOffBright:
      return m_hardware.backlight.offBrightness;

    case Capability::BluetoothAuxPort:
      return m_hardware.bluetooth_aux_port;

    case Capability::BluetoothBuiltin:
      return m_hardware.bluetooth_builtin;

    case Capability::BluetoothOptional:
      return m_hardware.bluetooth_optional;

    case Capability::ContrastDefault:
      return m_hardware.contrast.dflt;

    // TODO remove when Modules refactored and use extModules
    case Capability::DefaultInternalModule:
      {
        int idx = 0;

        try {
          idx = std::stoi(DataHelpers::getStringTagMappingName(intModuleTypesLookupTable,
                                                               m_hardware.internalModules.dflt.data()));
        } catch (...) { idx = 0; }

        return idx;
      }

    case Capability::EepromSize:
      return m_hardware.eepromSize;

    case Capability::ExternalModuleSize:
      return getCapability(Capability::HasExternalModuleSupport) ?
             m_hardware.externalModules.size : Board::EXTMODSIZE_NONE;

    case Capability::FlashSize:
      return m_hardware.flashSize;

    case Capability::FlexIMUSensors:
      return m_inputCnt.flexIMUSensors;

    case Capability::FlexInputs:
      return (m_inputCnt.flexIMUSensors +
              m_inputCnt.flexJoystickAxes +
              m_inputCnt.flexPots +
              m_inputCnt.flexSliders +
              m_inputCnt.flexSwitches);

    case Capability::FlexSwitches:
      return m_switchCnt.flex;

    case Capability::FunctionSwitchColors:
      return m_cfs.rgb_led;

    case Capability::FunctionSwitches:
      return m_switchCnt.func;

    case Capability::FunctionSwitchGroups:
      return m_cfs.groups;

    case Capability::HasAudioMuteGPIO:
      return m_hardware.has_audio_mute;

    case Capability::HasAuxSerialMode:
      return m_hardware.has_aux_serial;

    case Capability::HasAuxSerialPower:
      return m_hardware.has_aux_serial_pwr;

    case Capability::HasAux2SerialMode:
      return m_hardware.has_aux2_serial;

    case Capability::HasAux2SerialPower:
      return m_hardware.has_aux2_serial_pwr;

    case Capability::HasBacklightColor:
      return m_display.backlight_color;

    case Capability::HasBacklightKeys:
      return m_hardware.backlight.keys;

    case Capability::HasBlingLEDS:
      return m_hardware.has_bling_leds;

    case Capability::HasChargeWhileOn:
      return m_hardware.chargeWhileOn;

    case Capability::HasColorLcd:
      return m_display.color;

    case Capability::HasCPUF4:
      return m_hardware.cpu_type == "STM32F4";

    case Capability::HasCPUH5:
      return m_hardware.cpu_type == "STM32H5";

    case Capability::HasCPUH7:
      return m_hardware.cpu_type == "STM32H7";

    case Capability::HasExternalAntenna:
      return m_hardware.externalAntenna;

    case Capability::HasExternalModuleSupport:
      return m_hardware.has_ext_module_support;

    case Capability::HasFlySkyGimbals:
      return m_hardware.flySkyGimbals;

    case Capability::HasHaptic:
      return m_hardware.haptic;

    case Capability::HasHardwareAntennaSwitch:
      return m_hardware.hwAntennaSwitch;

    case Capability::HasHats:
      return m_hardware.hats;

    case Capability::HasIMU:
      return m_hardware.has_imu;

    case Capability::HasInternalGPS:
      return m_hardware.has_internal_gps;

    case Capability::HasIntModuleCRSF:
      return getCapability(Capability::HasInternalModuleSupport) &&
             IS_IN_ARRAY(m_hardware.internalModules.available, "crsf");

    case Capability::HasIntModuleELRS:
      return getCapability(Capability::HasInternalModuleSupport) &&
             IS_IN_ARRAY(m_hardware.internalModules.available, "elrs");

    case Capability::HasIntModuleFlySky:
      return getCapability(Capability::HasInternalModuleSupport) &&
             (IS_IN_ARRAY(m_hardware.internalModules.available, "afhds2a") ||
              IS_IN_ARRAY(m_hardware.internalModules.available, "afhds3"));

    case Capability::HasIntModuleMulti:
      return getCapability(Capability::HasInternalModuleSupport) &&
             IS_IN_ARRAY(m_hardware.internalModules.available, "multi");

    case Capability::HasInternalModuleSupport:
      return m_hardware.has_int_module_support;

    case Capability::HasKeyLockCombo:
      return m_hardware.hasKeyLockCombo;

    case Capability::HasLUX:
      return m_inputCnt.lux;

    case Capability::HasModuleR9MMini:              // TODO revisit in Modules refactor
      return m_id == "xlite" || m_id == "xlites";

    case Capability::HasRTC:
      return m_inputCnt.rtcbat;

    case Capability::HasSDCard:
      return m_hardware.sdCard;

    case Capability::HasSportConnector:
      return m_hardware.sportPower;

    case Capability::HasStatusLedPwm:
      return m_hardware.status_led_pwm;

    case Capability::HasStickDeadZone:
      return m_hardware.stickDeadZone.enabled;

    case Capability::HasSwitchableJack:
      return m_hardware.switchableJack;

    case Capability::HasTopLcd:
      return m_hardware.topLCD;

    case Capability::HasTrainerEnabled:
      return m_hardware.trainerPort;

    case Capability::HasTrainerJackCrossover:
      return m_hardware.trainer_jack_crossover;

    case Capability::HasTrainerModuleCPPM:
      return m_hardware.trainerModuleCPPM;

    case Capability::HasTrainerModuleSBUS:
      return m_hardware.trainerModuleSBUS;

    case Capability::HasTxBatterySensor:
      return m_hardware.txBattery.sensor;

    case Capability::HasVBat:
      return m_inputCnt.vbat;

    case Capability::HasVCPSerialMode:
      return m_hardware.vcpSerialMode;

    case Capability::HasVoiceControl:
      return m_switchCnt.voice;

    case Capability::Inputs:
      return m_inputs.size();

    case Capability::InputSwitches:
      return m_inputCnt.switches;

    case Capability::IsLandscape:
      return m_display.w > m_display.h;

    case Capability::IsNarrowLayout:
      // refer radio/src/gui/colorlcd/libui/etx_lv_theme.h
      return (getCapability(Capability::IsPortrait) && getCapability(Capability::LcdWidth) == 320);

    case Capability::IsPortrait:
      return m_display.w < m_display.h;

    case Capability::IsWideLayout:
      // refer radio/src/gui/colorlcd/libui/etx_lv_theme.h
      return (!getCapability(Capability::IsNarrowLayout) && getCapability(Capability::LcdWidth) >= 800);

    case Capability::Keys:
      return m_keys.size();

    case Capability::LcdDepth:
      return m_display.depth;

    case Capability::LcdHeight:
      return m_display.h;

    case Capability::LcdOLED:
      return m_display.oled;

    case Capability::LcdWidth:
      return m_display.w;

    case Capability::MaxContrast:
      return m_hardware.contrast.max;

    case Capability::MaxVolume:
      return CPN_MAX_VOLUME;

    case Capability::MinContrast:
      return m_hardware.contrast.min;

    case Capability::MultiposPots:
      // assumes every input has potential to be one
      // index used for mapping 6 pos switches back to input
      return getCapability(Capability::Inputs);

    case Capability::MultiposPotsPositions:
      return CPN_MAX_MULTI_POS_POTS_POS;

    case Capability::NumFirstUsableModule:
      return m_hardware.has_int_module_support ? 0 : 1;

    case Capability::NumFunctionSwitchesPositions:
       return getCapability(Capability::FunctionSwitches) * CPN_MAX_SWITCH_POS;

    case Capability::NumTrims:
      return m_trims.size();

    case Capability::NumModules:
      return m_hardware.has_ext_module_support ? 2 : 1;

    case Capability::NumTrimSwitches:
      return getCapability(Capability::NumTrims) * CPN_MAX_TRIM_POS;

    case Capability::Pots:
      return m_inputCnt.flexPots;

    case Capability::PwrButtonPress:
      return m_hardware.pwrButtonPress;

    case Capability::RotaryEncoderNavigation:
      return m_hardware.rotEncNav;

    case Capability::Sliders:
      return m_inputCnt.flexSliders;

    case Capability::SportMaxBaudRate:
      return m_hardware.sport_max_baudrate;

    case Capability::StatusLedColors:
      return m_hardware.status_led_colors;

    case Capability::StickDeadZone:
      return m_hardware.stickDeadZone.range.dflt;

    case Capability::Sticks:
      return m_inputCnt.sticks;

    case Capability::Surface:
      return m_hardware.surface;

    case Capability::Switches:
      return (m_switchCnt.std +
              m_switchCnt.flex +
              m_switchCnt.func +
              m_switchCnt.voice);

    case Capability::SwitchesPositions:
      return getCapability(Capability::Switches) * CPN_MAX_SWITCH_POS;

    case Capability::SwitchesStandard:
      return m_switchCnt.std;

    case Capability::SwitchesVoice:
      return m_switchCnt.voice;

    default:
      qWarning() << "Warning: unknown capability:" << capability << "returned 0";
      return 0;
  }
}

QString Board::getCapabilityStr(const Capability capability) const
{
  switch (capability) {
    case Capability::CPU:
      return m_hardware.cpu.c_str();
    case Capability::CPUType:
      return m_hardware.cpu_type.c_str();
    case Capability::Manufacturer:
      return m_identity.manufacturer.c_str();
    default:
      qWarning() << "Warning: unknown capability:" << capability << "returned ''";
      return QString();
  }
}

// static
QString Board::getAxisName(int index)
{
  const QString axes[] = {
    tr("Left Horizontal"),
    tr("Left Vertical"),
    tr("Right Vertical"),
    tr("Right Horizontal"),
    tr("Aux. 1"),
    tr("Aux. 2"),
  };

  if (index < (int)DIM(axes))
    return axes[index];
  else
    return CPN_STR_UNKNOWN_ITEM;
}

// static
bool Board::exists(const QString & id)
{
  return BoardFactories::getInstance().isAvailable(id);
}

//  static
QString Board::switchTypeToString(int value)
{
  switch(value) {
    case Board::SWITCH_NOT_AVAILABLE:
      return tr("None");
    case Board::SWITCH_TOGGLE:
      return tr("2 Positions Toggle");
    case Board::SWITCH_2POS:
      return tr("2 Positions");
    case Board::SWITCH_3POS:
      return tr("3 Positions");
    case Board::SWITCH_GLOBAL:
      return tr("Global");
    case Board::SWITCH_FUNC:
      return tr("Function");
    default:
      return CPN_STR_UNKNOWN_ITEM;
  }
}

//  static
AbstractStaticItemModel * Board::switchTypeItemModel()
{
  AbstractStaticItemModel * mdl = new AbstractStaticItemModel();
  mdl->setName(AIM_BOARD_SWITCH_TYPE);

  for (int i = 0; i < Board::SWITCH_GLOBAL; i++) { // Function not required in lists
    mdl->appendToItemList(switchTypeToString(i), i, true, 0,
                          (i == Board::SWITCH_NOT_AVAILABLE ?
                           Board::SwitchTypeFlagNone :
                           (i < Board::SWITCH_3POS ? Board::SwitchTypeFlag2Pos : Board::SwitchTypeFlag3Pos)));
  }

  mdl->loadItemList();
  return mdl;
}

const QList<int> Board::supportedInternalModules() const
{
  QList<int> modules;
  modules.append((int)MODULE_TYPE_NONE);

  for (const auto &mod : m_hardware.internalModules.available) {
    int idx = -1;

    try {
      idx = std::stoi(DataHelpers::getStringTagMappingName(intModuleTypesLookupTable, mod.data()));
    } catch (...) { idx = -1; }

    // TODO elrs and crsf both map to crossfire module split in modules refactor
    if (idx > -1 && !modules.contains(idx))
      modules.append(idx);
  }

  //qDebug() << modules;
  return modules;
}

void Board::getBatteryRange(int & vmin, int & vmax, unsigned int & vwarn) const
{
  vmin = m_hardware.txBattery.vmin;
  vmax = m_hardware.txBattery.vmax;
  vwarn = m_hardware.txBattery.vwarn;
}

//  static
QString Board::externalModuleSizeToString(int value)
{
  switch(value) {
    case Board::EXTMODSIZE_NONE:
      return tr("None");
    case Board::EXTMODSIZE_STD:
      return tr("Standard");
    case Board::EXTMODSIZE_SMALL:
      return tr("Small");
    case Board::EXTMODSIZE_BOTH:
      return tr("Both");
    default:
      return CPN_STR_UNKNOWN_ITEM;
  }
}

//  static
int Board::externalModuleStringToSize(const QString & value)
{
  for (int i = 0; i < Board::EXTMODSIZE_COUNT; i++) {
    if (externalModuleSizeToString(i).toLower() == value)
      return i;
  }

  return -1;
}

//  static
AbstractStaticItemModel * Board::externalModuleSizeItemModel()
{
  AbstractStaticItemModel * mdl = new AbstractStaticItemModel();
  mdl->setName(AIM_BOARD_MODULE_SIZE);

  for (int i = 0; i < Board::EXTMODSIZE_COUNT; i++) {
    mdl->appendToItemList(externalModuleSizeToString(i), i);
  }

  mdl->loadItemList();
  return mdl;
}

//  static
QString Board::flexTypeToString(int value)
{
  switch(value) {
    case Board::FLEX_NONE:
      return tr("None");
    case Board::FLEX_POT:
      return tr("Pot");
    case Board::FLEX_POT_CENTER:
      return tr("Pot with detent");
    case Board::FLEX_SLIDER:
      return tr("Slider");
    case Board::FLEX_MULTIPOS:
      return tr("Multipos Switch");
    case Board::FLEX_AXIS_X:
      return tr("Axis X");
    case Board::FLEX_AXIS_Y:
      return tr("Axis Y");
    case Board::FLEX_SWITCH:
      return tr("Switch");
    default:
      return CPN_STR_UNKNOWN_ITEM;
  }
}

//  static
AbstractStaticItemModel * Board::flexTypeItemModel()
{
  AbstractStaticItemModel * mdl = new AbstractStaticItemModel();
  mdl->setName(AIM_BOARD_FLEX_TYPE);

  for (int i = 0; i < Board::FLEX_TYPE_COUNT; i++) {
    mdl->appendToItemList(flexTypeToString(i), i, true, 0,
                          (i == (int)Board::FLEX_SWITCH ?
                           Board::FlexTypeFlagSwitch :
                           Board::FlexTypeFlagNotSwitch));
  }

  mdl->loadItemList();
  return mdl;
}

const QString Board::radioModeString() const
{
  return getCapability(Capability::Air) ? tr("Flight") : tr("Drive");
}

const int Board::getInputIndex(QString val, LookupValueType lvt) const
{
  for (int i = 0; i < (int)m_inputs.size(); i++) {
    if ((lvt == LVT_TAG && m_inputs.at(i).tag.c_str() == val) ||
        (lvt == LVT_NAME && m_inputs.at(i).name.c_str() == val))
      return i;
  }

  return -1;
}

const QString Board::getInputName(int index) const
{
  try {
    return m_inputs.at(index).name.c_str();
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const QString Board::getInputTag(int index) const
{
  try {
    return m_inputs.at(index).tag.c_str();
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const int Board::getInputYamlIndex(const QString val, YamlLookupType ylt) const
{
  for (int i = 0; i < (int)m_inputs.size(); i++) {
    LookupValueType type = (ylt == YLT_CONFIG ? m_inputs.at(i).cfgYaml : m_inputs.at(i).refYaml);
    QString tmp = (type == LVT_NAME ? getInputName(i) : getInputTag(i));

    if (val == tmp)
      return getInputIndex(val, type);
  }

  return -1;
}

const QString Board::getInputYamlName(int index, YamlLookupType ylt) const
{
  try {
    return ((ylt == YLT_CONFIG ? m_inputs.at(index).cfgYaml : m_inputs.at(index).refYaml) == LVT_NAME) ?
            getInputName(index) :
            getInputTag(index);
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const int Board::getInputsCalibrated() const
{
  unsigned int cnt = 0;

  for (int i = 0; i < (int)m_inputs.size(); i++) {
     cnt += (int)isInputCalibrated(i);
  }

  return cnt;
}

const int Board::getInputTagOffset(QString tag) const
{
  for (int i = 0; i < (int)m_inputs.size(); i++) {
    if (tag == m_inputs.at(i).tag.c_str())
      return i;
  }

  return -1;
}

const int Board::getInputExtIndex(int index) const
{
  if (getCapability(Capability::Pots) > 0)
    return getInputTagOffset(QString("EXT%1").arg(index));

  return -1;
}

const int Board::getInputPotIndex(int index) const
{
  if (getCapability(Capability::Pots) > 0)
    return getInputTagOffset(QString("P%1").arg(index));

  return -1;
}

const int Board::getInputSliderIndex(int index) const
{
  if (getCapability(Capability::Sliders) > 0)
    return getInputTagOffset(QString("SL%1").arg(index));

  return -1;
}

const int Board::getInputThrottleIndex() const
{
  if (getCapability(Capability::Sticks) > 0)
    return getInputTagOffset(getCapability(Capability::Air) ? "RV" : "TH");

  return -1;
}

const int Board::getInputTypeOffset(AnalogInputType type) const
{
  for (int i = 0; i < (int)m_inputs.size(); i++) {
    if (type == m_inputs.at(i).type)
      return i;
  }

  return -1;
}

const Board::InputInfo Board::getInputInfo(int index) const
{
  InputInfo info;

  try {
    InputDefn defn = m_inputs.at(index);
    info.type = defn.type;
    info.tag = defn.tag;
    info.name = defn.name;
    info.shortName = defn.shortName;
    info.flexType = defn.flexType;
    info.inverted = defn.inverted;
  } catch (...) {
  }

  return info;
}

const int Board::getKeyIndex(QString key) const
{
  for (int i = 0; i < (int)m_keys.size(); i++) {
    if (m_keys.at(i).key.c_str() == key)
      return i;
  }

  return -1;
}

const Board::KeyInfo Board::getKeyInfo(int index) const
{
  KeyInfo info;

  try {
    KeyDefn defn = m_keys.at(index);
    info.name = defn.name;
    info.key = defn.key;
    info.label = defn.label;
  } catch (...) {
  }

  return info;
}

// static
int Board::getNumericSuffix(const std::string str)
{
  std::string suffix = std::string();

  for (int i = 0; i < (int)str.size(); i++) {
    if (str.substr(i, 1) >= "0" && str.substr(i, 1) <= "9")
      suffix.append(str.substr(i, 1));
  }

  if (!suffix.empty())
    return std::stoi(suffix);

  return -1;
}

const int Board::getCFSIndexForSwitch(int swIdx) const
{
  try {
    return m_switches.at(swIdx).isCustomSwitch ? m_switches.at(swIdx).customSwitchIdx : -1;
  } catch (...) {
  return -1;
  }
}

const int Board::getSwitchIndexForCFS(int cfsIdx) const
{
  for (int i = 0; i < (int)m_switches.size(); i++) {
    if (m_switches.at(i).isCustomSwitch && m_switches.at(i).customSwitchIdx == cfsIdx)
      return i;
  }

  return -1;
}

const int Board::getCFSOffsetForCFSIndex(const int index) const
{
  int cnt = 0;

  for (int i = 0; i < (int)m_switches.size(); i++) {
    if (m_switches.at(i).isCustomSwitch) {
      if (m_switches.at(i).customSwitchIdx == index)
        return cnt;
      else
        cnt++;
    }
  }

  return -1;
}

const int Board::getSwitchIndexForCFSOffset(const int offset) const
{
  int cnt = 0;

  for (int i = 0; i < (int)m_switches.size(); i++) {
    if (m_switches.at(i).isCustomSwitch) {
      if (cnt == offset)
        return i;
      else
        cnt++;
    }
  }

  return -1;
}

const int Board::getSwitchIndex(QString val, LookupValueType lvt) const
{
  for (int i = 0; i < (int)m_switches.size(); i++) {
    if ((lvt == LVT_TAG && m_switches.at(i).tag.c_str() == val) ||
        (lvt == LVT_NAME && m_switches.at(i).name.c_str() == val))
      return i;
  }

  return -1;
}

const Board::SwitchInfo Board::getSwitchInfo(int index) const
{
  Board::SwitchInfo info;

  try {
    SwitchDefn defn = m_switches.at(index);
    info.type = defn.type;
    info.tag = defn.tag;
    info.name = defn.name;
    info.dflt = defn.dflt;
    info.inverted = defn.inverted;
  } catch (...) {
  }

  return info;
}

const QString Board::getSwitchName(int index) const
{
  try {
    return m_switches.at(index).name.c_str();
  } catch (...) {
  return CPN_STR_UNKNOWN_ITEM;
  }
}

const QString Board::getSwitchTag(int index) const
{
  try {
    return m_switches.at(index).tag.c_str();
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const int Board::getSwitchTagNum(int index) const
{
  try {
    return getNumericSuffix(m_switches.at(index).tag.c_str());
  } catch (...) {
    return -1;
  }
}

const int Board::getSwitchTypeOffset(SwitchType type) const
{
  for (int i = 0; i < (int)m_switches.size(); i++) {
    if (type == m_switches.at(i).type)
      return i;
  }

  return -1;
}

const int Board::getSwitchYamlIndex(const QString val, YamlLookupType ylt) const
{
  for (int i = 0; i < (int)m_switches.size(); i++) {
    LookupValueType type = (ylt == YLT_CONFIG ? m_switches.at(i).cfgYaml : m_switches.at(i).refYaml);
    QString tmp = (type == LVT_NAME ? getSwitchName(i) : getSwitchTag(i));
    if (val == tmp)
      return getSwitchIndex(val, type);
  }

  return -1;
}

const QString Board::getSwitchYamlName(int index, YamlLookupType ylt) const
{
  try {
  return ((ylt == YLT_CONFIG ? m_switches.at(index).cfgYaml : m_switches.at(index).refYaml) == LVT_NAME) ?
          getSwitchName(index) :
          getSwitchTag(index);
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const int Board::getTrimIndex(QString val, LookupValueType lvt) const
{
  for (int i = 0; i < (int)m_trims.size(); i++) {
    if ((lvt == LVT_TAG && m_trims.at(i).tag.c_str() == val) ||
        (lvt == LVT_NAME && m_trims.at(i).name.c_str() == val))
      return i;
  }

  return -1;
}

const QString Board::getTrimName(int index) const
{
  try {
    return m_trims.at(index).name.c_str();
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const QString Board::getTrimTag(int index) const
{
  try {
    return m_trims.at(index).tag.c_str();
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const int Board::getTrimYamlIndex(const QString val, YamlLookupType ylt) const
{
  for (int i = 0; i < (int)m_trims.size(); i++) {
    LookupValueType type = (ylt == YLT_CONFIG ? m_trims.at(i).cfgYaml : m_trims.at(i).refYaml);
    QString tmp = (type == LVT_NAME ? getTrimName(i) : getTrimTag(i));
    if (val == tmp)
      return getTrimIndex(val, type);
  }

  return -1;
}

const QString Board::getTrimYamlName(int index, YamlLookupType ylt) const
{
  try {
    return ((ylt == YLT_CONFIG ? m_trims.at(index).cfgYaml : m_trims.at(index).refYaml) == LVT_NAME) ?
            getTrimName(index) :
            getTrimTag(index);
  } catch (...) {
    return CPN_STR_UNKNOWN_ITEM;
  }
}

const bool Board::isInputAvailable(int index) const
{
  try {
    return (m_inputs.at(index).type == AIT_STICK ||
           (m_inputs.at(index).type == AIT_FLEX &&
            (m_inputs.at(index).flexType != FLEX_NONE || isInputFlexIMUSensor(index)) &&
            !isInputFlexJoystickAxis(index)));
  } catch (...) {
    return false;
  }
}

const bool Board::isInputCalibrated(int index) const
{
  return (isInputStick(index) || isInputFlexPot(index) || isInputFlexSlider(index));
}

const bool Board::isInputConfigurable(int index) const
{
  return (isInputStick(index) || isInputFlexPot(index) || isInputFlexSlider(index));
}

const bool Board::isInputIgnored(int index) const
{
  return (isInputFlexJoystickAxis(index) || isInputSwitch(index));
}

const bool Board::isInputFlex(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_FLEX;
  } catch (...) {
    return false;
  }
}

const bool Board::isInputFlexIMUSensor(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_FLEX &&
           (m_inputs.at(index).flexType == FLEX_AXIS_X ||
            m_inputs.at(index).flexType == FLEX_AXIS_Y ||
            m_inputs.at(index).flexType == FLEX_G_FORCE);
  } catch (...) {
    return false;
  }
}

const bool Board::isInputFlexJoystickAxis(int index) const
{
  try {
    const char* val = m_inputs.at(index).tag.data();

    return (m_inputs.at(index).type == AIT_FLEX && m_inputs.at(index).tag.size() > 2 &&
            val[0] == 'J' && val[1] == 'S' && (val[2] == 'x' || val[2] == 'y'));
  } catch (...) {
    return false;
  }
}

const bool Board::isInputFlexPot(int index) const
{
  try {
    const char* val = m_inputs.at(index).tag.data();
    size_t len = m_inputs.at(index).tag.size();

    return (m_inputs.at(index).type == AIT_FLEX &&
            ((len > 1 && val[0] == 'P' && val[1] >= '0' && val[1] <= '9') ||
              (len > 3 && val[0] == 'E' && val[1] == 'X' && val[2] == 'T' && val[3] >= '0' && val[3] <= '9')));
  } catch (...) {
    return false;
  }
}

const bool Board::isInputFlexPotMultipos(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_FLEX &&
           m_inputs.at(index).flexType == FLEX_MULTIPOS;
  } catch (...) {
    return false;
  }
}

const bool Board::isInputFlexSlider(int index) const
{
  try {
    const char* val = m_inputs.at(index).tag.data();

    return (m_inputs.at(index).type == AIT_FLEX && m_inputs.at(index).tag.size() > 2 &&
            val[0] == 'S' && val[1] == 'L' && val[2] >= '0' && val[2] <= '9');
  } catch (...) {
    return false;
  }
}

const bool Board::isInputFlexSwitch(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_FLEX &&
           m_inputs.at(index).flexType == FLEX_SWITCH;
  } catch (...) {
    return false;
  }
}

const bool Board::isInputLUX(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_LUX;
  } catch (...) {
    return false;
  }
}

const bool Board::isInputRTCBat(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_RTC_BAT;
  } catch (...) {
    return false;
  }
}

const bool Board::isInputStick(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_STICK;
  } catch (...) {
    return false;
  }
}

const bool Board::isInputSwitch(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_SWITCH;
  } catch (...) {
    return false;
  }
}

const bool Board::isInputVBat(int index) const
{
  try {
    return m_inputs.at(index).type == AIT_VBAT;
  } catch (...) {
    return false;
  }
}

const bool Board::isSwitchConfigurable(int index) const
{
  try {
    if (index >= 0 && index < getCapability(Capability::Switches)) {
      if (isSwitchStd(index) || isSwitchFunc(index) || isSwitchVoice(index))
        return true;

      if (isSwitchFlex(index)) {
        int sfx = getNumericSuffix(m_switches.at(index).tag);
        if (sfx > 0 && sfx <= getCapability(Capability::FlexSwitches))
          return true;
      }
    }
  } catch (...) {
  }

  return false;
}

const bool Board::isSwitchStd(int index) const
{
  return !(isSwitchFlex(index) || isSwitchFunc(index) || isSwitchVoice(index));
}

const bool Board::isSwitchFlex(int index) const
{
  try {
    const char* val = m_switches.at(index).tag.data();

    return (m_switches.at(index).tag.size() > 2 &&
            val[0] == 'F' && val[1] == 'L' && val[2] >= '0' && val[2] <= '9');
  } catch (...) {
    return false;
  }
}

const bool Board::isSwitchFunc(int index) const
{
  try {
    return m_switches.at(index).customSwitchIdx >= 0;
  } catch (...) {
    return false;
  }
}

const bool Board::isSwitchVoice(int index) const
{
  return m_switches.at(index).grp == SWITCH_GROUP_VOICE;
}

bool Board::loadDefinition()
{
  if (m_loaded || m_id == BOARD_ID_UNKNOWN)
    return true;

  /*
    always load default.json first (saves having to include default in basedOn tree)
    next load hwdef then
    load board definitions tree
    each file can override previously set values or set new values
    though some overrides are rejected as not practical to apply
  */
  Stopwatch s1("Load Board");
  auto root = std::make_unique<TreeMap::Node>("root");

  bool success = loadDefinition(root.get(), QString("%1/%2.json").arg(BDDEFNSDIR).arg("default"));
  if (success) {
    success = loadDefinition(root.get(), QString("%1/%2.json").arg(HWDEFNSDIR).arg(m_hwdefn));
    if (success) {
      success = loadDefinition(root.get(), QString("%1/%2.json").arg(BDDEFNSDIR).arg(m_id));
      if (success) {
        success = postLoad();
      }
    }
  }

  if (!success)
    return false;

  qDebug() << "Board:" << getName() <<
              "inputs:" << getCapability(Capability::Inputs) <<
              "sticks:" << getCapability(Capability::Sticks) <<
              "pots:" << getCapability(Capability::Pots) <<
              "sliders:" << getCapability(Capability::Sliders) <<
              "imu sensors:" << getCapability(Capability::FlexIMUSensors) <<
              "joystick axes:" << m_inputCnt.flexJoystickAxes <<
              "flex inputs:" << getCapability(Capability::FlexInputs) <<
              "input switches:" << getCapability(Capability::InputSwitches) <<
              "trims:" << getCapability(Capability::NumTrims) <<
              "keys:" << getCapability(Capability::Keys) <<
              "std switches:" << getCapability(Capability::SwitchesStandard) <<
              "flex switches:" << getCapability(Capability::FlexSwitches) <<
              "func switches:" << getCapability(Capability::FunctionSwitches) <<
              "voice switches:" << getCapability(Capability::SwitchesVoice) <<
              "rtcbat:" << getCapability(Capability::HasRTC) <<
              "vbat:" << getCapability(Capability::HasVBat) <<
              "lux:" << getCapability(Capability::HasLUX);

  m_loaded = true;
  m_valid = true;
  s1.report(m_id);
  return true;
}

// Warning: this function is recursive
bool Board::loadDefinition(TreeMap::Node * parent, const QString & path)
{
  bool success = true;
  QJsonDocument *doc = new QJsonDocument();
  QJsonObject o;
  auto child = std::make_unique<TreeMap::Node>(QFileInfo(path).baseName().toStdString());

  if (TreeMap::addChild(parent, child.get())) {
    if (Json::load(doc, path)) {
      if (doc->isObject()) {
        o = doc->object();

        // for each dependency walk to its root and retrace path loading definitions
        if (Json::isArray(o,"basedOn")) {
          QJsonArray a = o.value("basedOn").toArray();

          for (QJsonArray::const_iterator it = a.constBegin(); it != a.constEnd(); ++it) {
            if ((*it).isString()) {
              QString p = QString("%1/%2.json").arg(QFileInfo(path).path()).arg((*it).toString());
              success = loadDefinition(child.get(), p);
              if (!success)
                break;
            }
          }
        }
      }
    } else
      success = false;
  } else
    success = false;

  if (!success) {
    qCritical() << "CRITICAL: Load definition" << path << "unsuccessful";
    delete doc;
    return false;
  }

  qDebug() << "Loading values from:" << path;

  // key: supported is not manditory and if omitted it is assumed true
  // if an earlier definition contained "supported": false
  // we need to override with true if it is omitted in a later file
  m_supported = Json::valueBool(o, "supported", true, false);

  // keys not processed in iteration
  const QStringList skipKeys {"basedOn", "comments", "hidden", "hwdefn",
                              "modules", "name", "supported", "touch", "usb"};

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    //JSON_KEY_VAL(it);
    // skip early to save processing time and avoid unknown key warning messages
    if (skipKeys.contains(it.key()))
      continue;

    else if (it.key() == "adc_inputs")
      loadADCInputs(it);

    else if (it.key() == "contrast")
      Json::loadRange(it, m_hardware.contrast);

    else if (it.key() == "backlight")
      loadBacklight(it);

    else if (it.key() == "chargeWhileOn")
      m_hardware.chargeWhileOn = Json::valueBool(it, m_hardware.chargeWhileOn);

    else if (it.key() == "display")
      loadDisplay(it);

    else if (it.key() == "eepromSize")
      m_hardware.eepromSize = Json::valueInt(it, m_hardware.eepromSize, 32 * 1024);

    else if (it.key() == "externalAntenna")
      m_hardware.externalAntenna = Json::valueBool(it, m_hardware.externalAntenna);

    else if (it.key() == "flashSize")
      m_hardware.flashSize = Json::valueInt(it, m_hardware.flashSize, 2 * 1024 * 1024);

    else if (it.key() == "flySkyGimbals")
      m_hardware.flySkyGimbals = Json::valueBool(it, m_hardware.flySkyGimbals);

    else if (it.key() == "hwAntennaSwitch")
      m_hardware.hwAntennaSwitch = Json::valueBool(it, m_hardware.hwAntennaSwitch);

    else if (it.key() == "hats")
      m_hardware.hats = Json::valueBool(it, m_hardware.hats);

    else if (it.key() == "haptic")
      loadHaptic(it);

    else if (it.key() == "hardware")
      loadHardware(it);

    else if (it.key() == "imu")
      m_hardware.has_imu = true;

    else if (it.key() == "identity")
      loadIdentity(it);

    else if (it.key() == "keys")
      loadKeys(it);

    else if (it.key() == "key_lock_combo")
      m_hardware.hasKeyLockCombo = (it->isArray() && it->toArray().size() == 2 ? true : m_hardware.hasKeyLockCombo);

    else if (it.key() == "leds")
      loadLEDS(it);

    else if (it.key() == "pwrButtonPress")
      m_hardware.pwrButtonPress = Json::valueBool(it, m_hardware.pwrButtonPress);

    else if (it.key() == "rotenc")  // object in hwdefs and bool in bddefs
      m_hardware.rotEncNav = true;

    else if (it.key() == "sdCard")
      m_hardware.sdCard = Json::valueBool(it, m_hardware.sdCard);

    else if (it.key() == "stickDeadZone")
      loadStickDeadZone(it);

    else if (it.key() == "sportPower")
      m_hardware.sportPower = Json::valueBool(it, m_hardware.sportPower);

    else if (it.key() == "switchableJack")
      m_hardware.switchableJack = Json::valueBool(it, m_hardware.switchableJack);

    else if (it.key() == "switches")
      loadSwitches(it);

    else if (it.key() == "timers")
      continue;

    else if (it.key() == "topLCD")
      m_hardware.topLCD = Json::valueBool(it, m_hardware.topLCD);

    else if (it.key() == "trainer")
      loadTrainer(it);

    else if (it.key() == "trainerModuleCPPM")
      m_hardware.trainerModuleCPPM = Json::valueBool(it, m_hardware.trainerModuleCPPM);

    else if (it.key() == "trainerModuleSBUS")
      m_hardware.trainerModuleSBUS = Json::valueBool(it, m_hardware.trainerModuleSBUS);

    else if (it.key() == "trims")
      loadTrims(it);

    else if (it.key() == "txBattery")
      loadTxBattery(it);

    else if (it.key() == "vcpSerialMode")
      m_hardware.vcpSerialMode = Json::valueBool(it, m_hardware.vcpSerialMode);

    else
      JSON_NO_RULE(it);
  }

  delete doc;
  return true;
}

void Board::loadADCInputs(QJsonObject::const_iterator & oit)
{
  JSON_OBJ_INIT_R(oit, o);

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    if (it.key() == "comments" || it.key() == "adcs")
      continue;
    else if (it.key() == "inputs")
      loadInputs(it);
    else
      JSON_NO_RULE(it);
  }
}

void Board::loadBacklight(QJsonObject::const_iterator & oit)
{
  JSON_OBJ_INIT_R(oit, o);

  BacklightDefn & bd = m_hardware.backlight;

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    if (it.key() == "comments" || it.key() == "backlight_bdtr")
      continue;

    //JSON_KEY_VAL(it);
    else if (it.key() == "delay")
      bd.delay = Json::valueInt(it, bd.delay);

    else if (it.key() == "has_backlight_color")
      m_display.backlight_color = Json::valueBool(it, false);

    else if (it.key() == "keys")
      bd.keys = Json::valueBool(it, bd.keys);

    else if (it.key() == "min")
      bd.min = Json::valueInt(it, bd.min);

    else if (it.key() == "mode")
      bd.mode = Json::valueInt(it, bd.mode);

    else if (it.key() == "offBrightness")
      bd.offBrightness = Json::valueInt(it, bd.offBrightness);

    else if (it.key() == "onBrightness")
      bd.onBrightness = Json::valueInt(it, bd.onBrightness);

    // hwdefns has key but not used so suppress errors
    //else
    //  JSON_NO_RULE(it);
  }
}

void Board::loadDisplay(QJsonObject::const_iterator & it)
{
  //JSON_ITER_VAL(it);
  JSON_OBJ_INIT_R(it, o);

  m_display.depth = Json::valueInt(o, "lcd_depth", m_display.depth);
  m_display.color = m_display.depth == 16 ? 1 : 0;
  m_display.h = Json::valueInt(o, "lcd_h", m_display.h);
  m_display.w = Json::valueInt(o, "lcd_w", m_display.w);
  m_display.phys_h = Json::valueInt(o, "lcd_phys_h", m_display.phys_h);
  m_display.phys_w = Json::valueInt(o, "lcd_phys_w", m_display.phys_w);
  m_display.oled = Json::valueBool(o, "oled_screen", m_display.oled, false);
}

void Board::loadHaptic(QJsonObject::const_iterator & oit)
{
  //JSON_ITER_VAL(oit);
  JSON_OBJ_INIT_R(oit, o);
  m_hardware.haptic = Json::valueBool(o, "haptic_pwm", m_hardware.haptic, false);
}

void Board::loadHardware(QJsonObject::const_iterator & it)
{
  //JSON_ITER_VAL(it);
  JSON_OBJ_INIT_R(it, o);

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    if (it.key() == "comments")
      continue;

    //JSON_KEY_VAL(it);
    else if (it.key() == "bluetooth") {
      m_hardware.bluetooth_builtin = Json::valueString(o, "bluetooth") == "builtin";
      m_hardware.bluetooth_optional = Json::valueString(o, "bluetooth") == "optional";
    }

    else if (it.key() == "bluetooth_aux_port")
      m_hardware.bluetooth_aux_port = Json::valueInt(o, "bluetooth_aux_port", m_hardware.bluetooth_aux_port);

    else if (it.key() == "cpu")
      m_hardware.cpu = Json::valueStdString(o, "cpu", m_hardware.cpu);

    else if (it.key() == "cpu_type")
      m_hardware.cpu_type = Json::valueStdString(o, "cpu_type", m_hardware.cpu_type);

    else if (it.key() == "has_audio_mute")
      m_hardware.has_audio_mute = Json::valueBool(o, "has_audio_mute", m_hardware.has_audio_mute);

    else if (it.key() == "has_aux_serial")
      m_hardware.has_aux_serial = Json::valueBool(o, "has_aux_serial", m_hardware.has_aux_serial);

    else if (it.key() == "has_aux_serial_pwr")
      m_hardware.has_aux_serial_pwr = Json::valueBool(o, "has_aux_serial_pwr", m_hardware.has_aux_serial_pwr);

    else if (it.key() == "has_aux2_serial")
      m_hardware.has_aux2_serial = Json::valueBool(o, "has_aux2_serial", m_hardware.has_aux2_serial);

    else if (it.key() == "has_aux2_serial_pwr")
      m_hardware.has_aux2_serial_pwr = Json::valueBool(o, "has_aux2_serial_pwr", m_hardware.has_aux2_serial_pwr);

    else if (it.key() == "has_ext_module_support")
      m_hardware.has_ext_module_support = Json::valueBool(o, "has_ext_module_support", m_hardware.has_ext_module_support);

    else if (it.key() == "has_int_module_support")
      m_hardware.has_int_module_support = Json::valueBool(o, "has_int_module_support", m_hardware.has_int_module_support);

    else if (it.key() == "has_internal_gps")
      m_hardware.has_internal_gps = Json::valueBool(o, "has_internal_gps", m_hardware.has_internal_gps);

    else if (it.key() == "sport_max_baudrate")
      m_hardware.sport_max_baudrate = Json::valueInt(o, "sport_max_baudrate", m_hardware.sport_max_baudrate);

    else if (it.key() == "surface")
      m_hardware.surface = Json::valueBool(o, "surface", m_hardware.surface);

    else
      JSON_NO_RULE(it);
  }
}

void Board::loadIdentity(QJsonObject::const_iterator & oit)
{
  //JSON_KEY_VAL(oit);
  JSON_OBJ_INIT_R(oit, o);
  m_identity.manufacturer = Json::valueStdString(o, "manufacturer", m_identity.manufacturer);
  m_identity.model = Json::valueStdString(o, "model", m_identity.model);
  m_identity.usb_manufacturer = Json::valueStdString(o, "usb_manufacturer", m_identity.usb_manufacturer);
  m_identity.usb_product = Json::valueStdString(o, "usb_product", m_identity.usb_product);
}

void Board::loadInputs(QJsonObject::const_iterator & oit)
{
  JSON_ARR_INIT_R(oit, a);

  for (QJsonArray::const_iterator it = a.constBegin(); it != a.constEnd(); ++it) {
    //JSON_ITER_VAL(it);
    JSON_OBJ_INIT_C(it, o);
    InputDefn defn;
    defn.tag = Json::valueStdString(o, "name", defn.tag);

    std::string type = Json::valueStdString(o, "type");
    defn.type = (AnalogInputType)DataHelpers::getStringTagMappingIndex(inputTypesLookupTable, type.c_str());

    if (defn.type == AIT_STICK)
      defn.refYaml = LVT_NAME;

    if (Json::exists(o, "inverted")) {
      const QJsonValue inv = o.value("inverted");
      defn.inverted = inv.isString() ? !inv.toString().isEmpty() : inv.toBool();
    }

    defn.name = Json::valueStdString(o, "label", defn.name, false);
    defn.shortName = Json::valueStdString(o, "short_label", defn.shortName, false);

    std::string dflt = Json::valueStdString(o, "default", "", false);

    if (defn.type == AIT_FLEX) {
      int idx = DataHelpers::getStringTagMappingIndex(flexTypesLookupTable, dflt.c_str());
      defn.flexType = (FlexType)(idx < 0 ? FLEX_NONE : idx);
    }

    // check for existing input
    int idx = getInputIndex(defn.tag.c_str(), LVT_TAG);

    if (idx < 0) {
      m_inputs.insert(m_inputs.end(), defn);
    } else {
      m_inputs[idx] = defn;
      qWarning() << "Input overridden:" << defn.tag;
    }
  }
}

void Board::loadKeys(QJsonObject::const_iterator & oit)
{
  JSON_ARR_INIT_R(oit, a);

  for (QJsonArray::const_iterator it = a.constBegin(); it != a.constEnd(); ++it) {
    //JSON_ITER_VAL(it);
    JSON_OBJ_INIT_C(it, o);
    KeyDefn k;
    k.name = Json::valueStdString(o, "name", k.name);
    k.key = Json::valueStdString(o, "key", k.key);
    k.label = Json::valueStdString(o, "label", k.label);
    k.tag = k.name;

    // check for existing key
    int idx = getInputIndex(k.tag.c_str(), LVT_TAG);

    if (idx < 0) {
      m_keys.insert(m_keys.end(), k);
    } else {
      m_keys[idx] = k;
      qWarning() << "Key overridden:" << k.tag;
    }
  }
}

void Board::loadLEDS(QJsonObject::const_iterator & it)
{
  //JSON_ITER_VAL(it);
  JSON_OBJ_INIT_R(it, o);
  int cfs_led_strip_length = 0;
  int cfs_leds_per_switch = 0;

  m_hardware.has_bling_leds = Json::valueInt(o, "bling_led_strip_length", m_hardware.has_bling_leds, false);
  cfs_leds_per_switch = Json::valueInt(o, "cfs_leds_per_switch", cfs_leds_per_switch, false);
  cfs_led_strip_length = Json::valueInt(o, "cfs_led_strip_length", cfs_led_strip_length, false);

  if (Json::valueBool(o, "status_leds", false, false)) {
    if (Json::valueBool(o, "status_led_rgb_strip", false, false))
      m_hardware.status_led_colors = 0b111;
    else
      m_hardware.status_led_colors = (o.contains("led_red_gpio")   ? 0b001 : 0) |
                                     (o.contains("led_green_gpio") ? 0b010 : 0) |
                                     (o.contains("led_blue_gpio")  ? 0b100 : 0);
  }

  if (Json::exists(o, "status_led_pwm_timer"))
    m_hardware.status_led_pwm = true;

  m_cfs.groups = cfs_leds_per_switch ? cfs_led_strip_length / (2 * cfs_leds_per_switch) : 0;
  m_cfs.rgb_led = m_cfs.groups > 0;
}

void Board::loadModules(const QJsonValue & obj)
{
  if (obj.isArray()) {
    const QJsonArray &a = obj.toArray();
    loadModules(a);
  } else
    qCritical() << "Error: not an array" << obj;
}

void Board::loadModules(QJsonObject::const_iterator & oit)
{
  JSON_ARR_INIT_R(oit, a);
  loadModules(a);
}

void Board::loadModules(const QJsonArray & a)
{
  for (QJsonArray::const_iterator it = a.constBegin(); it != a.constEnd(); ++it) {
    JSON_OBJ_INIT_C(it, o);

    for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
      if (it.key() == "comments")
        continue;

      //JSON_KEY_VAL(it);

      if (it.key() == "external")
        loadModules(it, m_hardware.externalModules);

      else if (it.key() == "internal")
        loadModules(it, m_hardware.internalModules);

      else
        JSON_NO_RULE(it);
    }
  }
}

void Board::loadModules(QJsonObject::const_iterator & oit, ModulesDefn & modules)
{
  JSON_OBJ_INIT_R(oit, o)

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    if (it.key() == "comments")
      continue;

    //JSON_KEY_VAL(it);

    if (it.key() == "available") {
      if (it.value().isArray()) {
        for (const auto &mod : it.value().toArray()) {
          int idx = 0;
          try {
            idx = std::stoi(DataHelpers::getStringTagMappingName(intModuleTypesLookupTable,
                                                                 mod.toString().toLatin1().constData()));
          } catch (...) { idx = -1; }

          if (idx > -1) {
            if (IS_IN_ARRAY(modules.available, mod.toString().toStdString()))
              qWarning() << "Warning: duplicate module ignored:" << mod.toString();
            else
              modules.available.push_back(mod.toString().toStdString());
          } else {
            qWarning() << "Warning: unsupported module:" << mod.toString();
          }
        }
      }
    }
    else if (it.key() == "default") {
      int idx = 0;
      try {
      idx = std::stoi(DataHelpers::getStringTagMappingName(intModuleTypesLookupTable,
                                                            Json::valueStdString(it).c_str()));
      } catch (...) { idx = -1; }
      modules.dflt = idx > -1 ? Json::valueStdString(it) : "";
    }
    // TODO remove in modules refactor
    else if (it.key() == "size") {
      int idx = DataHelpers::getStringTagMappingIndex(extModuleSizeLookupTable,
                                                      Json::valueStdString(it).c_str());
      modules.size = idx > -1 ? idx : EXTMODSIZE_NONE;
    }
    else
      JSON_NO_RULE(it);
  }
}

void Board::loadStickDeadZone(QJsonObject::const_iterator & oit)
{
  //JSON_ITER_VAL(oit);
  JSON_OBJ_INIT_R(oit, o);

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    if (it.key() == "comments")
      continue;
    //JSON_ITER_VAL(it);

    else if (it.key() == "enabled")
      m_hardware.stickDeadZone.enabled = Json::valueBool(o, "enabled", m_hardware.stickDeadZone.enabled);

    else if (it.key() == "min")
      m_hardware.stickDeadZone.range.min = Json::valueInt(o, "min", m_hardware.stickDeadZone.range.min, false, 128);

    else if (it.key() == "max")
      m_hardware.stickDeadZone.range.max = Json::valueInt(o, "max", m_hardware.stickDeadZone.range.max, false, 128);

    else if (it.key() == "default")
      m_hardware.stickDeadZone.range.dflt = Json::valueInt(o, "default", m_hardware.stickDeadZone.range.dflt, false, 128);

    else
      JSON_NO_RULE(it);
  }
}

void Board::loadSwitches(QJsonObject::const_iterator & oit)
{
  JSON_ARR_INIT_R(oit, a);

  for (QJsonArray::const_iterator it = a.constBegin(); it != a.constEnd(); ++it) {
    //JSON_ITER_VAL(it);
    JSON_OBJ_INIT_C(it, o);
    SwitchDefn sw;

    sw.name = Json::valueStdString(o, "name");
    sw.tag = sw.name;

    int idx = DataHelpers::getStringTagMappingIndex(switchTypesLookupTable,
                                                    Json::valueStdString(o, "type", "NONE", false).c_str());
    sw.type = idx < 0 ? SWITCH_NOT_AVAILABLE : (SwitchType)idx;

    sw.flags = Json::valueInt(o, "flags", sw.flags, false);
    sw.inverted = Json::valueBool(o, "inverted", sw.inverted, false);

    idx = DataHelpers::getStringTagMappingIndex(switchTypesLookupTable,
                                                Json::valueStdString(o, "default", "NONE", false).c_str());
    sw.dflt = idx < 0 ? SWITCH_NOT_AVAILABLE : (SwitchType)idx;

    if (Json::isArray(o, "display")) {
      const QJsonArray &d = o.value("display").toArray();

      if (d.size() >= 2) {
        if (d.at(0).isDouble())
          sw.display.x = (unsigned int)d.at(0).toInt(0);
        if (d.at(1).isDouble())
          sw.display.y = (unsigned int)d.at(1).toInt(0);
      }
    }

    sw.isCustomSwitch = Json::valueBool(o, "is_cfs", sw.isCustomSwitch, false);
    sw.customSwitchIdx = Json::valueInt(o, "cfs_idx", sw.customSwitchIdx, false);

    // special handing for ADC
    if (sw.type == SWITCH_ADC) {
      if (sw.dflt == SWITCH_TOGGLE) {
        // this could be 2 or 3 position toggle so play safe
        // it therefore has an impact on configuring hardware, available switches, simulator widget, yaml encode and decode
        sw.dflt = SWITCH_3POS;
      }
      // make the same
      sw.type = sw.dflt;
    }

    sw.physical = Json::valueBool(o, "physical", sw.physical, false);

    idx = DataHelpers::getStringTagMappingIndex(switchGroupsLookupTable,
                                                Json::valueStdString(o, "group", "NONE", false).c_str());
    sw.grp = idx < 0 ? SWITCH_GROUP_NONE : (SwitchGroup)idx;

    // check for existing switch
    idx = getInputIndex(sw.tag.c_str(), LVT_TAG);

    if (idx < 0) {
      m_switches.insert(m_switches.end(), sw);
    } else {
      m_switches[idx] = sw;
      qWarning() << "Switch overridden:" << sw.tag;
    }
  }
}

void Board::loadTrainer(QJsonObject::const_iterator & oit)
{
  //JSON_ITER_VAL(oit);
  JSON_OBJ_INIT_R(oit, o);
  m_hardware.trainer_jack_crossover = Json::valueBool(o, "trainer_jack_crossover", m_hardware.trainer_jack_crossover, false);
  m_hardware.trainerPort = (Json::exists(o, "trainer_in_gpio") && Json::exists(o, "trainer_out_gpio"));
}

void Board::loadTrims(QJsonObject::const_iterator & oit)
{
  JSON_ARR_INIT_R(oit, a);

  for (QJsonArray::const_iterator it = a.constBegin(); it != a.constEnd(); ++it) {
    //JSON_ITER_VAL(it);
    JSON_OBJ_INIT_C(it, o);
    TrimDefn t;
    t.name = Json::valueStdString(o, "name", t.name);
    t.tag = t.name;

    // check for existing trim
    int idx = getInputIndex(t.tag.c_str(), LVT_TAG);

    if (idx < 0) {
      m_trims.insert(m_trims.end(), t);
    } else {
      m_trims[idx] = t;
      qWarning() << "Trim overridden:" << t.tag;
    }
  }
}

void Board::loadTxBattery(QJsonObject::const_iterator & oit)
{
  //JSON_ITER_VAL(oit);
  JSON_OBJ_INIT_R(oit, o);

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    if (it.key() == "comments")
      continue;
    //JSON_ITER_VAL(it);

    else if (it.key() == "sensor")
      m_hardware.txBattery.sensor = Json::valueBool(o, "sensor", m_hardware.txBattery.sensor);

    else if (it.key() == "vmin")  // TODO move offsets to yaml decode/encode
      m_hardware.txBattery.vmin = (Json::valueInt(o, "vmin", m_hardware.txBattery.vmin + 90, false, 160, 30) - 90);

    else if (it.key() == "vmax")  // TODO move offsets to yaml decode/encode
      m_hardware.txBattery.vmax = (Json::valueInt(o, "vmax", m_hardware.txBattery.vmax + 120, false, 160, 30) - 120);

    else if (it.key() == "vwarn")
      m_hardware.txBattery.vwarn = Json::valueInt(o, "vwarn", m_hardware.txBattery.vwarn, false, 160, 30);

    else
      JSON_NO_RULE(it);
  }
}

// manual additions, fix ups, initialisation and compute counts
bool Board::postLoad()
{
  // ensure the default internal module is set in case default is not parsed
  if (m_hardware.internalModules.available.size() > 0 &&
      m_hardware.internalModules.dflt == "")
    m_hardware.internalModules.dflt = m_hardware.internalModules.available.at(0);

  // hwdefn json files do not normally specify stick labels so load legacy labels
  for (auto &defn : m_inputs) {
    if (defn.type == AIT_STICK && defn.name.empty())
      defn.name = DataHelpers::getStringTagMappingName(stickNamesLookupTable, defn.tag.c_str());
  }

  // Set default labels for LUX inputs if not provided by JSON
  for (auto &defn : m_inputs) {
    if (defn.type == AIT_LUX) {
      if (defn.name.empty())
        defn.name = "Ambient light";
      if (defn.shortName.empty())
        defn.shortName = "Light";
    }
  }

  // Most hwdefn json files do not contain gyro input definitions
  if (getCapability(Capability::HasIMU)) {
    if (getInputIndex("TILT_X", LVT_TAG) < 0) {
      InputDefn defn;
      defn.type = AIT_FLEX;
      defn.tag = "TILT_X";
      defn.name = "Tltx";
      defn.shortName = "X";
      defn.flexType = FLEX_AXIS_X;
      defn.inverted = false;
      defn.cfgYaml = LVT_TAG;
      defn.refYaml = LVT_TAG;
      m_inputs.insert(m_inputs.end(), defn);
    }

    if (getInputIndex("TILT_Y", LVT_TAG) < 0) {
      InputDefn defn;
      defn.type = AIT_FLEX;
      defn.tag = "TILT_Y";
      defn.name = "Tlty";
      defn.shortName = "Y";
      defn.flexType = FLEX_AXIS_Y;
      defn.inverted = false;
      defn.cfgYaml = LVT_TAG;
      defn.refYaml = LVT_TAG;
      m_inputs.insert(m_inputs.end(), defn);
    }
  }

  // must do last
  setInputCounts();
  setSwitchCounts();
  return true;
}

// capabilities use these counts and more efficient to perform calculations once
void Board::setInputCounts()
{
  for (int i = 0; i < (int)m_inputs.size(); i++) {
    if (isInputStick(i))
      m_inputCnt.sticks++;
    else if (isInputFlexPot(i))
      m_inputCnt.flexPots++;
    else if (isInputFlexSlider(i))
      m_inputCnt.flexSliders++;
    else if (isInputFlexIMUSensor(i))
      m_inputCnt.flexIMUSensors++;
    else if (isInputFlexJoystickAxis(i))
      m_inputCnt.flexJoystickAxes++;
    else if (isInputFlexSwitch(i))
      m_inputCnt.lux++;
    else if (isInputLUX(i))
      m_inputCnt.lux++;
    else if (isInputRTCBat(i))
      m_inputCnt.rtcbat++;
    else if (isInputVBat(i))
      m_inputCnt.vbat++;
  }
}

// capabilities use these counts and more efficient to perform calculations once
void Board::setSwitchCounts()
{
  for (int i = 0; i < (int)m_switches.size(); i++) {
    if (isSwitchStd(i))
      m_switchCnt.std++;
    else if (isSwitchFlex(i))
      m_switchCnt.flex++;
    else if (isSwitchFunc(i))
      m_switchCnt.func++;
    else if (isSwitchVoice(i))
      m_switchCnt.voice++;
  }
}

// TODO REMOVE BEFORE MERGING
void Board::buildJson()
{
  // create list of firmware with HasIntModuleELRS = true
  // use to change available internal module crsf to elrs
  QFile fwcaps("/utils/edgetx/vscode/buildfwcaps.txt");
  if (!fwcaps.open(QIODevice::ReadOnly | QIODevice::Text))
    return;

  QTextStream fwcapsin(&fwcaps);
  const QStringList fwcapsheader = fwcapsin.readLine().split(";");
  QStringList strlHasIntModuleELRS;

  do {
    QStringList fwcapsrec = fwcapsin.readLine().split(";");
    if (fwcapsrec.at(fwcapsheader.indexOf("name")) == "HasIntModuleELRS" &&
        fwcapsrec.at(fwcapsheader.indexOf("value")) == "1")
      strlHasIntModuleELRS.append(fwcapsrec[fwcapsheader.indexOf("id")]);
  } while (!fwcapsin.atEnd());

  fwcaps.close();

  qDebug() << "HasIntModuleELRS" << strlHasIntModuleELRS;

  QFile regbds("/utils/edgetx/vscode/buildregbds.txt");
  if (!regbds.open(QIODevice::ReadOnly | QIODevice::Text))
    return;

  QTextStream regbdsin(&regbds);
  const QStringList regbdheader = regbdsin.readLine().split(";");
  QStringList regbdrec;

  QFile regcaps("/utils/edgetx/vscode/buildregbdcaps.txt");
  if (!regcaps.open(QIODevice::ReadOnly | QIODevice::Text))
    return;

  QTextStream regcapsin(&regcaps);
  const QStringList regcapsheader = regcapsin.readLine().split(";");
  //  read all reg caps into array to save re-reading every board
  QList<QStringList> regcapsarray;
  QStringList regcapsrec = regcapsin.readLine().split(";");
  while (!regcapsin.atEnd()) {
    regcapsarray.append(regcapsin.readLine().split(";"));
  }
  regcaps.close();

  QFile caps("/utils/edgetx/vscode/buildbdcaps.txt");
  if (!caps.open(QIODevice::ReadOnly | QIODevice::Text))
    return;

  QTextStream capsin(&caps);
  const QStringList capsheader = capsin.readLine().split(";");
  QStringList capsrec;

  const QStringList hasInputsAccl = {"gx10", "gx15", "tx15", "tx16smk3", "v15", "v16"};
  const QStringList hasSwitchesFlex = {"f16", "mt12", "tx16s", "tx16smk3", "v16"};
  const QStringList hasSwitchesVoice = {"v16"};
  const QStringList hasTxBatterySensor = {"v15"};
  const QStringList hasChargeWhileOn = {"gx10", "gx15", "n14", "tx16smk3", "tx15"};
  const QStringList hasHats = {"el18", "nv14", "pl18", "pl18ev", "pl18u"};
  const QStringList stickDeadZone = {"el18", "nv14", "pl18", "pl18ev", "pl18u"};
  const QStringList unsupported = {"lr3pro", "t12", "t8", "tlite", "tpro", "tx12", "x7", "x9d", "x9d+", "x9lite", "x9lites", "xlite", "xlites" };

  while (!regbdsin.atEnd()) {
    regbdrec = regbdsin.readLine().split(";");
    const QString hwdef = regbdrec.at(regbdheader.indexOf("hwdef"));

    if (hwdef.isEmpty())
      continue;

    QJsonObject obj;

    if (unsupported.contains(hwdef))
      obj["supported"] = QJsonValue(false);

    obj["name"] = regbdrec[regbdheader.indexOf("name")];
    QJsonArray basedOn;
    basedOn.append(regbdrec[regbdheader.indexOf("lcd")]);

    if (hasInputsAccl.contains(hwdef))
      basedOn.append("inputs_accl");

    if (hasSwitchesFlex.contains(hwdef))
      basedOn.append("switches_flex");

    if (hasSwitchesVoice.contains(hwdef))
      basedOn.append("switches_voice");

    obj["basedOn"] = basedOn;

    if (hasChargeWhileOn.contains(hwdef))
      obj["chargeWhileOn"] = QJsonValue(true);

    if (hasHats.contains(hwdef))
      obj["hats"] = QJsonValue(true);

    if (stickDeadZone.contains(hwdef))
      obj["stickDeadZone"] = QJsonValue(2);

    if (regbdrec[regbdheader.indexOf("eepromsize")].toInt() > 0)
      obj["eepromSize"] = regbdrec[regbdheader.indexOf("eepromsize")].toInt();;
    if (regbdrec[regbdheader.indexOf("flashsize")].toInt() > 0)
      obj["flashSize"] = regbdrec[regbdheader.indexOf("flashsize")].toInt();;

    QJsonObject txBattery;
    if (hasTxBatterySensor.contains(hwdef))
      txBattery["sensor"] = true;

    txBattery["vmin"] = regbdrec[regbdheader.indexOf("vmin")].toInt();
    txBattery["vmax"] = regbdrec[regbdheader.indexOf("vmax")].toInt();;
    txBattery["vwarn"] = regbdrec[regbdheader.indexOf("vwarn")].toInt();;
    obj["txBattery"] = txBattery;

    QJsonArray mods;

    QStringList strlintavail = regbdrec[regbdheader.indexOf("suppintmods")].split("|");

    if (strlintavail.count() > 1 || (strlintavail.count() == 1 && strlintavail.at(0).toInt() != 0)) {
      QJsonObject intmodobj;
      QJsonObject intmod;
      QJsonArray intavail;

      foreach (auto & s, strlintavail) {
        // enum to string and skip 0 none
        if (s.toInt() != 0) {
          QString mod = DataHelpers::getStringNameMappingTag(intModuleTypesLookupTable, s.toLatin1().data()).c_str();
          if (mod == "crsf" && strlHasIntModuleELRS.contains(regbdrec[regbdheader.indexOf("hwdef")]))
            mod = "elrs";
          intavail.append(mod);
        }
      }

      intmod["available"] = intavail;
      QString intdflt = DataHelpers::getStringNameMappingTag(intModuleTypesLookupTable,
                        regbdrec[regbdheader.indexOf("dfltintmod")].toLatin1().data()).c_str();
      if (intdflt == "crsf" && strlHasIntModuleELRS.contains(regbdrec[regbdheader.indexOf("hwdef")]))
        intdflt = "elrs";
      intmod["default"] = intdflt;
      intmodobj["internal"] = intmod;
      mods.append(intmodobj);
    }

    if (regbdrec[regbdheader.indexOf("extmodsize")] != "None") {
      QJsonObject extmodobj;
      QJsonObject extmod;
      QJsonArray extavail;

      extmod["size"] = regbdrec[regbdheader.indexOf("extmodsize")].toLower();

#define JSONAPPENDEXTMOD(mod) extavail.append(QJsonValue(DataHelpers::getStringNameMappingTag(intModuleTypesLookupTable, \
                        std::to_string(mod).c_str()).c_str()))

      // does not fit the standard external module scheme
      if (regbdrec[regbdheader.indexOf("hwdef")] == "c14") {
        JSONAPPENDEXTMOD(MODULE_TYPE_CROSSFIRE);
        JSONAPPENDEXTMOD(MODULE_TYPE_GHOST);

      } else if (regbdrec.at(regbdheader.indexOf("extmodsize")).toLower() == "small") {
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_LITE_PXX1);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_LITE_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_LITE_PRO_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_XJT_LITE_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_CROSSFIRE);
        JSONAPPENDEXTMOD(MODULE_TYPE_MULTIMODULE);
        JSONAPPENDEXTMOD(MODULE_TYPE_GHOST);
        JSONAPPENDEXTMOD(MODULE_TYPE_PPM);
        JSONAPPENDEXTMOD(MODULE_TYPE_SBUS);
        JSONAPPENDEXTMOD(MODULE_TYPE_LEMON_DSMP);
      } else if (regbdrec.at(regbdheader.indexOf("extmodsize")).toLower() == "standard") {
        JSONAPPENDEXTMOD(MODULE_TYPE_XJT_PXX1);
        JSONAPPENDEXTMOD(MODULE_TYPE_ISRM_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_PXX1);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_DSM2);
        JSONAPPENDEXTMOD(MODULE_TYPE_CROSSFIRE);
        JSONAPPENDEXTMOD(MODULE_TYPE_MULTIMODULE);
        JSONAPPENDEXTMOD(MODULE_TYPE_GHOST);
        JSONAPPENDEXTMOD(MODULE_TYPE_FLYSKY_AFHDS3);
        JSONAPPENDEXTMOD(MODULE_TYPE_LEMON_DSMP);
        JSONAPPENDEXTMOD(MODULE_TYPE_PPM);
        JSONAPPENDEXTMOD(MODULE_TYPE_SBUS);
      } else if (regbdrec.at(regbdheader.indexOf("extmodsize")).toLower() == "both") {
        JSONAPPENDEXTMOD(MODULE_TYPE_XJT_PXX1);
        JSONAPPENDEXTMOD(MODULE_TYPE_ISRM_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_PXX1);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_DSM2);
        JSONAPPENDEXTMOD(MODULE_TYPE_CROSSFIRE);
        JSONAPPENDEXTMOD(MODULE_TYPE_MULTIMODULE);
        JSONAPPENDEXTMOD(MODULE_TYPE_GHOST);
        JSONAPPENDEXTMOD(MODULE_TYPE_FLYSKY_AFHDS3);
        JSONAPPENDEXTMOD(MODULE_TYPE_LEMON_DSMP);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_LITE_PXX1);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_LITE_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_R9M_LITE_PRO_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_XJT_LITE_PXX2);
        JSONAPPENDEXTMOD(MODULE_TYPE_PPM);
        JSONAPPENDEXTMOD(MODULE_TYPE_SBUS);
      }

#undef JSONAPPENDEXTMOD

      extmod["available"] = extavail;

      extmodobj["external"] = extmod;
      mods.append(extmodobj);
    }

    if (mods.count() > 0)
      obj["modules"] = mods;

    do {
      capsrec = capsin.readLine().split(";");
    } while (!capsin.atEnd() && capsrec.at(capsheader.indexOf("id")) != regbdrec.at(regbdheader.indexOf("id")));

    do {
      for (const auto& regcap : regcapsarray ) {
        if (regcap.at(regcapsheader.indexOf("enum")) == capsrec.at(capsheader.indexOf("capability"))) {
          if (!regcap.at(regcapsheader.indexOf("jsonkey")).isEmpty() &&
              capsrec.at(capsheader.indexOf("value")) != regcap.at(regcapsheader.indexOf("default"))) {
            QStringList keys = regcap[regcapsheader.indexOf("jsonkey")].split("|");
            QJsonValue val;
            if (regcap.at(regcapsheader.indexOf("type")) == "bool")
              val = capsrec.at(capsheader.indexOf("value")) == "0" ? false : true;
            else if (regcap.at(regcapsheader.indexOf("type")) == "int")
              val = capsrec[capsheader.indexOf("value")].toInt();
            else
              val = capsrec[capsheader.indexOf("value")];

            if (keys.count() == 1)
              obj[keys.at(0)] = val;
            else {
              QJsonObject subobj;
              if (obj.contains(keys.at(0)))
                subobj = obj.value(keys.at(0)).toObject();
              subobj[keys.at(1)] = val;
              obj[keys.at(0)] = subobj;
            }
          }
        }
      }
      if (capsin.atEnd())
        break;
      capsrec = capsin.readLine().split(";");
    } while(capsrec[capsheader.indexOf("id")].toInt() == regbdrec[regbdheader.indexOf("id")].toInt());

    QJsonDocument doc(obj);

    QFile defn(QString("/src/edgetx/companion/src/boards/defs/%1.json").arg(regbdrec[regbdheader.indexOf("hwdef")]));

    if (defn.open(QIODevice::WriteOnly | QIODevice::Text)) {
      defn.write(doc.toJson(QJsonDocument::Indented));
      defn.close();
    } else {
      qWarning("Failed to open file for writing.");
    }
  }

  regbds.close();
  caps.close();
}
