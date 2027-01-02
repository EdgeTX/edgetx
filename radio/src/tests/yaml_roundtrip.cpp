/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 */

// Loads model and radio files, saves them, and loads the result again.
// Nothing may get lost on the way, also not from files of older versions.

#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "gtests.h"
#include "hal/adc_driver.h"
#include "hal/switch_driver.h"
#include "location.h"
#include "sourceref.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_tree_walker.h"

#if defined(VOICE_CONTROL_SENSOR)
#include "drivers/CI1302_voice_integration.h"
#endif

static void parse(const YamlNode* root, void* data, const std::string& yaml)
{
  YamlTreeWalker tree;
  tree.reset(root, (uint8_t*)data);
  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  yp.parse(yaml.c_str(), yaml.size());
}

static std::string generate(const YamlNode* root, void* data)
{
  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(root, (uint8_t*)data);
  EXPECT_TRUE(tree.generate(
      [](void* opaque, const char* str, size_t len) -> bool {
        static_cast<std::string*>(opaque)->append(str, len);
        return true;
      },
      &yaml));
  return yaml;
}

static void modelFromYaml(const std::string& yaml)
{
  memset(&g_model, 0, sizeof(g_model));
  g_model.clearUserData();
  parse(get_modeldata_nodes(), &g_model, yaml);
}

static std::string modelToYaml()
{
  return generate(get_modeldata_nodes(), &g_model);
}

static void radioFromYaml(const std::string& yaml)
{
  memset(&g_eeGeneral, 0, sizeof(g_eeGeneral));
  parse(get_radiodata_nodes(), &g_eeGeneral, yaml);
}

static std::string radioToYaml()
{
  return generate(get_radiodata_nodes(), &g_eeGeneral);
}

class YamlRoundTrip : public EdgeTxTest
{
 protected:
  void SetUp() override
  {
    EdgeTxTest::SetUp();
    radio = g_eeGeneral;
  }

  void TearDown() override
  {
    g_eeGeneral = radio;
    MODEL_RESET();
    EdgeTxTest::TearDown();
  }

  RadioData radio;
};

// ---- Complete models ----

// The values of a file, by their path. List items are numbered.
static std::map<std::string, std::string> values(const std::string& yaml)
{
  struct Level {
    size_t indent;
    std::string path;
  };
  std::map<std::string, std::string> result;
  std::map<std::string, int> items;
  std::vector<Level> levels;
  std::stringstream lines(yaml);
  std::string line;

  while (std::getline(lines, line)) {
    line.erase(line.find_last_not_of("\r\n ") + 1);
    size_t indent = line.find_first_not_of(' ');
    if (indent == std::string::npos) continue;
    line.erase(0, indent);

    while (!levels.empty() && levels.back().indent >= indent) levels.pop_back();
    std::string path = levels.empty() ? "" : levels.back().path;

    if (line[0] == '-' && (line.size() == 1 || line[1] == ' ')) {
      path += "#" + std::to_string(items[path]++) + ".";
      levels.push_back({indent, path});
      size_t start = line.find_first_not_of(' ', 1);
      if (start == std::string::npos) continue;
      line.erase(0, start);
      indent += start;
    }

    size_t colon = line.find(':');
    std::string value = line.substr(colon + 1);
    value.erase(0, value.find_first_not_of(' '));
    path += line.substr(0, colon);
    if (value.empty()) {
      levels.push_back({indent, path + "."});
      continue;
    }
    if (value.size() > 1 && value.front() == '"')
      value = value.substr(1, value.size() - 2);
    result[path] = value;
  }
  return result;
}

#if defined(RADIO_X10) || defined(RADIO_X9DP2019)

static bool endsWith(const std::string& s, const std::string& end)
{
  return s.size() >= end.size() &&
         s.compare(s.size() - end.size(), end.size(), end) == 0;
}

static bool startsWith(const std::string& s, const std::string& start)
{
  return s.compare(0, start.size(), start) == 0;
}

// The value as the current version writes it
static std::string currentForm(const std::string& path, std::string value)
{
  // Before 3.0, GVars were written as GV1 or -GV1
  if (endsWith(path, ".weight") || endsWith(path, ".offset") ||
      endsWith(path, ".curve.value")) {
    bool inverted = value[0] == '-';
    std::string name = value.substr(inverted);
    if (startsWith(name, "GV"))
      return std::string(inverted ? "!" : "") + "gv(" +
             std::to_string(std::stoi(name.substr(2)) - 1) + ")";
  }
  // File names were padded
  const std::string padding = "\\x00";
  for (size_t pos; (pos = value.find(padding)) != std::string::npos;)
    value.erase(pos, padding.size());
  return value;
}

