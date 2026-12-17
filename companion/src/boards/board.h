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
#include "datahelpers.h"
#include "../helpers/helpers_json.h"

#include <QtCore>
#include <QObject>
#include <QString>

#include <string>
#include <vector>

class AbstractStaticItemModel;
class SemanticVersion;
class GeneralSettings;

constexpr char BOARD_ID_UNKNOWN[]  {"unknown"};

// definition json files are compiled resources
constexpr char BDDEFNSDIR[] {":/bddefs"};
constexpr char HWDEFNSDIR[] {":/hwdefs"};

// identiying names of static abstract item models
constexpr char AIM_BOARD_POT_TYPE[]      {"board.pottype"};
constexpr char AIM_BOARD_SLIDER_TYPE[]   {"board.slidertype"};
constexpr char AIM_BOARD_SWITCH_TYPE[]   {"board.switchtype"};
constexpr char AIM_BOARD_MODULE_SIZE[]   {"board.extmodulesize"};
constexpr char AIM_BOARD_FLEX_TYPE[]     {"board.flextype"};

class Board
{
  Q_DECLARE_TR_FUNCTIONS(Board)

  public:

    inline static QString BOARD_UNKNOWN { "unknown" } ;

    enum PotType
    {
      POT_NONE,
      POT_WITH_DETENT,
      POT_MULTIPOS_SWITCH,
      POT_WITHOUT_DETENT,
      POT_SLIDER_WITH_DETENT,
      POT_TYPE_COUNT
    };

    enum SliderType
    {
      SLIDER_NONE,
      SLIDER_WITH_DETENT,
      SLIDER_TYPE_COUNT
    };

    enum SwitchType
    {
      SWITCH_NOT_AVAILABLE,
      SWITCH_TOGGLE,
      SWITCH_2POS,
      SWITCH_3POS,
      SWITCH_GLOBAL,
      SWITCH_FUNC,
      SWITCH_ADC,
      SWITCH_TYPE_COUNT
    };

    enum SwitchGroup
    {
      SWITCH_GROUP_NONE,
      SWITCH_GROUP_VOICE,
      SWITCH_GROUP_COUNT
    };

    enum StickAxes {
      STICK_AXIS_LH = 0,
      STICK_AXIS_LV,
      STICK_AXIS_RV,
      STICK_AXIS_RH,
      STICK_AXIS_COUNT
    };

    enum TrimAxes {
      TRIM_AXIS_LH = 0,
      TRIM_AXIS_LV,
      TRIM_AXIS_RV,
      TRIM_AXIS_RH,
      TRIM_AXIS_T5,
      TRIM_AXIS_T6,
      TRIM_AXIS_T7,
      TRIM_AXIS_T8,
      TRIM_AXIS_COUNT
    };

    enum TrimSwitches
    {
      TRIM_SW_LH_DEC,
      TRIM_SW_LH_INC,
      TRIM_SW_LV_DEC,
      TRIM_SW_LV_INC,
      TRIM_SW_RV_DEC,
      TRIM_SW_RV_INC,
      TRIM_SW_RH_DEC,
      TRIM_SW_RH_INC,
      TRIM_SW_T5_DEC,
      TRIM_SW_T5_INC,
      TRIM_SW_T6_DEC,
      TRIM_SW_T6_INC,
      TRIM_SW_T7_DEC,
      TRIM_SW_T7_INC,
      TRIM_SW_T8_DEC,
      TRIM_SW_T8_INC,
      TRIM_SW_COUNT
    };

    enum StickAxesSurface {
      STICK_AXIS_SURFACE_RH = 0, // Steering
      STICK_AXIS_SURFACE_LV,     // Throttle
      STICK_AXIS_SURFACE_COUNT
    };

    enum TrimAxesSurface {
      TRIM_AXIS_SURFACE_RH = 0,
      TRIM_AXIS_SURFACE_LH, // Throttle axis vertical but its trim horizontal in lcd
      TRIM_AXIS_SURFACE_T3,
      TRIM_AXIS_SURFACE_T4,
      TRIM_AXIS_SURFACE_T5,
      TRIM_AXIS_SURFACE_T6,
      TRIM_AXIS_SURFACE_T7,
      TRIM_AXIS_SURFACE_T8,
      TRIM_AXIS_SURFACE_COUNT
    };

