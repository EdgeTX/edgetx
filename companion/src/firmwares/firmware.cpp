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

#include "firmware.h"
#include "firmwarefactories.h"
#include "../boards/boardfactories.h"
#include "appdata.h"
#include "helpers.h"

#include <memory>

Firmware::Firmware(const QString & id) :
  m_id(id),
  m_supported(false),
  m_loaded(false),
  m_valid(false),
  m_defn(FirmwareDefn()),
  m_board(nullptr)
{
  QJsonDocument *doc = new QJsonDocument();

  if (Json::load(doc, QString("%1/%2.json").arg(FWDEFNSDIR).arg(id))) {
    QJsonObject obj = doc->object();

    if (!Json::valueBool(obj, "hidden", false, false)) {
      m_supported = Json::valueBool(obj, "supported", true, false);
      m_defn.name = Json::valueStdString(obj, "name", "unknown", false);
      m_defn.boardId = Json::valueStdString(obj, "board", id.toStdString(), false);

      // board unknown will be returned if specified board not found
      m_board = Board::getBoard(m_defn.boardId.c_str(), false);

      if (m_supported && !m_board->isSupported()) {
        m_supported = false;
        qDebug().noquote() << "Warning: firmware"
                           << m_id << ":" << m_defn.name
                           << "unsupported as board"
                           << m_board->getId() << ":" << m_board->getName()
                           << "is unsupported";
      }
    } else {
      qDebug() << "Error: attempt to register hidden firmware id:" << id;
    }
  }

  delete doc;
}

// static
QList<QString> Firmware::m_languages = {
  "ar",
  "cn",
  "cz",
  "da",
  "de",
  "en",
  "es",
  "fi",
  "fr",
  "he",
  "it",
  "jp",
  "ko",
  "nl",
  "pl",
  "pt",
  "ru",
  "se",
  "sk",
  "tw",
  "ua"
};

/*  Only use for options that are firmware related or are after market hardware mods
    Additonal firmware and board definitions can be created for common mods though it does
    increase the list of available firmwares

    tooltip translation cannot be performed at runtime
    key:   name    (Do not translate)
    value: tooltip
*/

const Firmware::OptionTooltip Firmware::registeredOptions = {
  { "afhds2a",          QT_TRANSLATE_NOOP("Firmware", "Enable AFHDS2A support") },
  { "afhds3",           QT_TRANSLATE_NOOP("Firmware", "Enable AFHDS3 support") },
  { "bluetooth",        QT_TRANSLATE_NOOP("Firmware", "Support for bluetooth module") },
  { "danger",           QT_TRANSLATE_NOOP("Firmware", "Enable dangerous functions") },
  { "eu",               QT_TRANSLATE_NOOP("Firmware", "Removes D8 FrSky protocol support which is not legal for use in the EU on radios sold after Jan 1st, 2015") },
  { "faichoice",        QT_TRANSLATE_NOOP("Firmware", "Possibility to enable FAI MODE (no telemetry) at field") },
  { "faimode",          QT_TRANSLATE_NOOP("Firmware", "FAI MODE (no telemetry) always enabled") },
  { "flexr9m",          QT_TRANSLATE_NOOP("Firmware", "Enable non certified firmwares") },
  { "flyskygimbals",    QT_TRANSLATE_NOOP("Firmware", "Support hardware mod: FlySky Paladin EV Gimbals") },
  { "horussticks",      QT_TRANSLATE_NOOP("Firmware", "Horus gimbals installed (Hall sensors)") },
  { "internalaccess",   QT_TRANSLATE_NOOP("Firmware", "Support for ACCESS internal module replacement")},
  { "internalelrs",     QT_TRANSLATE_NOOP("Firmware", "Select if internal ELRS module is installed")},
  { "internalmulti",    QT_TRANSLATE_NOOP("Firmware", "Support for MULTI internal module")},
  { "lua",              QT_TRANSLATE_NOOP("Firmware", "Enable Lua custom scripts screen") },
  { "nogps",            QT_TRANSLATE_NOOP("Firmware", "Disable internal GPS support") },
  { "nogvars",          QT_TRANSLATE_NOOP("Firmware", "Disable Global variables") },
  { "noheli",           QT_TRANSLATE_NOOP("Firmware", "Disable HELI menu and cyclic mix support") },
  { "nooverridech",     QT_TRANSLATE_NOOP("Firmware", "No OverrideCH functions available") },
  { "noras",            QT_TRANSLATE_NOOP("Firmware", "Disable RAS (SWR)") },
  { "pcbdev",           QT_TRANSLATE_NOOP("Firmware", "Use ONLY with first DEV pcb version") },
  { "shutdownconfirm",  QT_TRANSLATE_NOOP("Firmware", "Confirmation before radio shutdown") },
  { "sqt5font",         QT_TRANSLATE_NOOP("Firmware", "Use alternative SQT5 font") }
};