// Items with only these values are not written
static bool isDefault(const std::string& value)
{
  for (const char* s : {"", "0", "NONE", "TYPE_NONE", "none", "GLOBAL", "~"})
    if (value == s) return true;
  return false;
}

// These models come from a radio with a large colour screen and custom switches
static bool isOnThisRadio(const std::string& path)
{
  if (path == "semver") return false;
#if !defined(FUNCTION_SWITCHES)
  if (startsWith(path, "customSwitches.") || startsWith(path, "cfsGroupOn."))
    return false;
#endif
#if !defined(COLORLCD)
  for (const char* s : {"screenData.", "topbar", "radioThemesDisabled"})
    if (startsWith(path, s)) return false;
  if (path == "header.name") return false;  // shorter
#else
  // The number of zones depends on the width of the screen
  for (const char* s : {"topbarData.zones.", "topbarWidgetWidth."})
    if (startsWith(path, s) && std::stoi(path.substr(strlen(s))) >= MAX_TOPBAR_ZONES)
      return false;
#endif
  return true;
}

#endif

TEST_F(YamlRoundTrip, ModelsOfOlderVersions)
{
  // 2.10.4, 2.10.6, 2.12.4, 2.12.5, 2.12.5
  for (const char* name : {"dlg6s", "f3f", "esoarplus", "esoarplus310",
                           "esoarplus310x"}) {
    SCOPED_TRACE(name);
    std::ifstream file(std::string(TESTS_PATH) + "/mixer_models/" + name + ".yml");
    ASSERT_TRUE(file.good());
    std::stringstream text;
    text << file.rdbuf();

    modelFromYaml(text.str());
    const std::string saved = modelToYaml();

#if defined(RADIO_X10) || defined(RADIO_X9DP2019)
    // Other radios do not have all the inputs of these models
    auto before = values(text.str());
    auto after = values(saved);
    ASSERT_GT(before.size(), 1000u);
    const bool hasHeli = before["swashR.type"] != "TYPE_NONE";
    for (const auto& v : before) {
      if (!isOnThisRadio(v.first)) continue;
      if (startsWith(v.first, "swashR.") && !hasHeli) continue;
      auto found = after.find(v.first);
      if (found == after.end())
        EXPECT_TRUE(isDefault(v.second)) << "lost " << v.first << ": " << v.second;
      else
        EXPECT_EQ(currentForm(v.first, v.second), found->second) << v.first;
    }
#endif

    modelFromYaml(saved);
    EXPECT_EQ(saved, modelToYaml());
  }
}

// ---- Every source and switch, in every kind of field ----

static std::string replaceAll(std::string text, const std::string& value)
{
  for (size_t pos; (pos = text.find('@')) != std::string::npos;)
    text.replace(pos, 1, value);
  return text;
}

static const char sourceModel[] = R"(
mixData:
 - destCh: 0
   srcRaw: @
   weight: "@"
   offset: @
   curve:
      type: 1
      value: @
limitData:
   0:
      min: @
      max: "@"
      offset: @
expoData:
 - mode: 3
   chn: 0
   srcRaw: "@"
   weight: @
   offset: @
   curve:
      type: 1
      value: @
logicalSw:
   0:
      func: FUNC_VPOS
      def: "@,-50"
   1:
      func: FUNC_GREATER
      def: "@,@"
customFn:
   0:
      swtch: "ON"
      func: PLAY_VALUE
      def: "@,1,10"
   1:
      swtch: "ON"
      func: VOLUME
      def: "@,1"
   2:
      swtch: "ON"
      func: ADJUST_GVAR
      def: "2,Src,@,1"
swashR:
   type: TYPE_120
   value: 10
   collectiveSource: @
   aileronSource: @
   elevatorSource: @
thrTraceSrc: @
)";

static const char sourceRadio[] = R"(
backlightSrc: "@"
volumeSrc: @
customFn:
   0:
      swtch: "ON"
      func: VOLUME
      def: "@,1"
)";