    enum TrimSwitchesSurface
    {
      TRIM_SW_SURFACE_RH_DEC,
      TRIM_SW_SURFACE_RH_INC,
      TRIM_SW_SURFACE_LH_DEC, // Throttle axis vertical but its trim horizontal in lcd
      TRIM_SW_SURFACE_LH_INC, // Throttle axis vertical but its trim horizontal in lcd
      TRIM_SW_SURFACE_T3_DEC,
      TRIM_SW_SURFACE_T3_INC,
      TRIM_SW_SURFACE_T4_DEC,
      TRIM_SW_SURFACE_T4_INC,
      TRIM_SW_SURFACE_T5_DEC,
      TRIM_SW_SURFACE_T5_INC,
      TRIM_SW_SURFACE_T6_DEC,
      TRIM_SW_SURFACE_T6_INC,
      TRIM_SW_SURFACE_T7_DEC,
      TRIM_SW_SURFACE_T7_INC,
      TRIM_SW_SURFACE_T8_DEC,
      TRIM_SW_SURFACE_T8_INC,
      TRIM_SW_SURFACE_COUNT
    };

      struct SwitchPosition {
      SwitchPosition(unsigned int index, unsigned int position):
        index(index),
        position(position)
        {
        }
        unsigned int index;
        unsigned int position;
    };

    enum SwitchTypeMasks {
      SwitchTypeFlagNone    = 1 << 1,
      SwitchTypeFlag2Pos    = 1 << 2,
      SwitchTypeFlag3Pos    = 1 << 3,
      SwitchTypeContextNone = SwitchTypeFlagNone,
      SwitchTypeContext2Pos = SwitchTypeContextNone | SwitchTypeFlag2Pos,
      SwitchTypeContext3Pos = SwitchTypeContext2Pos | SwitchTypeFlag3Pos
    };

    enum ExternalModuleSizes {
      EXTMODSIZE_NONE,
      EXTMODSIZE_STD,
      EXTMODSIZE_SMALL,
      EXTMODSIZE_BOTH,
      EXTMODSIZE_COUNT
    };

    enum AnalogInputType
    {
      AIT_NONE,
      AIT_STICK,
      AIT_FLEX,
      AIT_VBAT,
      AIT_RTC_BAT,
      AIT_LUX,
      AIT_SWITCH,
    };

    enum FlexType {
      FLEX_NONE = 0,
      FLEX_POT,
      FLEX_POT_CENTER,
      FLEX_SLIDER,
      FLEX_MULTIPOS,
      FLEX_AXIS_X,
      FLEX_AXIS_Y,
      FLEX_SWITCH,
      FLEX_G_FORCE,        // Companion only
      FLEX_TYPE_COUNT
    };

    enum FlexTypeMasks {
      FlexTypeFlagNotSwitch   = 1 << 1,
      FlexTypeFlagSwitch      = 1 << 2,
      FlexTypeContextNoSwitch = FlexTypeFlagNotSwitch,
      FlexTypeContextSwitch   = FlexTypeContextNoSwitch | FlexTypeFlagSwitch
    };

    enum LookupValueType {
      LVT_TAG = 0,
      LVT_NAME
    };

    enum TrainerModuleType {
      TR_MOD_TYPE_NONE,
      TR_MOD_TYPE_CPPM,
      TR_MOD_TYPE_SBUS
    };

    struct InputInfo {
      AnalogInputType type  {AIT_NONE};
      std::string tag       {""};
      std::string name      {""};
      std::string label     {""};
      std::string shortName {""};
      FlexType flexType     {FLEX_NONE};
      bool inverted         {false};

      InputInfo() = default;
    };

    struct SwitchInfo {
      SwitchType type   {SWITCH_NOT_AVAILABLE};
      std::string tag   {""};
      std::string name  {""};
      SwitchType dflt   {SWITCH_NOT_AVAILABLE};
      bool inverted     {false};

      SwitchInfo() = default;
    };

    struct KeyInfo {
      std::string key   {""};
      std::string name  {""};
      std::string label {""};

      KeyInfo() = default;
    };

    struct TrimInfo {
      std::string name  {""};

      TrimInfo() = default;
    };

    enum YamlLookupType {
      YLT_CONFIG,
      YLT_REF
    };

    struct BacklightDefn {
      int  delay         {0};
      bool keys          {false};
      int  min           {0};
      int  mode          {3};   // BACKLIGHT_MODE_KEYSCTRL
      int  offBrightness {0};
      int  onBrightness  {0};