void Firmware::dumpCapabilities()
{
  for (int i = 0; i < Capability::FirstText; i++) {
    qDebug() << i << getCapability((Capability)i);
  }

  for (int i = Capability::FirstText; i < Capability::Count; i++) {
    qDebug() << i << getCapabilityStr((Capability)i);
  }

  qDebug() << "Build options:" << m_defn.options;
}

QString Firmware::getOptionTooltip(const QString & opt)
{
  return registeredOptions.value(opt, tr("No tooltip available for this option"));
}

Board * Firmware::getBoard(bool forceLoad)
{
  if (forceLoad && !m_board->loadDefinition()) {
    qCritical() << "Firmware:" << m_id << "error attempting to load board:" << m_defn.boardId;
    m_supported = false;
    m_valid = false;
  }

  return m_board;
}

int Firmware::getCapability(Capability value) const
{
  switch (value) {
    case Capability::Aux2SerialAvailable:
      return m_board->getCapability(Capability::HasAux2SerialMode) &&
             !(getCapability(Capability::BluetoothEnabled) &&
             m_board->getCapability(Capability::BluetoothAuxPort) == 2);

    case Capability::AuxSerialAvailable:
      return m_board->getCapability(Capability::HasAuxSerialMode) &&
             !(getCapability(Capability::BluetoothEnabled) &&
             m_board->getCapability(Capability::BluetoothAuxPort) == 1);

    case Capability::BluetoothEnabled:
      return m_board->getCapability(Capability::BluetoothBuiltin) ||
             (m_board->getCapability(Capability::BluetoothOptional) &&
             m_options.contains("bluetooth"));

    case Capability::ChannelsName:
      return m_defn.outputs.name;

    case Capability::DangerousFunctions:
      return m_options.contains("danger");

    case Capability::ExtendedTrimsRange:
      return 512;

    case Capability::FlightModes:   // TODO refactor to OperatingModes
      return m_defn.flightModes.cnt;

    case Capability::FlightModesName:   // TODO refactor to OperatingModes
      return m_defn.flightModes.name;

    case Capability::GlobalFunctions:
      return m_defn.globalFuncs.cnt;

    case Capability::Gvars:
      return m_options.contains("nogvars") ? 0 : m_defn.globalVars.cnt;

    case Capability::GvarsName:
      return m_defn.globalVars.name;

    case Capability::HasExpoNames:
      return m_defn.expos.name;

    case Capability::HasFailsafe:
      return 32;

    case Capability::HasFlySkyGimbals:
      return m_options.contains("flyskygimbals") ||
             m_board->getCapability(Capability::HasFlySkyGimbals);

    case Capability::InternalGPSAvailable:
      // GPS is a serial mode, so it needs an AUX port that Bluetooth has not taken
      return m_board->getCapability(Capability::HasInternalGPS) &&
             !m_options.contains("nogps") &&
             (getCapability(Capability::AuxSerialAvailable) ||
              getCapability(Capability::Aux2SerialAvailable));

    case Capability::HasMixerNames:
      return m_defn.mixes.sizes.name;

    case Capability::HasModelImage:   // TODO refactor out
      return m_defn.modelImage.name;

    case Capability::HasModelLabels:
      return m_defn.labels;

    case Capability::HasLCDtoVideo:
      return m_defn.lcdToVideo;

    case Capability::HasModelsList:
      return m_defn.modelsList;

    case Capability::HasModuleR9MFlex:
      return m_options.contains("flexr9m");

    case Capability::HasPowerOnDelay:
      return m_defn.powerOnDelay;

    case Capability::HasVario:   // TODO refactor out
      return getCapability(Capability::Air);

    case Capability::HasVarioSink:   // TODO refactor out
      return getCapability(Capability::Air);

    case Capability::Heli:
      return !(m_options.contains("noheli") ||
             m_board->getCapability(Capability::Surface));

    case Capability::InputsLength:
      return m_defn.virtualInputs.name;

    case Capability::KeyShortcuts:
      return m_defn.keyShortcuts;

    case Capability::LogicalSwitches:
      return m_defn.logicalSwitches.cnt;

    case Capability::LuaInputsPerScript:
      return m_defn.mixes.scripts.inputs;

    case Capability::LuaOutputsPerScript:
      return m_defn.mixes.scripts.outputs;

    case Capability::LuaScripts:
      return m_options.contains("lua") ? m_defn.mixes.scripts.sizes.cnt : 0;

    // TODO remove as mavlink option not used but ui feature
    case Capability::MavlinkTelemetry:
      return m_options.contains("mavlink");

    case Capability::Mixes:
      return m_defn.mixes.sizes.cnt;

    case Capability::ModelImageKeepExtn:
      return QString(m_defn.modelImage.filters.c_str()).split("|").count() > 1;

    case Capability::ModelImageNameLen:
      return m_defn.modelImage.name;

    case Capability::ModelName:
      return m_defn.modelName;

    case Capability::Models:
      return m_defn.modelSlots;

    case Capability::NumCurves:
      return m_defn.curves.sizes.cnt;

    case Capability::NumCurvePoints:
      return m_defn.curves.totalPoints;

    case Capability::OffsetWeight:
      return 500;

    case Capability::Outputs:
      return m_defn.outputs.cnt;

    case Capability::PPMCenter:
      return 500;

    case Capability::PPMFrameLen:
      return 40;

    case Capability::QMFavourites:
      return m_defn.quickMenuFavs;

    case Capability::SafetyChannelCustomFunction:
      return m_options.contains("nooverridech") ? 0 : 1;

    case Capability::Sensors:
      return m_defn.sensors.cnt;

    case Capability::SlowRange:
      return 250;

    case Capability::SlowScale:
      return 10;

    case Capability::SpecialFunctions:
      return m_defn.specialFuncs.cnt;

    case Capability::TelemetryCustomScreens:
      if (getCapability(Capability::HasColorLcd)) return 0;
      return m_defn.teleCstmScrns.screens.cnt;

    case Capability::TelemetryCustomScreensBars:
      return m_defn.teleCstmScrns.bars;

    case Capability::TelemetryCustomScreensFieldsPerLine:
      return m_defn.teleCstmScrns.fieldsPerLine;

    case Capability::TelemetryCustomScreensLines:
      return m_defn.teleCstmScrns.lines;

    case Capability::Timers:
      return m_defn.timers.cnt;

    case Capability::TimersName:
      return m_defn.timers.name;

    case Capability::TopBarZones:
      return getCapability(Capability::HasColorLcd) ? RadioLayout::topBarZones() : 0;

    case Capability::TrainerInputs:
      return 16;

    case Capability::TrimsRange:
      return 128;

    case Capability::VirtualInputs:
      return m_defn.virtualInputs.cnt;

    case Capability::VoicesMaxLength:
      return 8;

    // drop thru to Board
    default:
      return m_board->getCapability(value);
  }
}

