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

#pragma once

#include "../shared/capabilities.h"
#include "../shared/treemap.h"
#include "constants.h"
#include "../helpers/helpers_json.h"

#include <QtCore>

#include <memory>

constexpr char FWDEFNSDIR[] { ":/fwdefs" };

class Board;

class Firmware
{
  Q_DECLARE_TR_FUNCTIONS(Firmware)

  public:

    typedef QMap<QString, QString> OptionTooltip;
    typedef QList<QString> OptionsGroup;
    typedef QList<OptionsGroup> OptionsList;

    struct CurvesDefn {
      Json::sizes_t sizes       {CPN_MAX_CURVES, CURVEDATA_NAME_LEN};
      int           minPoints   {2};
      int           maxPoints   {CPN_MAX_CURVE_POINTS};
      int           totalPoints {CPN_MAX_CURVE_POINTS_TOTAL};   // Note: less than CPN_MAX_CURVES x CPN_MAX_POINTS

      CurvesDefn() = default;
    };

    struct CustomScreensDefn {
      Json::sizes_t screens {MAX_CUSTOM_SCREENS, 0};
      int layoutOptions     {MAX_LAYOUT_OPTIONS};
      int layoutZones       {MAX_LAYOUT_ZONES};
      int topBarOptions     {MAX_TOPBAR_OPTIONS};
      int topBarZones       {MAX_TOPBAR_ZONES};
      int themeOptions      {MAX_THEME_OPTIONS};
      int widgetOptions     {MAX_WIDGET_OPTIONS};

      CustomScreensDefn() = default;
    };

    struct MixesScriptsDefn {
      Json::sizes_t sizes   {CPN_MAX_SCRIPTS, CPN_LEN_SCRIPT_NAME};
      int           inputs  {CPN_MAX_SCRIPT_INPUTS};
      int           outputs {CPN_MAX_SCRIPT_OUTPUTS};

      MixesScriptsDefn() = default;
    };

    struct MixesDefn {
      Json::sizes_t    sizes    {CPN_MAX_MIXERS, MIXDATA_NAME_LEN};
      MixesScriptsDefn scripts;

      MixesDefn() = default;
    };

    struct ModelImageDefn {
      int         name     {0};
      std::string filters  {""};

      ModelImageDefn() = default;
    };

    struct TeleCstmScrnsDefn {
      Json::sizes_t screens       {CPN_TELE_CUST_SCRNS, 0};
      int           bars          {CPN_TELE_CUST_SCRNS_BARS};
      int           fieldsPerLine {CPN_TELE_CUST_SCRNS_PERLINE};
      int           lines         {CPN_TELE_CUST_SCRNS_LINES};

      TeleCstmScrnsDefn() = default;
    };

    struct FirmwareDefn {
      std::string       name              {""};
      std::string       boardId           {""};                 // default id
      std::string       downloadId        {""};                 // default id
      std::string       simulator         {""};                 // default id

      bool              categories        {false};               // same as labels?
      bool              labels            {false};               // same as categories?
      bool              modelsList        {false};               // depreciated?? - read yaml but not write check

      std::string       bluetoothName     {""};
      CurvesDefn        curves;
      CustomScreensDefn customScreens;
      Json::sizes_t     expos             {CPN_MAX_EXPOS, EXPODATA_NAME_LEN};
      Json::sizes_t     flightModes       {CPN_MAX_FLIGHT_MODES, FLIGHTMODE_NAME_LEN}; // rename to operatingModes
      Json::sizes_t     globalFuncs       {CPN_MAX_SPECIAL_FUNCTIONS, 0};
      Json::sizes_t     globalVars        {CPN_MAX_GVARS, GVAR_NAME_LEN};
      bool              lcdToVideo        {false};
      Json::sizes_t     logicalSwitches   {CPN_MAX_LOGICAL_SWITCHES, 0};
      int               keyShortcuts      {MAX_KEYSHORTCUTS};                        // B&W 0
      MixesDefn         mixes;
      ModelImageDefn    modelImage;
      int               modelName         {MODEL_NAME_LEN};                          // 15, 12 or 10
      int               modelSlots        {CPN_MAX_MODELS};                          // B&W 60 or colour 0
      OptionsList       options;
      Json::sizes_t     outputs           {CPN_MAX_CHNOUT, LIMITDATA_NAME_LEN};
      bool              powerOnDelay      {false};
      int               quickMenuFavs     {MAX_QMFAVOURITES};                        // B&W 0
      Json::sizes_t     sensors           {CPN_MAX_SENSORS, SENSOR_LABEL_LEN};       // 40, 60 or 99
      Json::sizes_t     specialFuncs      {CPN_MAX_SPECIAL_FUNCTIONS, 0};
      TeleCstmScrnsDefn teleCstmScrns;
      Json::sizes_t     timers            {CPN_MAX_TIMERS, TIMER_NAME_LEN};
      int               topBarZones       {MAX_TOPBAR_ZONES};
      Json::sizes_t     virtualInputs     {CPN_MAX_INPUTS, INPUT_NAME_LEN};