      BacklightDefn() = default;
    };

    struct BatteryDefn {
      bool sensor {false};
      int  vmin   {60};
      int  vmax   {80};
      int  vwarn  {65};

      BatteryDefn() = default;
    };

    struct CustomSwitchesDefn {
      int rgb_led {0};
      int groups  {0};

      CustomSwitchesDefn() = default;
    };

    struct DisplayDefn {
      int w               {0};
      int h               {0};
      int phys_w          {0};
      int phys_h          {0};
      int depth           {0};
      int color           {0};
      int oled            {0};
      int backlight_color {0};

      DisplayDefn() = default;
    };

    struct IdentityDefn {
      std::string manufacturer      {""};
      std::string model             {""};
      std::string usb_manufacturer  {""};
      std::string usb_product       {""};

      IdentityDefn() = default;
    };

    struct InputDefn {
      AnalogInputType type      {AIT_NONE};
      std::string tag           {""};
      std::string name          {""};
      std::string shortName     {""};
      FlexType flexType         {FLEX_NONE};
      bool inverted             {false};
      LookupValueType cfgYaml   {LVT_TAG};
      LookupValueType refYaml   {LVT_TAG};

      InputDefn() = default;
    };

    typedef std::vector<InputDefn> InputsTable;

    struct KeyDefn {
      std::string tag           {""};
      std::string name          {""};
      std::string key           {""};
      std::string label         {""};
      LookupValueType cfgYaml   {LVT_TAG};
      LookupValueType refYaml   {LVT_NAME};

      KeyDefn() = default;
    };

    typedef std::vector<KeyDefn> KeysTable;

    struct ModulesDefn {
      std::vector<std::string> available;
      std::string dflt                    {""};
      int size                            {EXTMODSIZE_NONE};  // TODO remove in Modules refactor

      ModulesDefn() = default;
    };

    struct StkDeadZnDefn {
      bool enabled        {false};
      Json::range_t range {0, 128, 2};

      StkDeadZnDefn() = default;
    };

    struct SwitchDisplay {
      unsigned int x {0};
      unsigned int y {0};
    };

    struct SwitchDefn {
      std::string     tag             {""};
      SwitchType      type            {SWITCH_NOT_AVAILABLE};
      std::string     name            {""};
      int             flags           {0};
      bool            inverted        {false};
      SwitchType      dflt            {SWITCH_NOT_AVAILABLE};
      SwitchDisplay   display;
      bool            isCustomSwitch  {false};
      int             customSwitchIdx {-1};
      LookupValueType cfgYaml         {LVT_TAG};
      LookupValueType refYaml         {LVT_NAME};
      bool            physical        {true};                 // Companion only not in hwdefs - false = virtual, computed
      SwitchGroup     grp             {SWITCH_GROUP_NONE};    // Companion only not in hwdefs,

      SwitchDefn() = default;
    };

    typedef std::vector<SwitchDefn> SwitchesTable;

    struct TrimDefn {
      std::string tag          {""};
      std::string name         {""};
      LookupValueType cfgYaml  {LVT_TAG};
      LookupValueType refYaml  {LVT_NAME};

      TrimDefn() = default;
    };

    typedef std::vector<TrimDefn> TrimsTable;

    struct HardwareDefn {
      int           bluetooth_aux_port      {0};
      bool          bluetooth_builtin       {false};
      bool          bluetooth_optional      {false};
      std::string   cpu                     {""};
      std::string   cpu_type                {""};
      bool          haptic                  {false};
      bool          has_audio_mute          {false};
      bool          has_aux_serial          {false};
      bool          has_aux_serial_pwr      {false};
      bool          has_aux2_serial         {false};
      bool          has_aux2_serial_pwr     {false};
      bool          has_bling_leds          {false};
      bool          has_ext_module_support  {false};
      bool          has_imu                 {false};
      bool          has_int_module_support  {false};
      bool          has_internal_gps        {false};
      bool          hasKeyLockCombo         {false};
      bool          rotEncNav               {false};
      int           status_led_colors       {0};   // bit 0 red, 1 green, 2 blue
      int           status_led_pwm          {0};
      int           sport_max_baudrate      {false};
      bool          surface                 {false};
      int           trainer_jack_crossover  {0};
      bool          trainerPort             {true};