QString Firmware::getCapabilityStr(Capability value) const
{
  switch (value) {
    case Capability::BluetoothName:
      return m_defn.bluetoothName.c_str();

    case Capability::ModelImageFilters:
      return m_defn.modelImage.filters.c_str();

    // drop thru to Board
    default:
      return m_board->getCapabilityStr(value);
  }
}

Firmware * Firmware::getFirmware(const QString & id, bool forceLoad)
{
  //qDebug() << "id:" << id << "forceLoad:" << forceLoad;
  auto firmware = FirmwareFactories::getInstance().getFirmware(id, forceLoad);

  if (forceLoad)
    firmware->getBoard(forceLoad);

  return firmware;
}

const QString Firmware::getFullName() const
{
  return m_board->getCapabilityStr(Capability::Manufacturer) % " " % m_defn.name.c_str();
}

QList<Firmware *> Firmware::getRegisteredFirmwares(const bool onlySupported, const bool forceLoad)
{
  return FirmwareFactories::getInstance().getRegisteredFirmwares(onlySupported, forceLoad);
}

bool Firmware::isAvailable(const QString & id)
{
  return FirmwareFactories::getInstance().isAvailable(id);
}

bool Firmware::isOptionDuplicate(const OptionsGroup & grp, const QString & val)
{
  // qDebug() << val;

  for (const QString &itm : grp) {
    if (itm == val)
      return true;
  }

  return false;
}

