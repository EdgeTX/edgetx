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

// Checks what Companion derives for every registered radio against the radio
// firmware, so a board or firmware definition can not change it unnoticed.
//
// The expected values do not come from Companion's own definitions. They are
//   - read directly from radio/src/boards/hw_defs/<radio>.json,
//   - worked out from limits the firmware sets per screen type or CPU, or
//   - looked up in the short lists of exceptions below.
//
// A new radio needs no entry here unless it is one of the exceptions. When a
// value changes on purpose, change the rule and say where the radio sets it.
//
// Not covered, as there is nothing independent to compare with: internal module
// types and default, external module size and battery range. Of the trainer
// modes only those that do not depend on the module bay are covered.

#include "gtests.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <functional>
#include <map>

#include "boards/board.h"
#include "firmwares/generalsettings.h"
#include "firmwares/modeldata.h"
#include "firmwares/opentx/opentxinterface.h"

namespace {

typedef std::map<QString, QString> Values;

//
// Exceptions. Each comment names the firmware setting the list follows.
//

// IMU in the target's CMakeLists.txt. Only some hw_defs files have an "imu" entry.
const QStringList imuRadios = {
  "c14", "f16", "gx10", "gx15", "pa01", "st16", "t15", "t15h7", "t15pro", "t16", "t18", "t22",
  "tx15", "tx16s", "tx16smk3", "v15", "v16", "x10", "x10express", "x12s", "xlites"
};

// IMU_SC7U22, the only IMU that provides the acceleration source
const QStringList accelerationRadios = {"gx10", "gx15", "tx15", "tx16smk3", "v15", "v16"};

// MAX_FLEX_SWITCHES, 0 for all others
const QStringList flexSwitchRadios = {"f16", "mt12", "tx16s", "tx16smk3", "v16"};

// Voice recognition module, see radio/src/drivers/CI1302.cpp
const QStringList voiceSwitchRadios = {"v16"};

// No USB_SERIAL, which follows from ENABLE_SERIAL_PASSTHROUGH on the B&W radios
const QStringList noUsbSerialRadios = {
  "commando8", "t12", "t8", "tx12", "x7", "x7access", "x9d", "x9d+", "x9d+2019", "x9e",
  "x9lite", "x9lites", "xlite", "xlites"
};

// STICK_DEAD_ZONE. DEFAULT_STICK_DEADZONE is 2 for all of them.
const QStringList stickDeadZoneRadios = {
  "c14", "el18", "nb4p", "nv14", "pa01", "pl18", "pl18ev", "pl18u", "st16"
};

// BACKLIGHT_LEVEL_MIN in board.h, 1 for all other colour radios
const std::map<QString, int> backlightOffMin = {{"h17", 35}, {"x10", 46}, {"x12s", 5}};

// SPORT_UPDATE_PWR_GPIO in hal.h
const QStringList sportPowerRadios = {
  "x10", "x10express", "x7", "x7access", "x9d+2019", "x9lite", "x9lites", "xlite", "xlites"
};

// EXTERNAL_ANTENNA, or INTERNAL_EXTERNAL_ANT for the V12
const QStringList externalAntennaRadios = {"v12", "x10", "x10express", "x12s", "xlite", "xlites"};

// INTERNAL_EXTERNAL_ANT
const QStringList antennaSwitchRadios = {"v12"};

// Companion does not offer the trainer jack for these. Only the XLite lacks one in
// hw_defs, so this follows Companion's earlier behaviour, not the radio.
const QStringList noTrainerJackRadios = {"commando8", "xlite", "xlites"};

// JACK_DETECT_GPIO in hal.h
const QStringList switchableJackRadios = {"xlites"};

// KEYS_BACKLIGHT_GPIO
const QStringList keysBacklightRadios = {"t18"};

// Power switch instead of a power button, PWR_BUTTON
const QStringList powerSwitchRadios = {"x9d", "x9d+"};

// Second display next to the main one
const QStringList topLcdRadios = {"x9e"};

// VIDEO_SWITCH
const QStringList videoSwitchRadios = {"f16"};

// Haptic is not fitted as standard, so Companion leaves it out
const QStringList optionalHapticRadios = {"x9d"};

// The firmware file does not have the same name as the radio
const std::map<QString, QString> downloadIds = {{"x9d+", "x9dp"}, {"x9d+2019", "x9dp2019"}};

// Every list above, to find names that no longer exist
QStringList listedRadios()
{
  QStringList ids = imuRadios + accelerationRadios + flexSwitchRadios + voiceSwitchRadios +
                    noUsbSerialRadios + stickDeadZoneRadios + sportPowerRadios +
                    externalAntennaRadios + antennaSwitchRadios + noTrainerJackRadios +
                    switchableJackRadios + keysBacklightRadios + powerSwitchRadios +
                    topLcdRadios + videoSwitchRadios + optionalHapticRadios;
  for (const auto & item : backlightOffMin) ids << item.first;
  for (const auto & item : downloadIds) ids << item.first;
  ids.removeDuplicates();
  return ids;
}

QString yesNo(bool value)
{
  return value ? "yes" : "no";
}

QString listOrNone(const QStringList & list)
{
  return list.isEmpty() ? "none" : list.join(" ");
}

// MAX_TOPBAR_ZONES in radio/src/gui/colorlcd/mainview/datastructs_screen.h,
// with LAYOUT_SCALE from radio/src/gui/colorlcd/libui/etx_lv_theme.h
int topBarZones(int width, int height)
{
  const bool landscape = width > height;
  auto scale = [&](int value) {
    if (landscape && width == 320) return (value * 8 + 5) / 10;
    if (landscape && width == 800) return (value * 11 + 4) / 8;
    return value;
  };
  const int zone = scale(landscape && width >= 800 ? 74 : 70);
  return (width - scale(47) - 1 + zone / 2) / zone;
}

// TARGET_FLASH_SIZE
int flashSize(const QString & cpu)
{
  if (cpu == "STM32F407xG")
    return 1024 * 1024;
  if (cpu.startsWith("STM32F2") || cpu == "STM32F407xE")
    return 512 * 1024;
  return 2048 * 1024;
}

QStringList names(const QJsonArray & items)
{
  QStringList list;
  for (const auto & item : items)
    list << item.toObject().value("name").toString();
  return list;
}

Values expectedValues(const QString & id, const QJsonObject & hwdef)
{
  Values values;
  auto text = [&](const char * key, const QString & value) { values[key] = value; };
  auto number = [&](const char * key, int value) { text(key, QString::number(value)); };
  auto flag = [&](const char * key, bool value) { text(key, yesNo(value)); };

  const QJsonObject hardware = hwdef.value("hardware").toObject();
  const QJsonObject display = hwdef.value("display").toObject();
  const int width = display.value("lcd_w").toInt();
  const int height = display.value("lcd_h").toInt();
  const QString cpuType = hardware.value("cpu_type").toString();

  const bool x9 = (width == 212);     // 212x64
  const bool small = (width == 128);  // 128x64
  const bool color = !x9 && !small;
  const bool surface = hardware.value("surface").toBool();
  const bool powerButton = !powerSwitchRadios.contains(id);

  // the value for a colour, 212x64 or 128x64 screen
  auto byScreen = [&](int forColor, int forX9, int forSmall) {
    return color ? forColor : x9 ? forX9 : forSmall;
  };

  const auto download = downloadIds.find(id);
  text("DownloadId", download != downloadIds.end() ? download->second : id);

  // hardware
  flag("Surface", surface);
  text("Lcd", QString("%1x%2x%3").arg(width).arg(height).arg(display.value("lcd_depth").toInt()));
  number("FlashSize", flashSize(hardware.value("cpu").toString()));
  number("EepromSize", color ? 0 : 32 * 1024);
  number("Keys", hwdef.value("keys").toArray().size());
  flag("RotaryEncoder", !hwdef.value("rotenc").toObject().isEmpty());
  flag("PwrButtonPress", powerButton);
  flag("RTC", true);
  flag("Haptic", !hwdef.value("haptic").toObject().isEmpty() && !optionalHapticRadios.contains(id));
  flag("IMU", imuRadios.contains(id));
  flag("AudioMute", hardware.value("has_audio_mute").toBool());
  flag("BlingLeds", hwdef.value("leds").toObject().value("bling_led_strip_length").toInt() > 0);
  flag("AuxSerial", hardware.value("has_aux_serial").toBool());
  flag("Aux2Serial", hardware.value("has_aux2_serial").toBool());
  flag("VcpSerial", !noUsbSerialRadios.contains(id));
  flag("SportConnectorPower", sportPowerRadios.contains(id));
  flag("ExternalAntenna", externalAntennaRadios.contains(id));
  flag("AntennaSwitch", antennaSwitchRadios.contains(id));
  flag("SwitchableJack", switchableJackRadios.contains(id));

  // controls, as named in the radio and model files
  QStringList inputs = names(hwdef.value("adc_inputs").toObject().value("inputs").toArray());
  if (accelerationRadios.contains(id))
    inputs << "G_FORCE";
  if (imuRadios.contains(id))
    inputs << "TILT_X" << "TILT_Y";
  text("InputTags", listOrNone(inputs));
  text("InputSettingsKeys", listOrNone(inputs));

  // model files use the names of the stick functions, the settings the hardware names
  static const std::map<QString, QString> stickNames = {
    {"LH", "Rud"}, {"LV", "Ele"}, {"RV", "Thr"}, {"RH", "Ail"}
  };
  QStringList sources = inputs;
  for (QString & source : sources) {
    const auto it = stickNames.find(source);
    if (it != stickNames.end())
      source = it->second;
  }
  text("InputSourceNames", listOrNone(sources));

  const QJsonArray switchDefns = hwdef.value("switches").toArray();
  int functionSwitches = 0;
  for (const auto & item : switchDefns)
    functionSwitches += item.toObject().value("is_cfs").toBool() ? 1 : 0;
  number("FunctionSwitches", functionSwitches);

  QStringList switches = names(switchDefns);
  if (flexSwitchRadios.contains(id))
    switches << "FL1" << "FL2";
  if (voiceSwitchRadios.contains(id))
    switches << "VGR" << "VFL";
  number("FlexSwitches", flexSwitchRadios.contains(id) ? 2 : 0);
  text("SwitchSettingsKeys", listOrNone(switches));
  text("SwitchSourceNames", listOrNone(switches));
  text("TrimSourceNames", listOrNone(names(hwdef.value("trims").toArray())));

  // modules and trainer. Every radio has an internal module, although hw_defs
  // does not say so for the X9 radios.
  text("Modules", hardware.value("has_ext_module_support").toBool() ? "internal external" : "internal");
  text("TrainerModes", noTrainerJackRadios.contains(id) ? "off crsf" : "off master_jack slave_jack crsf");

  // radio settings
  if (color) {
    const auto it = backlightOffMin.find(id);
    number("BacklightOffMin", it != backlightOffMin.end() ? it->second : 1);
  } else {
    // LCD_CONTRAST_MIN and LCD_CONTRAST_MAX in board.h
    text("Contrast", x9 ? "0-45" : display.value("oled_screen").toBool() ? "2-254" : "10-30");
  }
  flag("BacklightColor", hwdef.value("backlight").toObject().value("has_backlight_color").toBool());
  flag("BacklightKeys", keysBacklightRadios.contains(id));
  flag("PowerOnDelay", !color && powerButton);
  flag("StickDeadZone", stickDeadZoneRadios.contains(id));
  number("StickDeadZoneDefault", stickDeadZoneRadios.contains(id) ? 2 : 0);
  number("KeyShortcuts", byScreen(6, 0, 0));         // MAX_KEY_SHORTCUTS
  number("QuickMenuFavourites", byScreen(12, 0, 0)); // MAX_QM_FAVORITES

  // model limits, MAX_* in radio/src/dataconstants.h
  number("ModelSlots", byScreen(0, 60, 60));         // no fixed number on colour radios
  flag("ModelLabels", color);
  number("FlightModes", 9);
  number("Timers", 3);
  number("VirtualInputs", 32);
  number("Mixes", 64);
  number("Outputs", 32);
  number("Curves", 32);
  number("CurvePoints", 512);
  number("LogicalSwitches", 64);
  number("SpecialFunctions", 64);
  number("GlobalFunctions", 64);
  number("GlobalVariables", cpuType == "STM32H7" || cpuType == "STM32H5" ? 15 : 9);
  number("TelemetrySensors", byScreen(cpuType == "STM32H7" ? 99 : 60, 60, 40));
  number("TelemetryScreens", byScreen(0, 4, 4));
  number("TopBarZones", color ? topBarZones(width, height) : 0);
  flag("TopLcdTimer", topLcdRadios.contains(id));
  flag("LcdToVideo", videoSwitchRadios.contains(id));
  flag("Heli", !surface);  // the NB4P firmware has it, but it is no use without ailerons

  // name lengths, LEN_* in radio/src/dataconstants.h
  number("ModelNameLength", byScreen(15, 12, 10));
  number("FlightModeNameLength", byScreen(10, 10, 6));
  number("TimerNameLength", byScreen(8, 8, 3));
  number("VirtualInputNameLength", byScreen(4, 4, 3));
  number("InputLineNameLength", 6);
  number("MixNameLength", 6);
  number("OutputNameLength", byScreen(6, 6, 4));
  number("GlobalVariableNameLength", 3);
  number("ModelImageNameLength", byScreen(14, 10, 0));
  if (!small)
    text("ModelImageFilters", color ? "*.bmp|*.jpg|*.png" : "*.bmp");

  return values;
}

QString join(int count, std::function<QString(int)> item)
{
  QStringList list;
  for (int i = 0; i < count; i++)
    list << item(i);
  return listOrNone(list);
}

// The modes that do not depend on what is in the module bay
QString trainerModes(Firmware * fw)
{
  static const std::map<int, QString> modes = {
    {TRAINER_MODE_OFF, "off"},
    {TRAINER_MODE_MASTER_JACK, "master_jack"},
    {TRAINER_MODE_SLAVE_JACK, "slave_jack"},
    {TRAINER_MODE_CRSF, "crsf"},
  };

  ModelData model;
  model.clear();
  GeneralSettings settings;
  settings.clear();

  QStringList list;
  for (const auto & mode : modes) {
    if (model.isTrainerModeAvailable(settings, fw, mode.first))
      list << mode.second;
  }
  return listOrNone(list);
}

// The modules the model setup tab shows, from the same limits it uses
QString usableModules(Firmware * fw)
{
  QStringList list;
  for (int i = fw->getCapability(NumFirstUsableModule); i < fw->getCapability(NumModules); i++)
    list << (i == 0 ? "internal" : "external");
  return listOrNone(list);
}

Values currentValues(Firmware * fw)
{
  Board * board = fw->getBoard();
  Values values;

  auto text = [&](const char * key, const QString & value) { values[key] = value; };
  auto number = [&](const char * key, int value) { text(key, QString::number(value)); };
  auto flag = [&](const char * key, int value) { text(key, yesNo(value)); };
  auto cap = [&](Capability value) { return fw->getCapability(value); };

  const bool color = cap(HasColorLcd);

  text("DownloadId", fw->getDownloadId());

  // hardware
  flag("Surface", cap(Surface));
  text("Lcd", QString("%1x%2x%3").arg(cap(LcdWidth)).arg(cap(LcdHeight)).arg(cap(LcdDepth)));
  number("FlashSize", cap(FlashSize));
  number("EepromSize", cap(EepromSize));
  number("Keys", cap(Keys));
  flag("RotaryEncoder", cap(RotaryEncoderNavigation));
  flag("PwrButtonPress", cap(PwrButtonPress));
  flag("RTC", cap(HasRTC));
  flag("Haptic", cap(HasHaptic));
  flag("IMU", cap(HasIMU));
  flag("AudioMute", cap(HasAudioMuteGPIO));
  flag("BlingLeds", cap(HasBlingLEDS));
  flag("AuxSerial", cap(AuxSerialAvailable));
  flag("Aux2Serial", cap(Aux2SerialAvailable));
  flag("VcpSerial", cap(HasVCPSerialMode));
  flag("SportConnectorPower", cap(HasSportConnector));
  flag("ExternalAntenna", cap(HasExternalAntenna));
  flag("AntennaSwitch", cap(HasHardwareAntennaSwitch));
  flag("SwitchableJack", cap(HasSwitchableJack));

  // controls, as named in the radio and model files
  const int inputs = board->getCapability(Inputs);
  const int switches = board->getCapability(Switches);
  const int trims = board->getCapability(NumTrims);
  text("InputTags", join(inputs, [&](int i) { return board->getInputTag(i); }));
  text("InputSettingsKeys", join(inputs, [&](int i) { return board->getInputYamlName(i, Board::YLT_CONFIG); }));
  text("InputSourceNames", join(inputs, [&](int i) { return board->getInputYamlName(i, Board::YLT_REF); }));
  text("SwitchSettingsKeys", join(switches, [&](int i) { return board->getSwitchYamlName(i, Board::YLT_CONFIG); }));
  text("SwitchSourceNames", join(switches, [&](int i) { return board->getSwitchYamlName(i, Board::YLT_REF); }));
  text("TrimSourceNames", join(trims, [&](int i) { return board->getTrimYamlName(i, Board::YLT_REF); }));
  number("FlexSwitches", cap(FlexSwitches));
  number("FunctionSwitches", cap(FunctionSwitches));

  // modules and trainer
  text("Modules", usableModules(fw));
  text("TrainerModes", trainerModes(fw));

  // radio settings
  if (color)
    number("BacklightOffMin", cap(BacklightLevelMin));
  else
    text("Contrast", QString("%1-%2").arg(cap(MinContrast)).arg(cap(MaxContrast)));
  flag("BacklightColor", cap(HasBacklightColor));
  flag("BacklightKeys", cap(HasBacklightKeys));
  // the delay is only offered for radios with a power button
  flag("PowerOnDelay", cap(PwrButtonPress) && cap(HasPowerOnDelay));
  flag("StickDeadZone", cap(HasStickDeadZone));
  GeneralSettings settings;
  settings.init();
  number("StickDeadZoneDefault", settings.stickDeadZone);
  number("KeyShortcuts", cap(KeyShortcuts));
  number("QuickMenuFavourites", cap(QMFavourites));

  // model limits
  number("ModelSlots", cap(Models));
  flag("ModelLabels", cap(HasModelLabels));
  number("FlightModes", cap(FlightModes));
  number("Timers", cap(Timers));
  number("VirtualInputs", cap(VirtualInputs));
  number("Mixes", cap(Mixes));
  number("Outputs", cap(Outputs));
  number("Curves", cap(NumCurves));
  number("CurvePoints", cap(NumCurvePoints));
  number("LogicalSwitches", cap(LogicalSwitches));
  number("SpecialFunctions", cap(SpecialFunctions));
  number("GlobalFunctions", cap(GlobalFunctions));
  number("GlobalVariables", cap(Gvars));
  number("TelemetrySensors", cap(Sensors));
  number("TelemetryScreens", cap(TelemetryCustomScreens));
  number("TopBarZones", cap(TopBarZones));
  flag("TopLcdTimer", cap(HasTopLcd));
  flag("LcdToVideo", cap(HasLCDtoVideo));
  flag("Heli", cap(Heli));

  // name lengths
  number("ModelNameLength", cap(ModelName));
  number("FlightModeNameLength", cap(FlightModesName));
  number("TimerNameLength", cap(TimersName));
  number("VirtualInputNameLength", cap(InputsLength));
  number("InputLineNameLength", cap(HasExpoNames));
  number("MixNameLength", cap(HasMixerNames));
  number("OutputNameLength", cap(ChannelsName));
  number("GlobalVariableNameLength", cap(GvarsName));
  number("ModelImageNameLength", cap(ModelImageNameLen));
  if (cap(HasModelImage))
    text("ModelImageFilters", fw->getCapabilityStr(ModelImageFilters));

  return values;
}

// For lists only name the items that differ, so that radios with the same
// mistake are reported together
QString describeMismatch(const QString & key, const QString & expected, const QString & actual)
{
  const QStringList want = expected.split(" ");
  const QStringList got = actual.split(" ");

  if (want.size() > 1 || got.size() > 1) {
    QStringList missing, unexpected;
    for (const QString & item : want)
      if (!got.contains(item)) missing << item;
    for (const QString & item : got)
      if (!want.contains(item)) unexpected << item;

    if (!missing.isEmpty() || !unexpected.isEmpty())
      return QString("%1\n  missing:    %2\n  unexpected: %3")
          .arg(key, missing.isEmpty() ? "-" : missing.join(" "),
               unexpected.isEmpty() ? "-" : unexpected.join(" "));
  }

  return QString("%1\n  expected:   %2\n  actual:     %3").arg(key, expected, actual);
}

class RadioRules : public ::testing::Test
{
 protected:
  void SetUp() override { previous = getCurrentFirmware(); }
  void TearDown() override { if (previous) Firmware::setCurrent(previous); }