      // sourced from board definitions
      BacklightDefn backlight;
      bool          chargeWhileOn           {false};
      Json::range_t contrast                {10, 45, 25};
      int           eepromSize              {0};
      bool          externalAntenna         {false};
      ModulesDefn   externalModules;
      int           flashSize               {0};
      bool          flySkyGimbals           {false};
      bool          hwAntennaSwitch         {false};
      bool          hats                    {false};
      ModulesDefn   internalModules;
      bool          pwrButtonPress          {true};
      bool          sdCard                  {true};
      StkDeadZnDefn stickDeadZone;
      bool          sportPower              {false};
      bool          switchableJack          {false};
      bool          topLCD                  {false};
      bool          trainerModuleCPPM       {true};
      bool          trainerModuleSBUS       {true};
      BatteryDefn   txBattery;
      bool          vcpSerialMode           {false};

      HardwareDefn() = default;
    };

    explicit Board(const QString & id);
    virtual ~Board();

    void getBatteryRange(int & vmin, int & vmax, unsigned int & vwarn) const;
    int getCapability(const Capability capability) const;
    QString getCapabilityStr(const Capability capability) const;
    QString getId() { return m_id; }
    const QString getId() const { return m_id; }
    const QString getName() const { return m_name; }

    const bool isLoaded() { return m_loaded; }
    const bool isSupported() const { return m_supported; }

    // inputs
    const int getInputExtIndex(int index) const;
    const int getInputIndex(const QString val, Board::LookupValueType lvt) const;
    const InputInfo getInputInfo(int index) const;
    const QString getInputName(int index) const;
    const int getInputPotIndex(int index) const;
    const int getInputSliderIndex(int index) const;
    const QString getInputTag(int index) const;
    const int getInputTagOffset(QString tag) const;
    const int getInputThrottleIndex() const;
    const int getInputTypeOffset(Board::AnalogInputType type) const;
    const int getInputYamlIndex(const QString val, YamlLookupType ylt) const;
    const QString getInputYamlName(int index, YamlLookupType ylt) const;
    const int getInputsCalibrated() const;

    const bool isInputAvailable(int index) const;
    const bool isInputCalibrated(int index) const;
    const bool isInputConfigurable(int index) const;
    const bool isInputFlex(int index) const;
    const bool isInputFlexIMUSensor(int index) const;
    const bool isInputFlexJoystickAxis(int index) const;
    const bool isInputFlexPot(int index) const;
    const bool isInputFlexPotMultipos(int index) const;
    const bool isInputFlexSlider(int index) const;
    const bool isInputFlexSwitch(int index) const;
    const bool isInputIgnored(int index) const;
    const bool isInputLUX(int index) const;
    const bool isInputRTCBat(int index) const;
    const bool isInputStick(int index) const;
    const bool isInputSwitch(int index) const;
    const bool isInputSwitchStandard(int index) const;
    const bool isInputSwitchVirtual(int index) const;
    const bool isInputSwitchOther(int index) const;
    const bool isInputVBat(int index) const;

    // keys
    const Board::KeyInfo getKeyInfo(int index) const;
    const int getKeyIndex(const QString key) const;
    bool hasKeyLockCombo() const { return m_hardware.hasKeyLockCombo; }

    // switches
    const int getSwitchIndex(const QString val, Board::LookupValueType lvt) const;
    const int getCFSIndexForSwitch(int sw) const;
    const int getSwitchIndexForCFS(int customSwitchIdx) const;
    const int getSwitchIndexForCFSOffset(int offset) const;
    const int getCFSOffsetForCFSIndex(int index) const;
    const SwitchInfo getSwitchInfo(int index) const;
    const QString getSwitchName(int index) const;
    const QString getSwitchTag(int index) const;
    const int getSwitchTagNum(int index) const;
    const int getSwitchTypeOffset(Board::SwitchType type) const;
    const int getSwitchYamlIndex(const QString val, YamlLookupType ylt) const;
    const QString getSwitchYamlName(int index, YamlLookupType ylt) const;

    const bool isSwitchConfigurable(int index) const;
    const bool isSwitchFlex(int index) const;
    const bool isSwitchFunc(int index) const;
    const bool isSwitchStd(int index) const;
    const bool isSwitchVoice(int index) const;