bool Firmware::isOptionDuplicate(const OptionsList & options, const QString & val)
{
  return isOptionAvailable(options, val);
}

bool Firmware::isOptionAvailable(const QString & val)
{
  return isOptionAvailable(m_defn.options, val);
}

bool Firmware::isOptionAvailable(const OptionsList & options, const QString & val)
{
  // qDebug() << val;

  for (const OptionsGroup &itg : options) {
    for (const QString &itm : itg) {
      if (itm == val)
        return true;
    }
  }

  return false;
}

bool Firmware::loadDefinition()
{
  if (m_loaded) return true;

  /*
    always load default.json first (saves having to include default in basedOn tree)
    load firmware definitions tree
    each file can override previously set values or set new values
    though some overrides are rejected as not practical to apply
  */
  Stopwatch s1("Load Firmware");

  auto root = std::make_unique<TreeMap::Node>("root");

  if (loadDefinition(root.get(), QString("%1/%2.json").arg(FWDEFNSDIR).arg("default"))) {
    if (loadDefinition(root.get(), QString("%1/%2.json").arg(FWDEFNSDIR).arg(m_id))) {
      if (postLoad()) {
        // this check performed when firmware registered however
        // loading the firmware tree will override so redo
        if (!m_board->isSupported())
          m_supported = false;

        m_loaded = true;
        m_valid = true;

        s1.report(m_id);
        return true;
      }
    }
  }

  return false;
}