      FirmwareDefn() = default;
    };

    explicit Firmware(const QString & id);
    virtual ~ Firmware() {}

    Board * getBoard(bool forceLoad = true);
    int getCapability(Capability value) const;
    QString getCapabilityStr(Capability value) const;
    const QString getDownloadId() const { return m_defn.downloadId.c_str(); }
    const QString getId() const { return m_id; }
    const QString getFullName() const;
    const QString getName() const { return m_defn.name.c_str(); }
    const QString getSimulatorId() const { return m_defn.simulator.c_str(); }

    // firmware build and customise hardware options
    bool isOptionAvailable(const QString & option);
    const OptionsList optionGroups() const { return m_defn.options; }
    bool setOptions(const QString & options);

    // parse the contents of the loaded json
    bool loadDefinition();
    bool loadDefinition(TreeMap::Node * parent, const QString & path);

    bool isLoaded() { return m_loaded; }
    bool isValid() { return m_valid; }
    bool isSupported() { return m_supported; }

    FirmwareDefn getDefinition() { return m_defn; }

    static Firmware * getFirmware(const QString & id, bool forceLoad = true);
    static bool isAvailable(const QString & id);

    static QList<Firmware *> getRegisteredFirmwares(const bool onlySupported = true, const bool forceLoad = false);

    static Firmware * getCurrent() { return m_current; }
    static bool setCurrent(Firmware * firmware);
    static bool setCurrent(const QString & id);

    static Firmware * getFallback() { return m_fallback; }
    static void setFallback(Firmware * firmware) { m_fallback = firmware; }

    static QList<QString> getLanguageList() { return m_languages; }

    static QString getOptionTooltip(const QString & opt);

    // TODO REMOVE BEFORE MERGING
    static void buildJson();
    // END TODO

  private:
    QString m_id;
    bool m_supported;       // false - hide from list of available firmwares but available for conversion
    bool m_loaded;
    bool m_valid;
    FirmwareDefn m_defn;
    Board *m_board;         // pointer to BoardFactories Board
    QStringList m_options;  // selection from m_defn.options mirrors profile fwOptions

    void dumpCapabilities();
    bool isOptionDuplicate(const OptionsGroup & grp, const QString & val);
    bool isOptionDuplicate(const OptionsList & options, const QString & val);
    bool isOptionAvailable(const OptionsList & options, const QString & val);
    void loadBuildOptions(QJsonObject::const_iterator & it);
    void loadBuildOptionGroup(QJsonArray::const_iterator & it, OptionsGroup & grp);
    void loadCurves(QJsonObject::const_iterator & it);
    void loadCustomScreens(QJsonObject::const_iterator & it);
    void loadMixes(QJsonObject::const_iterator & it);
    void loadModelImage(QJsonObject::const_iterator & it);
    void loadTeleCstmScrns(QJsonObject::const_iterator & it);
    bool postLoad();

    inline static Firmware * m_current = nullptr;
    inline static Firmware * m_fallback = nullptr;

    static QList<QString> m_languages;
    static const OptionTooltip registeredOptions;
  };

inline Firmware* getCurrentFirmware() { return Firmware::getCurrent(); }
inline Board* getCurrentBoard() { return Firmware::getCurrent()->getBoard(); }