    // trims
    const int getTrimIndex(const QString val, Board::LookupValueType lvt) const;
    const QString getTrimName(int index) const;
    const QString getTrimTag(int index) const;
    const int getTrimYamlIndex(const QString val, YamlLookupType ylt) const;
    const QString getTrimYamlName(int index, YamlLookupType ylt) const;

    bool loadDefinition();

    const QString radioModeString() const;
    const QList<int> supportedInternalModules() const;

    // static
    static AbstractStaticItemModel * externalModuleSizeItemModel();
    static AbstractStaticItemModel * flexTypeItemModel();
    static AbstractStaticItemModel * intModuleTypeItemModel();
    static AbstractStaticItemModel * switchTypeItemModel();

    static Board * getBoard(const QString & id, bool forceLoad = true);
    static bool exists(const QString & id);

    static QString getAxisName(int index);
    static int getNumericSuffix(const std::string str);
    static QString flexTypeToString(int value);
    static QString switchTypeToString(int value);

    // deprecated
    static std::string getLegacyAnalogMappedInputTag(const char * legacytag, const QString & id = BOARD_UNKNOWN);
    STRINGTAGMAPPINGFUNCS(legacyTrimSourcesLookupTable, LegacyTrimSource);

    // mapping tables
    STRINGTAGMAPPINGFUNCS(trimSwitchesLookupTable, TrimSwitch);
    STRINGTAGMAPPINGFUNCS(rawSwitchTypesLookupTable, RawSwitchType);
    STRINGTAGMAPPINGFUNCS(rawSourceSpecialTypesLookupTable, RawSourceSpecialType);

    // TODO REMOVE BEFORE MERGING
    static void buildJson();
    // END TODO

  private:

    QString m_id;
    QString m_hwdefn;
    bool m_supported;
    QString m_name;
    bool m_loaded;
    bool m_valid;

    InputsTable m_inputs;
    SwitchesTable m_switches;
    TrimsTable m_trims;
    KeysTable m_keys;
    DisplayDefn m_display;
    CustomSwitchesDefn m_cfs;
    IdentityDefn m_identity;
    HardwareDefn m_hardware;

    struct InputCounts {
      unsigned int flexIMUSensors;
      unsigned int flexJoystickAxes;
      unsigned int flexPots;
      unsigned int flexSliders;
      unsigned int flexSwitches;
      unsigned int lux;
      unsigned int rtcbat;
      unsigned int sticks;
      unsigned int switches;
      unsigned int vbat;
    };

    InputCounts m_inputCnt;

    struct SwitchCounts {
      unsigned int std;
      unsigned int flex;
      unsigned int func;
      unsigned int voice;
    };

    SwitchCounts m_switchCnt;

    const StringTagMappingTable legacyTrimSourcesLookupTable;
    const StringTagMappingTable trimSwitchesLookupTable;
    const StringTagMappingTable rawSwitchTypesLookupTable;
    const StringTagMappingTable rawSourceSpecialTypesLookupTable;

    bool loadDefinition(TreeMap::Node * parent, const QString & path);

    void loadADCInputs(QJsonObject::const_iterator & it);
    void loadBacklight(QJsonObject::const_iterator & it);
    void loadDisplay(QJsonObject::const_iterator & it);
    void loadHaptic(QJsonObject::const_iterator & it);
    void loadHardware(QJsonObject::const_iterator & it);
    void loadIdentity(QJsonObject::const_iterator & it);
    void loadInputs(QJsonObject::const_iterator & it);
    void loadModules(const QJsonValue & obj);
    void loadModules(const QJsonArray & a);
    void loadModules(QJsonObject::const_iterator & it);
    void loadModules(QJsonObject::const_iterator & it, ModulesDefn & modules);
    void loadKeys(QJsonObject::const_iterator & it);
    void loadLEDS(QJsonObject::const_iterator & it);
    void loadStickDeadZone(QJsonObject::const_iterator & it);
    void loadSwitches(QJsonObject::const_iterator & it);
    void loadTrainer(QJsonObject::const_iterator & it);
    void loadTrims(QJsonObject::const_iterator & it);
    void loadTxBattery(QJsonObject::const_iterator & it);

    bool postLoad();

    void setInputCounts();
    void setSwitchCounts();

    static QString externalModuleSizeToString(int value);
    static int externalModuleStringToSize(const QString & value);

    // depecated
    static StringTagMappingTable getLegacyAnalogsLookupTable(QString boardId = Board::BOARD_UNKNOWN);
};