// Warning: this function is recursive
bool Firmware::loadDefinition(TreeMap::Node * parent, const QString & path)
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
        if (Json::isArray(o, "basedOn")) {
          QJsonArray a = o.value("basedOn").toArray();

          for (QJsonArray::const_iterator it = a.constBegin(); it != a.constEnd(); ++it) {
            if ((*it).isString()) {
              QString p = QString("%1/%2.json").arg(FWDEFNSDIR).arg((*it).toString());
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
  const QStringList skipKeys {"basedOn", "board", "comments", "hidden", "id",
                              "name", "supported"};

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    //JSON_KEY_VAL(it);
    // skip early to save processing time and avoid unknown key warning messages
    if (skipKeys.contains(it.key()))
      continue;

    else if (it.key() == "downloadId")
      m_defn.downloadId = Json::valueStdString(it);

    else if (it.key() == "simulator")
      m_defn.simulator = Json::valueStdString(it);

    else if (it.key() == "bluetoothName")
      m_defn.bluetoothName = Json::valueStdString(it, m_defn.bluetoothName);

    else if (it.key() == "buildOpts")
      loadBuildOptions(it);

    else if (it.key() == "categories")
      m_defn.categories = Json::valueBool(it, m_defn.categories);

    else if (it.key() == "curves")
      loadCurves(it);

    else if (it.key() == "customScreens")
      loadCustomScreens(it);

    else if (it.key() == "expos")
      Json::loadSizes(it, m_defn.expos, CPN_MAX_EXPOS, EXPODATA_NAME_LEN);

    else if (it.key() == "flightModes")
      Json::loadSizes(it, m_defn.flightModes, CPN_MAX_FLIGHT_MODES, FLIGHTMODE_NAME_LEN);

    else if (it.key() == "globalFuncs")
      Json::loadSizes(it, m_defn.globalFuncs, CPN_MAX_GLOBAL_FUNCTIONS, 0);

    else if (it.key() == "globalVars")
      Json::loadSizes(it, m_defn.globalVars, CPN_MAX_GVARS, GVAR_NAME_LEN);

    else if (it.key() == "virtualInputs")
      Json::loadSizes(it, m_defn.virtualInputs, CPN_MAX_INPUTS, INPUT_NAME_LEN);

    else if (it.key() == "lcdToVideo")
      m_defn.lcdToVideo = Json::valueBool(it, m_defn.lcdToVideo);

    else if (it.key() == "keyShortcuts")
      m_defn.keyShortcuts = Json::valueInt(it);

    // TODO is this the same as categories and/or is it depreciated in radios?
    else if (it.key() == "labels")
      m_defn.labels = Json::valueBool(it, m_defn.labels);

    else if (it.key() == "logicalSw")
      Json::loadSizes(it, m_defn.logicalSwitches, CPN_MAX_LOGICAL_SWITCHES, MIXDATA_NAME_LEN);

    // TODO is this still used - check what is generated by firmware
    else if (it.key() == "modelsList")
      m_defn.modelsList = Json::valueBool(it, m_defn.modelsList);

    else if (it.key() == "modelImage")
      loadModelImage(it);

    else if (it.key() == "modelName")
      m_defn.modelName = Json::valueInt(it);

    else if (it.key() == "modelSlots")
      m_defn.modelSlots = Json::valueInt(it);

    else if (it.key() == "mixes")
      loadMixes(it);

    else if (it.key() == "outputs")
      Json::loadSizes(it, m_defn.outputs, CPN_MAX_CHNOUT, LIMITDATA_NAME_LEN);

    else if (it.key() == "powerOnDelay")
      m_defn.powerOnDelay = Json::valueBool(it);

    else if (it.key() == "quickMenuFavs")
      m_defn.quickMenuFavs = Json::valueInt(it);

    else if (it.key() == "sensors")
      Json::loadSizes(it, m_defn.sensors, CPN_MAX_SENSORS, SENSOR_LABEL_LEN);

    else if (it.key() == "specialFuncs")
      Json::loadSizes(it, m_defn.specialFuncs, CPN_MAX_SPECIAL_FUNCTIONS, 0);

    else if (it.key() == "teleCstmScrns")
      loadTeleCstmScrns(it);

    else if (it.key() == "timers")
      Json::loadSizes(it, m_defn.timers, CPN_MAX_TIMERS, TIMER_NAME_LEN);

    else if (it.key() == "topBarZones")
      m_defn.topBarZones = Json::valueInt(it);

    else
      JSON_NO_RULE(it);
  }

  delete doc;
  return true;
}

void Firmware::loadBuildOptions(QJsonObject::const_iterator & it)
{
  JSON_ARR_INIT_R(it, arrOptions);

  for (QJsonArray::const_iterator itOptions = arrOptions.constBegin(); itOptions != arrOptions.constEnd(); ++itOptions) {
    //JSON_ITER_VAL(itOptions);
    OptionsGroup grp;

    if ((*itOptions).isArray()) {
      QJsonArray arrOptGrp = itOptions->toArray();

      for (QJsonArray::const_iterator itOptGrp = arrOptGrp.constBegin(); itOptGrp != arrOptGrp.constEnd(); ++itOptGrp) {
        if (!isOptionDuplicate(grp,(*itOptGrp).toString()))
          loadBuildOptionGroup(itOptGrp, grp);
        else
          qWarning() << "Warning: duplicate option:" << *itOptGrp;
      }
    } else
      loadBuildOptionGroup(itOptions, grp);

    if (grp.count())
      m_defn.options.append(grp);
  }
}

void Firmware::loadBuildOptionGroup(QJsonArray::const_iterator & it, OptionsGroup & grp)
{
  if ((*it).isString()) {
    QString opt((*it).toString());

    if (registeredOptions.contains((*it).toString())) {
      if (!isOptionDuplicate(m_defn.options, opt)) {
        grp.append(opt);
      } else {
        qWarning() << "Duplicate option ignored:" << opt;
      }
    } else {
      qWarning() << "Invalid option:" << opt;
    }
  } else
    qWarning() << "Option is not a string:" << (*it);
}

void Firmware::loadCurves(QJsonObject::const_iterator & oit)
{
  JSON_OBJ_INIT_R(oit, o);

  CurvesDefn & crv = m_defn.curves;

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    //JSON_KEY_VAL(it);
    if (it.key() == "comments")
      continue;

    else if (it.key() == "cnt")
      crv.sizes.cnt = Json::valueInt(it, crv.sizes.cnt, CPN_MAX_CURVES);

    else if (it.key() == "name")
      crv.sizes.name = Json::valueInt(it, crv.sizes.name, CURVEDATA_NAME_LEN);

    else if (it.key() == "points") {
      JSON_OBJ_INIT_C(it, po);

      for (QJsonObject::const_iterator pit = po.constBegin(); pit != po.constEnd(); ++pit) {
        //JSON_KEY_VAL(pit);
        if (pit.key() == "comments")
          continue;

        else if (pit.key() == "min")
          crv.minPoints = Json::valueInt(pit, crv.minPoints, 2);

        else if (pit.key() == "max")
          crv.maxPoints = Json::valueInt(pit, crv.maxPoints, CPN_MAX_CURVE_POINTS);

        else if (pit.key() == "total")
          crv.totalPoints = Json::valueInt(pit, crv.totalPoints, CPN_MAX_CURVE_POINTS_TOTAL);

        else
        JSON_NO_RULE(pit);
      }
    } else
      JSON_NO_RULE(it);
  }
}