static void checkModelSources(const SourceRef& ref)
{
  const MixData& mix = g_model.mixData[0];
  EXPECT_EQ(ref, mix.srcRaw);
  EXPECT_EQ(vosSource(ref), mix.weight);
  EXPECT_EQ(vosSource(ref), mix.offset);
  EXPECT_EQ(vosSource(ref), mix.curve.value);
  const LimitData& limit = g_model.limitData[0];
  EXPECT_EQ(vosSource(ref), limit.min);
  EXPECT_EQ(vosSource(ref), limit.max);
  EXPECT_EQ(vosSource(ref), limit.offset);
  const ExpoData& expo = g_model.expoData[0];
  EXPECT_EQ(ref, expo.srcRaw);
  EXPECT_EQ(vosSource(ref), expo.weight);
  EXPECT_EQ(vosSource(ref), expo.offset);
  EXPECT_EQ(vosSource(ref), expo.curve.value);
  EXPECT_EQ(ref, g_model.logicalSw[0].v1.source);
  EXPECT_EQ(-50, g_model.logicalSw[0].v2.value);
  EXPECT_EQ(ref, g_model.logicalSw[1].v1.source);
  EXPECT_EQ(ref, g_model.logicalSw[1].v2.source);
  for (int i = 0; i < 3; i++)
    EXPECT_EQ(ref, CFN_PARAM_SRC(&g_model.customFn[i])) << i;
  EXPECT_EQ(ref, g_model.swashR.collectiveSource);
  EXPECT_EQ(ref, g_model.swashR.aileronSource);
  EXPECT_EQ(ref, g_model.swashR.elevatorSource);
  // Anything but a pot or a channel is the throttle stick
  bool isTrace = ref.type == SOURCE_TYPE_POT || ref.type == SOURCE_TYPE_CHANNEL;
  EXPECT_EQ(isTrace ? ref : SourceRef{}, g_model.thrTraceSrc);
}

static void checkRadioSources(const SourceRef& ref)
{
  EXPECT_EQ(ref, g_eeGeneral.backlightSrc);
  EXPECT_EQ(ref, g_eeGeneral.volumeSrc);
  EXPECT_EQ(ref, CFN_PARAM_SRC(&g_eeGeneral.customFn[0]));
}

static void checkSource(const std::string& name, const SourceRef& ref)
{
  SCOPED_TRACE(name);
  modelFromYaml(replaceAll(sourceModel, name));
  checkModelSources(ref);
  std::string saved = modelToYaml();
  modelFromYaml(saved);
  checkModelSources(ref);

  radioFromYaml(replaceAll(sourceRadio, name));
  checkRadioSources(ref);
  saved = radioToYaml();
  radioFromYaml(saved);
  checkRadioSources(ref);
}

static std::string savedName(const SourceRef& ref)
{
  modelFromYaml("");
  g_model.mixData[0].srcRaw = ref;
  return values(modelToYaml())["mixData.#0.srcRaw"];
}

// For numbered items, the ends of the list are enough
static bool isMiddle(uint16_t index, uint16_t count)
{
  return index > 1 && index < count - 1;
}

TEST_F(YamlRoundTrip, AllSources)
{
  for (uint8_t flags : {SOURCE_FLAG_NONE, SOURCE_FLAG_INVERTED}) {
    SourceRef ref = {};
    ref.flags = flags;
    while (nextSource(ref) && !HasFailure()) {
      const bool hasNames = ref.type == SOURCE_TYPE_STICK ||
                            ref.type == SOURCE_TYPE_POT ||
                            ref.type == SOURCE_TYPE_MOTION ||
                            ref.type == SOURCE_TYPE_ONBOARD ||
                            ref.type == SOURCE_TYPE_RADIO ||
                            ref.type == SOURCE_TYPE_SWITCH;
      if (!hasNames && isMiddle(ref.index, sourceTypeMaxCount(ref.type))) continue;
#if defined(VOICE_CONTROL_SENSOR)
      // These have sources of their own, with the same names
      if (ref.type == SOURCE_TYPE_SWITCH && CI1302_voiceSwitchIsIndex(ref.index))
        continue;
#endif
      const std::string name = savedName(ref);
      if (name == (flags ? "!" : "")) {
        // No such input or switch on this radio
        EXPECT_FALSE(isSourceAvailable(ref)) << ref.toUint32();
        continue;
      }
      checkSource(name, ref);
    }
  }
}

static const char switchModel[] = R"(
timers:
   0:
      swtch: @
      mode: ON
flightModeData:
   1:
      swtch: "@"
mixData:
 - destCh: 0
   srcRaw: I0
   weight: 100
   swtch: @