  Firmware * previous = nullptr;
};

}  // namespace

TEST_F(RadioRules, CapabilitiesMatchTheRadioFirmware)
{
  const QString absent = "(absent)";

  // the same mistake often affects many radios, so report each one only once
  std::map<QString, QStringList> mismatches;

  const QList<Firmware *> firmwares = Firmware::getRegisteredFirmwares(false, true);
  ASSERT_FALSE(firmwares.isEmpty());

  for (Firmware * fw : firmwares) {
    const QString id = fw->getId();

    // read directly, as Companion's board object is what is being tested
    QFile file(QString("%1/%2.json").arg(HWDEFNSDIR).arg(id));
    if (!file.open(QIODevice::ReadOnly)) {
      ADD_FAILURE() << id.toStdString() << " has no hardware definition";
      continue;
    }
    const QJsonObject hwdef = QJsonDocument::fromJson(file.readAll()).object();
    if (hwdef.isEmpty()) {
      ADD_FAILURE() << id.toStdString() << " has an invalid hardware definition";
      continue;
    }

    ASSERT_TRUE(Firmware::setCurrent(fw)) << id.toStdString();
    fw->setOptions("");

    Values expected = expectedValues(id, hwdef);

    for (const auto & value : currentValues(fw)) {
      const auto it = expected.find(value.first);
      const QString want = (it != expected.end() ? it->second : absent);
      if (want != value.second)
        mismatches[describeMismatch(value.first, want, value.second)] << id;
      if (it != expected.end())
        expected.erase(it);
    }

    for (const auto & left : expected)
      mismatches[describeMismatch(left.first, left.second, absent)] << id;
  }

  QString report;
  for (auto & mismatch : mismatches) {
    mismatch.second.sort();
    report += mismatch.first + "\n  radios:     " + mismatch.second.join(" ") + "\n";
  }
  EXPECT_TRUE(mismatches.empty()) << mismatches.size() << " differences from the radio firmware\n"
                                  << report.toStdString();
}

// A renamed or removed radio must not stay behind in the lists of exceptions
TEST_F(RadioRules, ListedRadiosExist)
{
  QStringList ids;
  for (Firmware * fw : Firmware::getRegisteredFirmwares(false))
    ids << fw->getId();

  for (const QString & id : listedRadios())
    EXPECT_TRUE(ids.contains(id)) << id.toStdString();
}