// lua widgets
void Firmware::loadCustomScreens(QJsonObject::const_iterator & oit)
{
  JSON_OBJ_INIT_R(oit, o);

  CustomScreensDefn & cs = m_defn.customScreens;

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    //JSON_KEY_VAL(it);
    if (it.key() == "comments")
      continue;

    else if (it.key() == "cnt")
      cs.screens.cnt = Json::valueInt(it, cs.screens.cnt, MAX_CUSTOM_SCREENS);

    else if (it.key() == "layoutOptions")
      cs.layoutOptions = Json::valueInt(it, cs.layoutOptions, MAX_LAYOUT_OPTIONS);

    else if (it.key() == "layoutZones")
      cs.layoutZones = Json::valueInt(it, cs.layoutZones, MAX_LAYOUT_ZONES);

    else if (it.key() == "topBarOptions")
      cs.topBarOptions = Json::valueInt(it, cs.topBarOptions, MAX_TOPBAR_OPTIONS);

    else if (it.key() == "topBarZones")
      cs.topBarZones = Json::valueInt(it, cs.topBarZones, MAX_TOPBAR_ZONES);

    else if (it.key() == "themeOptions")
      cs.themeOptions = Json::valueInt(it, cs.themeOptions, MAX_THEME_OPTIONS);

    else if (it.key() == "widgetOptions")
      cs.widgetOptions = Json::valueInt(it, cs.widgetOptions, MAX_WIDGET_OPTIONS);

    else
      JSON_NO_RULE(it);
  }
}

void Firmware::loadMixes(QJsonObject::const_iterator & oit)
{
  JSON_OBJ_INIT_R(oit, objmixes);

  MixesDefn & mixes = m_defn.mixes;

  for (QJsonObject::const_iterator itmixes = objmixes.constBegin(); itmixes != objmixes.constEnd(); ++itmixes) {
    //JSON_KEY_VAL(itmixes);
    if (itmixes.key() == "comments")
      continue;

    else if (itmixes.key() == "cnt")
      mixes.sizes.cnt = Json::valueInt(itmixes, mixes.sizes.cnt, CPN_MAX_MIXERS);

    else if (itmixes.key() == "name")
      mixes.sizes.name = Json::valueInt(itmixes, mixes.sizes.name, MIXDATA_NAME_LEN);

    else if (itmixes.key() == "scripts") {
      JSON_OBJ_INIT_C(itmixes, objscripts);

      MixesScriptsDefn & scripts = mixes.scripts;

      for (QJsonObject::const_iterator itscripts = objscripts.constBegin(); itscripts != objscripts.constEnd(); ++itscripts) {
        //JSON_KEY_VAL(itscripts);
        if (itscripts.key() == "cnt")
          scripts.sizes.cnt = Json::valueInt(itscripts, scripts.sizes.cnt, CPN_MAX_SCRIPTS);

        else if (itscripts.key() == "name")
          scripts.sizes.name = Json::valueInt(itscripts, scripts.sizes.name, CPN_LEN_SCRIPT_NAME);

        else if (itscripts.key() == "inputs")
          scripts.inputs = Json::valueInt(itscripts, scripts.inputs, CPN_MAX_SCRIPT_INPUTS);

        else if (itscripts.key() == "outputs")
          scripts.outputs = Json::valueInt(itscripts, scripts.outputs, CPN_MAX_SCRIPT_OUTPUTS);

        else
          JSON_NO_RULE(itscripts);
      }
    }

    else
      JSON_NO_RULE(itmixes);
  }
}