expoData:
 - mode: 3
   chn: 0
   srcRaw: I0
   weight: 100
   swtch: "@"
logicalSw:
   0:
      func: FUNC_AND
      def: "@,@"
      andsw: "@"
   1:
      func: FUNC_STICKY
      def: "@,L2"
   2:
      func: FUNC_EDGE
      def: "@,0,5"
customFn:
   0:
      swtch: "@"
      func: INSTANT_TRIM
      def: "1"
)";

static void checkModelSwitches(const SwitchRef& ref)
{
  EXPECT_EQ(ref, g_model.timers[0].swtch);
  EXPECT_EQ(ref, g_model.flightModeData[1].swtch);
  EXPECT_EQ(ref, g_model.mixData[0].swtch);
  EXPECT_EQ(ref, g_model.expoData[0].swtch);
  EXPECT_EQ(ref, g_model.logicalSw[0].v1.swtch);
  EXPECT_EQ(ref, g_model.logicalSw[0].v2.swtch);
  EXPECT_EQ(ref, g_model.logicalSw[0].andsw);
  EXPECT_EQ(ref, g_model.logicalSw[1].v1.swtch);
  EXPECT_EQ(SwitchRef_(SWITCH_TYPE_LOGICAL, 1), g_model.logicalSw[1].v2.swtch);
  EXPECT_EQ(ref, g_model.logicalSw[2].v1.swtch);
  EXPECT_EQ(ref, g_model.customFn[0].swtch);
}

static void checkSwitch(const std::string& name, const SwitchRef& ref)
{
  SCOPED_TRACE(name);
  modelFromYaml(replaceAll(switchModel, name));
  checkModelSwitches(ref);
  std::string saved = modelToYaml();
  modelFromYaml(saved);
  checkModelSwitches(ref);
}

static std::string savedName(const SwitchRef& ref)
{
  modelFromYaml("");
  g_model.timers[0].swtch = ref;
  g_model.timers[0].mode = TMRMODE_ON;
  return values(modelToYaml())["timers.0.swtch"];
}

TEST_F(YamlRoundTrip, AllSwitches)
{
  SwitchRef ref = {};
  while (nextSwitch(ref) && !HasFailure()) {
    const bool hasNames = ref.type == SWITCH_TYPE_SWITCH ||
                          ref.type == SWITCH_TYPE_TRIM ||
                          ref.type == SWITCH_TYPE_STATE;
    if (!hasNames && isMiddle(ref.index, switchTypeMaxCount(ref.type))) continue;
    // The format has one digit for the pot, no radio has that many
    if (ref.type == SWITCH_TYPE_MULTIPOS && ref.index > 9) {
      EXPECT_GE(ref.index, adcGetMaxInputs(ADC_INPUT_FLEX));
      continue;
    }
    const std::string name = savedName(ref);
    if (name.empty()) {
      // No such switch on this radio
      EXPECT_GE(ref.index, switchGetMaxAllSwitches());
      continue;
    }
    checkSwitch(name, ref);
    SwitchRef inverted = ref;
    inverted.flags = SWITCH_FLAG_INVERTED;
    checkSwitch(savedName(inverted), inverted);
  }
}

// ---- Names of older versions ----

TEST_F(YamlRoundTrip, SourceNamesOfOlderVersions)
{
  std::map<std::string, SourceRef> names = {
      {"TIMER1", SourceRef_(SOURCE_TYPE_TIMER, 0)},
      {"TIMER2", SourceRef_(SOURCE_TYPE_TIMER, 1)},
      {"TIMER3", SourceRef_(SOURCE_TYPE_TIMER, 2)},
  };
#if !defined(SURFACE_RADIO)
  names["TrimRud"] = SourceRef_(SOURCE_TYPE_TRIM, 0);
  names["TrimEle"] = SourceRef_(SOURCE_TYPE_TRIM, 1);
  names["TrimThr"] = SourceRef_(SOURCE_TYPE_TRIM, 2);
  names["TrimAil"] = SourceRef_(SOURCE_TYPE_TRIM, 3);
#endif
#if defined(RADIO_X10)
  names["TrimT5"] = SourceRef_(SOURCE_TYPE_TRIM, 4);
  names["TrimT6"] = SourceRef_(SOURCE_TYPE_TRIM, 5);
  names["S1"] = SourceRef_(SOURCE_TYPE_POT, 0);
  names["S2"] = SourceRef_(SOURCE_TYPE_POT, 2);
  names["LS"] = SourceRef_(SOURCE_TYPE_POT, 3);
  names["RS"] = SourceRef_(SOURCE_TYPE_POT, 4);
#elif defined(RADIO_X9DP2019)
  names["POT1"] = SourceRef_(SOURCE_TYPE_POT, 0);
  names["POT2"] = SourceRef_(SOURCE_TYPE_POT, 1);
  names["SLIDER1"] = SourceRef_(SOURCE_TYPE_POT, 2);
  names["SLIDER2"] = SourceRef_(SOURCE_TYPE_POT, 3);
#endif
  for (const auto& n : names) {
    checkSource(n.first, n.second);
    SourceRef inverted = n.second;
    inverted.flags = SOURCE_FLAG_INVERTED;
    checkSource("!" + n.first, inverted);
    EXPECT_NE(n.first, savedName(n.second));
  }

#if defined(RADIO_X10)
  // Only where a source is expected, a weight of "6POS" reads as 6
  modelFromYaml("mixData:\n - destCh: 0\n   srcRaw: 6POS\n");
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_POT, 1), g_model.mixData[0].srcRaw);
#endif
}