void Firmware::loadModelImage(QJsonObject::const_iterator & oit)
{
  JSON_OBJ_INIT_R(oit, o);

  ModelImageDefn & mi = m_defn.modelImage;

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    //JSON_KEY_VAL(it);
    if (it.key() == "comments")
      continue;

    else if (it.key() == "filters")
      mi.filters = Json::valueStdString(it, mi.filters);

    else if (it.key() == "name")
      mi.name = Json::valueInt(it, mi.name, CPN_MAX_BITMAP_LEN);

    else
      JSON_NO_RULE(it);
  }
}

// non-widget based
void Firmware::loadTeleCstmScrns(QJsonObject::const_iterator & oit)
{
  JSON_OBJ_INIT_R(oit, o);

  TeleCstmScrnsDefn & tele = m_defn.teleCstmScrns;

  for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it) {
    //JSON_KEY_VAL(it);
    if (it.key() == "comments")
      continue;

    else if (it.key() == "cnt")
      tele.screens.cnt = Json::valueInt(it, tele.screens.cnt, CPN_TELE_CUST_SCRNS);

    else if (it.key() == "bars")
      tele.bars = Json::valueInt(it, tele.bars, CPN_TELE_CUST_SCRNS_BARS);

    else if (it.key() == "fieldsPerLine")
      tele.fieldsPerLine = Json::valueInt(it, tele.fieldsPerLine, CPN_TELE_CUST_SCRNS_PERLINE);

    else if (it.key() == "lines")
      tele.lines = Json::valueInt(it, tele.lines, CPN_TELE_CUST_SCRNS_LINES);

    else
      JSON_NO_RULE(it);
  }
}

// fix ups
bool Firmware::postLoad()
{
  // set values here to avoid maintaining business rules elsewhere
  if (m_defn.boardId.empty())
    m_defn.boardId = m_id.toStdString();

  if (m_defn.downloadId.empty())
    m_defn.downloadId = m_id.toStdString();

  if (m_defn.simulator.empty())
    m_defn.simulator = m_id.toStdString();

  if (m_defn.bluetoothName.empty())
    m_defn.bluetoothName = m_id.toStdString();

  return true;
}

bool Firmware::setCurrent(const QString & id)
{
  return setCurrent(FirmwareFactories::getInstance().getFirmware(id));
}

bool Firmware::setCurrent(Firmware * firmware)
{
  bool result = false;

  if (firmware->loadDefinition()) {
    result = true;
    m_current = firmware;
    m_current->getBoard(true);  // ensure board definition is loaded as it may only be a skeleton
    firmware->setOptions(g.currentProfile().fwOptions());
  } else
    firmware->setOptions("");


  // call after board definition loaded as Firmware::getCapabilities falls thru to Board::getCapabilities
  // m_current->dumpCapabilities();

  if (!result)
    qCritical() << "ERROR - Setting current firmware:"
                << (firmware ? firmware->getId() : "unknown");

  return result;
}

bool Firmware::setOptions(const QString & options)
{
  bool result = true;
  QStringList validOpts;

  if (!options.trimmed().isEmpty()) {
    const QStringList opts = options.split("-");

    for (const auto &opt : opts) {
      if (!isOptionAvailable(m_defn.options, opt)) {
        qWarning() << "Unsupported option:" << opt;
        result = false;
      } else {
        validOpts.append(opt);
      }
    }

  }

  m_options = validOpts;
  return result;
}