// NONE has no inverted form, a name this radio does not know is NONE
TEST_F(YamlRoundTrip, InvertedNone)
{
  for (const char* name : {"NONE", "!NONE", "UNKNOWN", "!UNKNOWN"}) {
    checkSource(name, SourceRef{});

    SCOPED_TRACE(name);
    modelFromYaml(replaceAll(switchModel, name));
    EXPECT_EQ(SwitchRef{}, g_model.timers[0].swtch);
    EXPECT_EQ(SwitchRef{}, g_model.mixData[0].swtch);
    EXPECT_EQ(SwitchRef{}, g_model.logicalSw[0].v1.swtch);
    EXPECT_EQ(SwitchRef{}, g_model.logicalSw[0].andsw);
    EXPECT_EQ(std::string::npos, modelToYaml().find("!NONE"));
  }
}

// ---- Radio settings ----

TEST_F(YamlRoundTrip, RadioSettings)
{
  generalDefault();
  g_eeGeneral.calib[0] = {1000, 900, 800};
  g_eeGeneral.calib[1] = {1001, 901, 801};
  const std::string saved = radioToYaml();
  ASSERT_GT(values(saved).size(), 50u);
  radioFromYaml(saved);
  auto after = values(radioToYaml());
  for (const auto& v : values(saved)) {
    // Calibration of an input that is not used: saved without a name (V12),
    // and not loaded again
    if (v.first.rfind("calib..", 0) == 0) continue;
    EXPECT_EQ(v.second, after[v.first]) << v.first;
  }
}

#if defined(RADIO_X10) || defined(RADIO_X9DP2019)
// Calibration and hardware as 2.8 wrote them
TEST_F(YamlRoundTrip, RadioInputNamesOfOlderVersions)
{
#if defined(RADIO_X10)
  const std::vector<std::string> inputs = {"Rud", "Ele", "Thr", "Ail", "S1",
                                           "6POS", "S2", "LS", "RS"};
  const std::string pot = "S1";
#else
  const std::vector<std::string> inputs = {"Rud", "Ele", "Thr", "Ail", "POT1",
                                           "POT2", "SLIDER1", "SLIDER2"};
  const std::string pot = "POT1";
#endif
  std::string yaml = "semver: 2.8.5\ncalib:\n";
  for (size_t i = 0; i < inputs.size(); i++) {
    yaml += "   " + inputs[i] + ":\n      mid: " + std::to_string(1000 + i) +
            "\n      spanNeg: " + std::to_string(900 + i) +
            "\n      spanPos: " + std::to_string(800 + i) + "\n";
  }
  yaml += "potsConfig:\n   " + pot + ":\n      type: with_detent\n";

  radioFromYaml(yaml);
  for (int pass = 0; pass < 2; pass++) {
    SCOPED_TRACE(pass);
    for (size_t i = 0; i < inputs.size(); i++) {
      EXPECT_EQ(int(1000 + i), g_eeGeneral.calib[i].mid) << inputs[i];
      EXPECT_EQ(int(900 + i), g_eeGeneral.calib[i].spanNeg) << inputs[i];
      EXPECT_EQ(int(800 + i), g_eeGeneral.calib[i].spanPos) << inputs[i];
    }
    EXPECT_EQ(FLEX_POT_CENTER, getPotType(0));
    radioFromYaml(radioToYaml());
  }
}
#endif