//
// TODO REMOVE BEFORE MERGING
//
void Firmware::buildJson()
{
  QFile regfws("/utils/edgetx/vscode/buildregfws.txt");
  if (!regfws.open(QIODevice::ReadOnly | QIODevice::Text))
    return;

  QTextStream regfwsin(&regfws);
  const QStringList regfwheader = regfwsin.readLine().split(";");
  QStringList regfwrec;

  QFile regcaps("/utils/edgetx/vscode/buildregfwcaps.txt");
  if (!regcaps.open(QIODevice::ReadOnly | QIODevice::Text))
    return;

  QTextStream regcapsin(&regcaps);
  const QStringList regcapsheader = regcapsin.readLine().split(";");
  //  read all reg caps into array to save re-reading every board
  QList<QStringList> regcapsarray;
  while (!regcapsin.atEnd()) {
    regcapsarray.append(regcapsin.readLine().split(";"));
  }
  regcaps.close();

  QFile caps("/utils/edgetx/vscode/buildfwcaps.txt");
  if (!caps.open(QIODevice::ReadOnly | QIODevice::Text))
    return;

  QTextStream capsin(&caps);
  const QStringList capsheader = capsin.readLine().split(";");
  QStringList capsrec;

  while (!regfwsin.atEnd()) {
    regfwrec = regfwsin.readLine().split(";");
    if (regfwrec.at(regfwheader.indexOf("hwdef")).isEmpty())
      continue;

    QJsonObject obj;
    obj["name"] = regfwrec[regfwheader.indexOf("shortname")];
    QJsonArray basedOn;
    basedOn.append(regfwrec[regfwheader.indexOf("lcd")]);
    if (regfwrec.at(regfwheader.indexOf("cpu")) == "h7")
      basedOn.append(QString("cpu%1").arg(regfwrec[regfwheader.indexOf("cpu")]));
    obj["basedOn"] = basedOn;

    // build options
    QJsonArray options;
    const QStringList optgrps = regfwrec[regfwheader.indexOf("buildopts")].split("|");
    for (const auto & optgrp : optgrps) {
      QStringList grpopts = optgrp.split("-");
      if (grpopts.count() > 1) {
        QJsonArray arr;
        for (const auto & o : grpopts) {
          arr.append(o);
        }
        options.append(arr);
      } else {
        options.append(grpopts[0]);
      }
    }

    obj["buildOpts"] = options;

    // capabilities
    do {
      capsrec = capsin.readLine().split(";");
    } while (!capsin.atEnd() && capsrec.at(capsheader.indexOf("id")) != regfwrec.at(regfwheader.indexOf("id")));

    do {
      for (const auto& regcap : regcapsarray ) {
        if (regcap.at(regcapsheader.indexOf("enum")) == capsrec.at(capsheader.indexOf("capability"))) {
          if (!regcap.at(regcapsheader.indexOf("jsonkey")).isEmpty() &&
              capsrec.at(capsheader.indexOf("value")) != regcap.at(regcapsheader.indexOf("default")) &&
              (regcap.at(regcapsheader.indexOf("lcd")).isEmpty() ||
               regcap.at(regcapsheader.indexOf("lcd")) == regfwrec.at(regfwheader.indexOf("lcd")))) {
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
    } while(capsrec.at(capsheader.indexOf("id")) == regfwrec.at(regfwheader.indexOf("id")));

    // remove as unnecessarily added via capabilities
    if (regfwrec.at(regfwheader.indexOf("modelimg")) == "0" && obj.contains("modelImage"))
      obj.remove("modelImage");

    QJsonDocument doc(obj);

    QFile defn(QString("/src/edgetx/companion/src/firmwares/defs/%1.json").arg(regfwrec[regfwheader.indexOf("hwdef")]));

    if (defn.open(QIODevice::WriteOnly | QIODevice::Text)) {
      defn.write(doc.toJson(QJsonDocument::Indented));
      defn.close();
    } else {
      qWarning("Failed to open file for writing.");
    }
  }

  regfws.close();
  caps.close();
}
