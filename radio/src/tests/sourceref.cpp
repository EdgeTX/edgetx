/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 */

#include "gtests.h"
#include "mixes.h"
#include "sourceref.h"
#include "storage/yaml/yaml_tree_walker.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_datastructs.h"

// Stepping goes through every source once, in the order of the menus, and back
TEST(SourceRef, Stepping)
{
  for (uint8_t flags : {SOURCE_FLAG_NONE, SOURCE_FLAG_INVERTED}) {
    std::vector<SourceRef> all;
    SourceRef ref = {};
    ref.flags = flags;
    do {
      ASSERT_TRUE(isSourceRefInRange(ref)) << ref.toUint32();
      ASSERT_EQ(flags, ref.flags);
      if (!all.empty()) {
        ASSERT_TRUE(all.back() < ref) << ref.toUint32();
      }
      all.push_back(ref);
    } while (nextSource(ref));
    EXPECT_EQ(all.back(), ref);  // does not move at the end

    size_t expected = 0;
    for (uint8_t type = 0; type < SOURCE_TYPE_LAST; type++) {
      for (uint16_t i = 0; i < sourceTypeMaxCount(type); i++) {
        // not all radios have all the sources of a type
        if (isSourceRefInRange(SourceRef_(type, i)))
          expected += sourceModifierCount(type);
      }
    }
    EXPECT_EQ(expected, all.size());

    for (size_t i = all.size() - 1; i-- > 0;) {
      ASSERT_TRUE(prevSource(ref));
      ASSERT_EQ(all[i], ref) << i;
    }
    EXPECT_FALSE(prevSource(ref));
    EXPECT_TRUE(ref.isNone());
  }
}

// The indexes of these types are the same on all radios, but not all radios
// have all of them
TEST(SourceRef, SourcesOfOtherRadios)
{
  std::vector<SourceRef> missing;
#if !defined(IMU)
  missing.push_back(SourceRef_(SOURCE_TYPE_MOTION, MOTION_TILT_X));
  missing.push_back(SourceRef_(SOURCE_TYPE_MOTION, MOTION_G_FORCE));
#endif
#if !defined(PCBHORUS)
  missing.push_back(SourceRef_(SOURCE_TYPE_MOTION, MOTION_SPACEMOUSE_A));
  missing.push_back(SourceRef_(SOURCE_TYPE_MOTION, MOTION_SPACEMOUSE_F));
#endif
#if !defined(LUMINOSITY_SENSOR)
  missing.push_back(SourceRef_(SOURCE_TYPE_ONBOARD, ONBOARD_LIGHT));
#endif
#if !defined(VOICE_CONTROL_SENSOR)
  missing.push_back(SourceRef_(SOURCE_TYPE_ONBOARD, ONBOARD_VOICE_VGR));
  missing.push_back(SourceRef_(SOURCE_TYPE_ONBOARD, ONBOARD_VOICE_VFL));
#endif
#if !defined(MODULE_BATTERY_SENSOR)
  missing.push_back(SourceRef_(SOURCE_TYPE_RADIO, RADIO_CURRENT));
  missing.push_back(SourceRef_(SOURCE_TYPE_RADIO, RADIO_POWER));
#endif
  for (const auto& ref : missing) {
    EXPECT_FALSE(isSourceRefInRange(ref)) << ref.toUint32();
    EXPECT_FALSE(isSourceAvailable(ref)) << ref.toUint32();
    EXPECT_STREQ("", getSourceString(ref)) << ref.toUint32();
    bool valid = true;
    EXPECT_EQ(0, getValue(ref, &valid)) << ref.toUint32();
    EXPECT_FALSE(valid) << ref.toUint32();
  }
  // the ones around them are there
  for (uint8_t i : {RADIO_VOLTAGE, RADIO_TIME, RADIO_GPS})
    EXPECT_TRUE(isSourceRefInRange(SourceRef_(SOURCE_TYPE_RADIO, i))) << (int)i;
}

// The inverted switches come before NONE, the last one first
TEST(SwitchRef, Stepping)
{
  SwitchRef ref = {};
  std::vector<SwitchRef> plain;
  while (nextSwitch(ref)) {
    ASSERT_TRUE(isSwitchRefInRange(ref)) << ref.toUint32();
    ASSERT_FALSE(ref.isInverted());
    if (!plain.empty()) {
      ASSERT_TRUE(plain.back() < ref) << ref.toUint32();
    }
    plain.push_back(ref);
  }
  size_t expected = 0;
  for (uint8_t type = 1; type < SWITCH_TYPE_LAST; type++)
    expected += switchTypeMaxCount(type) * switchModifierCount(type);
  EXPECT_EQ(expected, plain.size());

  for (size_t i = plain.size() - 1; i-- > 0;) {
    ASSERT_TRUE(prevSwitch(ref));
    ASSERT_EQ(plain[i], ref) << i;
  }
  ASSERT_TRUE(prevSwitch(ref));
  EXPECT_EQ(SwitchRef{}, ref);

  for (SwitchRef expect : plain) {
    SwitchRef before = ref;
    expect.flags = SWITCH_FLAG_INVERTED;
    ASSERT_TRUE(prevSwitch(ref));
    ASSERT_EQ(expect, ref);
    ASSERT_TRUE(ref < before) << ref.toUint32();
  }
  EXPECT_FALSE(prevSwitch(ref));

  for (size_t i = 0; i < plain.size(); i++) ASSERT_TRUE(nextSwitch(ref));
  EXPECT_EQ(SwitchRef{}, ref);
}

// ---- Files written by older versions ----

static void loadYaml(const YamlNode* nodes, void* data, const std::string& yaml)
{
  YamlTreeWalker tree;
  tree.reset(nodes, (uint8_t*)data);
  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  yp.parse(yaml.c_str(), yaml.size());
}

static SourceRef readMixSource(const char* name)
{
  memclear(&g_model, sizeof(g_model));
  loadYaml(get_modeldata_nodes(), &g_model,
           std::string("mixData:\n  - destCh: 0\n    srcRaw: ") + name + "\n");
  return g_model.mixData[0].srcRaw;
}

TEST(SourceRef, SourceNamesOfOlderVersions)
{
  for (int i = 0; i < MAX_TIMERS; i++) {
    std::string n = std::to_string(i + 1);
    EXPECT_EQ(SourceRef_(SOURCE_TYPE_TIMER, i), readMixSource(("TIMER" + n).c_str()));
    EXPECT_EQ(SourceRef_(SOURCE_TYPE_TIMER, i), readMixSource(("Tmr" + n).c_str()));
  }
#if !defined(SURFACE_RADIO)
  const char* const sticks[] = {"Rud", "Ele", "Thr", "Ail"};
  for (int i = 0; i < 4; i++) {
    EXPECT_EQ(SourceRef_(SOURCE_TYPE_STICK, i), readMixSource(sticks[i])) << sticks[i];
    std::string trim = std::string("Trim") + sticks[i];
    EXPECT_EQ(SourceRef_(SOURCE_TYPE_TRIM, i), readMixSource(trim.c_str())) << trim;
  }
#endif
  MODEL_RESET();
}

TEST(SourceRef, ThrottleStickIsTheDefaultThrottleSource)
{
  memclear(&g_model, sizeof(g_model));
#if defined(SURFACE_RADIO)
  loadYaml(get_modeldata_nodes(), &g_model, "thrTraceSrc: TH\n");
#else
  loadYaml(get_modeldata_nodes(), &g_model, "thrTraceSrc: Thr\n");
#endif
  EXPECT_TRUE(g_model.thrTraceSrc.isNone());
  loadYaml(get_modeldata_nodes(), &g_model, "thrTraceSrc: \"ch(4)\"\n");
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_CHANNEL, 4), g_model.thrTraceSrc);
  MODEL_RESET();
}

TEST(SourceRef, RadioSourcesKeepInversion)
{
  auto writer = [](void* opaque, const char* str, size_t len) -> bool {
    static_cast<std::string*>(opaque)->append(str, len);
    return true;
  };
  const SourceRef volume = SourceRef_(SOURCE_TYPE_POT, 0, SOURCE_FLAG_INVERTED);
  const SourceRef light = SourceRef_(SOURCE_TYPE_SWITCH, 1, SOURCE_FLAG_INVERTED);
  const SourceRef oldVolume = g_eeGeneral.volumeSrc;
  const SourceRef oldLight = g_eeGeneral.backlightSrc;
  g_eeGeneral.volumeSrc = volume;
  g_eeGeneral.backlightSrc = light;

  std::string yaml;
  YamlTreeWalker tree;
  tree.reset(get_radiodata_nodes(), (uint8_t*)&g_eeGeneral);
  ASSERT_TRUE(tree.generate(writer, &yaml));

  g_eeGeneral.volumeSrc.clear();
  g_eeGeneral.backlightSrc.clear();
  loadYaml(get_radiodata_nodes(), &g_eeGeneral, yaml);
  EXPECT_EQ(volume, g_eeGeneral.volumeSrc);
  EXPECT_EQ(light, g_eeGeneral.backlightSrc);

  g_eeGeneral.volumeSrc = oldVolume;
  g_eeGeneral.backlightSrc = oldLight;
}

// ---- SourceRef struct tests ----

TEST(SourceRef, SizeIs16Bits)
{
  EXPECT_EQ(sizeof(SourceRef), 2u);
}

TEST(SourceRef, DefaultIsNone)
{
  SourceRef ref = {};
  EXPECT_TRUE(ref.isNone());
  EXPECT_FALSE(ref.isInverted());
  EXPECT_EQ(ref.index, 0);
}

TEST(SourceRef, ClearResetsAll)
{
  SourceRef ref = SourceRef_(SOURCE_TYPE_TELEMETRY, 42, SOURCE_FLAG_INVERTED);
  ref.clear();
  EXPECT_TRUE(ref.isNone());
  EXPECT_FALSE(ref.isInverted());
  EXPECT_EQ(ref.index, 0);
}

TEST(SourceRef, Equality)
{
  SourceRef a = SourceRef_(SOURCE_TYPE_STICK, 2);
  SourceRef b = SourceRef_(SOURCE_TYPE_STICK, 2);
  SourceRef c = SourceRef_(SOURCE_TYPE_STICK, 3);
  SourceRef d = SourceRef_(SOURCE_TYPE_POT, 2);

  EXPECT_EQ(a, b);
  EXPECT_NE(a, c);
  EXPECT_NE(a, d);
}

TEST(SourceRef, InvertedFlag)
{
  SourceRef ref = SourceRef_(SOURCE_TYPE_STICK, 1, SOURCE_FLAG_INVERTED);
  EXPECT_TRUE(ref.isInverted());
  EXPECT_EQ(ref.type, SOURCE_TYPE_STICK);
  EXPECT_EQ(ref.index, 1);
}

TEST(SourceRef, TelemetryModifier)
{
  SourceRef ref = TelemetryRef_(98, TELEM_MAX);
  EXPECT_EQ(ref.type, SOURCE_TYPE_TELEMETRY);
  EXPECT_EQ(ref.index, 98);
  EXPECT_EQ(ref.modifier, TELEM_MAX);

  EXPECT_NE(TelemetryRef_(1), TelemetryRef_(1, TELEM_MIN));
}

// Every number either survives, or gives NONE (sources) or a switch that does
// not exist: a number from a script must never end up as another valid source
// or switch
TEST(SourceRef, AllCombinations)
{
  for (int type = 0; type < 256; type++) {
    for (int modifier = 0; modifier < 256; modifier += (modifier < 16 ? 1 : 51)) {
      for (int index = 0; index < 256; index++) {
        for (uint8_t flags : {0, 1}) {
          const uint32_t packed = ((uint32_t)type << 24) | (flags << 16) |
                                  (modifier << 8) | index;

          SourceRef src = SourceRef::fromUint32(packed);
          bool fits = type < SOURCE_TYPE_LAST && modifier < sourceModifierCount(type);
          ASSERT_EQ(src.toUint32(), fits ? packed : 0u) << packed;

          ValueOrSource vos = {};
          vos.setSource(src);
          bool fitsVos = type != SOURCE_TYPE_TELEMETRY || src.index < 128;
          ASSERT_EQ(vos.isSource, 1);
          ASSERT_EQ(vos.toSourceRef(), fitsVos ? src : SourceRef{}) << packed;

          SwitchRef sw = SwitchRef::fromUint32(packed);
          fits = type < SWITCH_TYPE_LAST && modifier < switchModifierCount(type) &&
                 index < SWITCH_INDEX_INVALID;
          if (fits) {
            ASSERT_EQ(sw.toUint32(), packed);
          } else {
            // not NONE, which would be always on
            ASSERT_FALSE(sw.isNone()) << packed;
            ASSERT_FALSE(isSwitchRefInRange(sw)) << packed;
          }
        }
      }
    }
  }
}

// ---- SwitchRef struct tests ----

TEST(SwitchRef, SizeIs16Bits)
{
  EXPECT_EQ(sizeof(SwitchRef), 2u);
}

TEST(SwitchRef, DefaultIsNone)
{
  SwitchRef ref = {};
  EXPECT_TRUE(ref.isNone());
  EXPECT_FALSE(ref.isInverted());
}

TEST(SwitchRef, InvertedFlag)
{
  SwitchRef ref = SwitchRef_(SWITCH_TYPE_LOGICAL, 5, SWITCH_FLAG_INVERTED);
  EXPECT_TRUE(ref.isInverted());
  EXPECT_EQ(ref.type, SWITCH_TYPE_LOGICAL);
  EXPECT_EQ(ref.index, 5);
}

TEST(SwitchRef, Equality)
{
  SwitchRef a = SwitchRef_(SWITCH_TYPE_SWITCH, 10);
  SwitchRef b = SwitchRef_(SWITCH_TYPE_SWITCH, 10);
  SwitchRef c = SwitchRef_(SWITCH_TYPE_LOGICAL, 10);

  EXPECT_EQ(a, b);
  EXPECT_NE(a, c);
}

TEST(SourceRef, InvalidFlags)
{
  // flags other than inverted are not silently dropped
  const uint32_t src = SourceRef_(SOURCE_TYPE_CHANNEL, 1).toUint32();
  EXPECT_TRUE(SourceRef::fromUint32(src | 0x020000).isNone());
  const uint32_t sw = SwitchRef_(SWITCH_TYPE_STATE, STATE_ON).toUint32();
  EXPECT_FALSE(isSwitchRefInRange(SwitchRef::fromUint32(sw | 0x020000)));
  EXPECT_FALSE(getSwitch(SwitchRef::fromUint32(sw | 0x020000)));
}

TEST(SwitchRef, Modifiers)
{
  SwitchRef sw = SwitchPosRef_(4, SWITCH_HW_DOWN);
  EXPECT_EQ(sw.type, SWITCH_TYPE_SWITCH);
  EXPECT_EQ(sw.index, 4);
  EXPECT_EQ(sw.modifier, SWITCH_HW_DOWN);

  SwitchRef trim = TrimRef_(5, 1);
  EXPECT_EQ(trim.type, SWITCH_TYPE_TRIM);
  EXPECT_EQ(trim.index, 5);
  EXPECT_EQ(trim.modifier, 1);

  SwitchRef pos = MultiposRef_(2, 5);
  EXPECT_EQ(pos.type, SWITCH_TYPE_MULTIPOS);
  EXPECT_EQ(pos.index, 2);
  EXPECT_EQ(pos.modifier, 5);
}

// ---- ValueOrSource struct tests ----

TEST(ValueOrSource, SizeIs16Bits)
{
  EXPECT_EQ(sizeof(ValueOrSource), 2u);
}

TEST(ValueOrSource, NumericValue)
{
  ValueOrSource v = {};
  v.setNumeric(42);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), 42);
}

TEST(ValueOrSource, NegativeNumericValue)
{
  ValueOrSource v = {};
  v.setNumeric(-100);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), -100);
}

TEST(ValueOrSource, SourceReference)
{
  SourceRef src = SourceRef_(SOURCE_TYPE_GVAR, 3);
  ValueOrSource v = {};
  v.setSource(src);

  EXPECT_EQ(v.isSource, 1);
  EXPECT_EQ(v.srcType, SOURCE_TYPE_GVAR);

  SourceRef back = v.toSourceRef();
  EXPECT_EQ(back.type, SOURCE_TYPE_GVAR);
  EXPECT_EQ(back.index, 3);
}

TEST(ValueOrSource, TelemetrySourceReference)
{
  SourceRef src = TelemetryRef_(80);
  ValueOrSource v = {};
  v.setSource(src);

  EXPECT_EQ(v.isSource, 1);
  EXPECT_EQ(v.srcType, SOURCE_TYPE_TELEMETRY);

  SourceRef back = v.toSourceRef();
  EXPECT_EQ(back.type, SOURCE_TYPE_TELEMETRY);
  EXPECT_EQ(back.index, 80);
  EXPECT_EQ(back.modifier, TELEM_VALUE);
}

TEST(ValueOrSource, Clear)
{
  ValueOrSource v = {};
  v.setSource(SourceRef_(SOURCE_TYPE_GVAR, 5));
  v.clear();
  EXPECT_EQ(v.value, 0);
  EXPECT_EQ(v.isSource, 0);
}

TEST(ValueOrSource, NumberIsLimited)
{
  ValueOrSource v = {};
  v.setNumeric(32767);
  EXPECT_EQ(v.numericValue(), 16383);
  v.setNumeric(-32768);
  EXPECT_EQ(v.numericValue(), -16384);
  EXPECT_EQ(v.isSource, 0);
}

TEST(ValueOrSource, SwitchBetweenModes)
{
  ValueOrSource v = {};

  // Start as numeric
  v.setNumeric(75);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), 75);

  // Switch to source
  v.setSource(SourceRef_(SOURCE_TYPE_GVAR, 2));
  EXPECT_EQ(v.isSource, 1);
  EXPECT_EQ(v.srcType, SOURCE_TYPE_GVAR);

  // Switch back to numeric
  v.setNumeric(-50);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), -50);
}

// ---- Editing on the B&W radios ----

#if !defined(COLORLCD)

#if defined(NAVIGATION_9X) || defined(NAVIGATION_XLITE)
static const event_t EVT_UP = EVT_KEY_FIRST(KEY_UP);
static const event_t EVT_DOWN = EVT_KEY_FIRST(KEY_DOWN);
#else
static const event_t EVT_UP = EVT_KEY_FIRST(KEY_PLUS);
static const event_t EVT_DOWN = EVT_KEY_FIRST(KEY_MINUS);
#endif

class RefEditTest : public EdgeTxTest
{
 protected:
  void SetUp() override
  {
    EdgeTxTest::SetUp();
    MODEL_RESET();
    getMovedSource(SOURCE_TYPE_STICK);
    getMovedSwitch();
    s_editMode = EDIT_MODIFY_FIELD;
  }
  void TearDown() override
  {
    s_editMode = 0;
    popupMenuItemsCount = 0;
    popupMenuHandler = nullptr;
    MODEL_RESET();
    EdgeTxTest::TearDown();
  }

  static SourceRef edit(event_t event, const SourceRef& source,
                        IsSourceAvailable available = isSourceAvailable)
  {
    return checkIncDecSource(event, source, EE_MODEL | INCDEC_SOURCE_INVERT, available);
  }
  static SwitchRef edit(event_t event, const SwitchRef& swtch)
  {
    return checkIncDecSwitch(event, swtch, EE_MODEL, isSwitchAvailableInMixes);
  }
};

TEST_F(RefEditTest, StepsOverUnavailableSources)
{
  const SourceRef min = SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MIN), max = SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX);
  EXPECT_EQ(max, edit(EVT_UP, min));
  EXPECT_EQ(1, checkIncDec_Ret);
  EXPECT_EQ(min, edit(EVT_DOWN, max));
  EXPECT_EQ(min, edit(0, min));
  EXPECT_EQ(0, checkIncDec_Ret);

  // GVars follow the channels, the other channels are not used
  g_model.mixData[0].destCh = 2;
  g_model.mixData[0].srcRaw = max;
  updateMixCount();
  const SourceRef ch3 = SourceRef_(SOURCE_TYPE_CHANNEL, 2);
  EXPECT_EQ(ch3, edit(EVT_UP, SourceRef_(SOURCE_TYPE_CHANNEL, 0)));
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_GVAR, 0), edit(EVT_UP, ch3));
  // nothing left with this filter: no change
  EXPECT_EQ(ch3, edit(EVT_UP, ch3, isControlSourceAvailable));
  EXPECT_EQ(0, checkIncDec_Ret);

  // an inverted source stays inverted
  const SourceRef inv = SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MIN, SOURCE_FLAG_INVERTED);
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX, SOURCE_FLAG_INVERTED), edit(EVT_UP, inv));
}

// A model of another radio can have a source that this one does not have
TEST_F(RefEditTest, LeavesMissingSource)
{
  const SourceRef missing = SourceRef_(SOURCE_TYPE_MOTION, MOTION_SPACEMOUSE_A);
  ASSERT_FALSE(isSourceRefInRange(missing));
  // stays until it is changed
  EXPECT_EQ(missing, edit(0, missing));
  EXPECT_EQ(0, checkIncDec_Ret);
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MIN), edit(EVT_UP, missing));
  SourceRef below = edit(EVT_DOWN, missing);
  EXPECT_TRUE(isSourceAvailable(below));
  EXPECT_TRUE(below < missing);
  EXPECT_FALSE(below.isNone());
}

TEST_F(RefEditTest, StepsOverUnavailableSwitches)
{
  g_model.logicalSw[4].func = LS_FUNC_AND;
  const SwitchRef ls5 = SwitchRef_(SWITCH_TYPE_LOGICAL, 4);
  EXPECT_EQ(ls5, edit(EVT_UP, SwitchRef_(SWITCH_TYPE_LOGICAL, 0)));
  EXPECT_EQ(ls5, edit(EVT_DOWN, SwitchRef_(SWITCH_TYPE_LOGICAL, 9)));

  // from NONE down to the inverted ones, and back
  SwitchRef swtch = edit(EVT_DOWN, SwitchRef{});
  EXPECT_TRUE(swtch.isInverted());
  EXPECT_TRUE(isSwitchAvailableInMixes(swtch));
  EXPECT_EQ(SwitchRef{}, edit(EVT_UP, swtch));
}

TEST_F(RefEditTest, Popup)
{
  const event_t enter = EVT_KEY_LONG(KEY_ENTER);
  SourceRef source = SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MIN);
  ASSERT_EQ(source, edit(enter, source));
  onSourceLongEnterPress(STR_MENU_MAX);
  source = edit(0, source);
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX), source);
  popupMenuItemsCount = 0;
  edit(enter, source);
  onSourceLongEnterPress(STR_MENU_INVERT);
  source = edit(0, source);
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX, SOURCE_FLAG_INVERTED), source);
  // only once
  EXPECT_EQ(source, edit(0, source));
  EXPECT_EQ(0, checkIncDec_Ret);

  // a number becomes a source, and a number again
  ValueOrSource value = vosNumber(42);
  popupMenuItemsCount = 0;
  EXPECT_EQ(value, checkIncDecValueOrSource(enter, value, -100, 100, EE_MODEL));
  onSourceLongEnterPress(STR_MENU_STICKS);
  value = checkIncDecValueOrSource(0, value, -100, 100, EE_MODEL);
  EXPECT_EQ(vosSource(SourceRef_(SOURCE_TYPE_STICK, 0)), value);
  popupMenuItemsCount = 0;
  checkIncDecValueOrSource(enter, value, -100, 100, EE_MODEL);
  onSourceLongEnterPress(STR_CONSTANT);
  value = checkIncDecValueOrSource(0, value, -100, 100, EE_MODEL);
  EXPECT_EQ(vosNumber(0), value);
  EXPECT_EQ(1, checkIncDec_Ret);
}

#endif

// ---- Pickers on the colour radios ----

#if defined(COLORLCD)

#include "mainwindow.h"
#include "menu.h"
#include "sourcechoice.h"
#include "switchchoice.h"

// Lists what a picker offers and chooses one of them, as the menu does
template <class Picker>
class TestPicker : public Picker
{
 public:
  using Picker::Picker;
  using Picker::getLabelText;
  using Picker::inverted;
  using Picker::isValueAvailable;
  using Picker::onLongPress;
  using Picker::openMenu;
  using Picker::setValue;
  using Picker::textHandler;

  std::vector<std::string> offered()
  {
    std::vector<std::string> names;
    for (int i = this->getMin(); i <= this->getMax(); i++)
      if (isValueAvailable(inverted ? -i : i)) names.push_back(textHandler(i));
    return names;
  }
  bool choose(const std::string& name)
  {
    for (int i = this->getMin(); i <= this->getMax(); i++) {
      if (isValueAvailable(inverted ? -i : i) && textHandler(i) == name) {
        setValue(i);
        return true;
      }
    }
    return false;
  }
};

TEST(RefPicker, Source)
{
  MODEL_RESET();
  SourceRef source = SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX, SOURCE_FLAG_INVERTED);
  auto picker = new TestPicker<SourceChoice>(
      MainWindow::instance(), rect_t{}, [&]() { return source; },
      [&](const SourceRef& newValue) { source = newValue; }, true);
  EXPECT_EQ(getSourceString(source), picker->getLabelText());

  // the menu opens on the inverted sources, and keeps them inverted
  picker->openMenu();
  auto names = picker->offered();
  EXPECT_EQ(getSourceString(SourceRef{}), names.front());
  SourceRef min = SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MIN, SOURCE_FLAG_INVERTED);
  EXPECT_TRUE(picker->choose(getSourceString(min)));
  EXPECT_EQ(min, source);
  Window::topWindow()->closeWindow();

  // long press inverts
  picker->onLongPress();
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MIN), source);

  picker->setAvailableHandler(isSourceAvailableForBacklightOrVolume);
  picker->openMenu();
  EXPECT_FALSE(picker->choose(getSourceString(SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX))));
  EXPECT_TRUE(picker->choose(getSourceString(SourceRef{})));
  EXPECT_TRUE(source.isNone());
  Window::topWindow()->closeWindow();
  picker->closeWindow();
}

// A model of another radio can have a source that this one does not have
TEST(RefPicker, MissingSource)
{
  MODEL_RESET();
  const SourceRef missing = SourceRef_(SOURCE_TYPE_RADIO, RADIO_SOURCE_COUNT);
  ASSERT_FALSE(isSourceRefInRange(missing));
  SourceRef source = missing;
  auto picker = new TestPicker<SourceChoice>(
      MainWindow::instance(), rect_t{}, [&]() { return source; },
      [&](const SourceRef& newValue) { source = newValue; }, true);

  // opening and closing the menu changes nothing
  picker->openMenu();
  Window::topWindow()->closeWindow();
  EXPECT_EQ(missing, source);

  picker->openMenu();
  const SourceRef max = SourceRef_(SOURCE_TYPE_CONSTANT, CONSTANT_MAX);
  EXPECT_TRUE(picker->choose(getSourceString(max)));
  EXPECT_EQ(max, source);
  Window::topWindow()->closeWindow();
  picker->closeWindow();
}

TEST(RefPicker, Switch)
{
  MODEL_RESET();
  g_model.logicalSw[4].func = LS_FUNC_AND;
  SwitchRef swtch = {};
  auto picker = new TestPicker<SwitchChoice>(
      MainWindow::instance(), rect_t{}, [&]() { return swtch; },
      [&](const SwitchRef& newValue) { swtch = newValue; });

  picker->openMenu();
  const SwitchRef ls5 = SwitchRef_(SWITCH_TYPE_LOGICAL, 4);
  EXPECT_FALSE(picker->choose(getSwitchPositionName(SwitchRef_(SWITCH_TYPE_LOGICAL, 3))));
  EXPECT_FALSE(picker->choose(getSwitchPositionName(SwitchRef_(SWITCH_TYPE_STATE, STATE_ON))));
  EXPECT_TRUE(picker->choose(getSwitchPositionName(ls5)));
  EXPECT_EQ(ls5, swtch);
  Window::topWindow()->closeWindow();

  picker->onLongPress();
  EXPECT_EQ(SwitchRef_(SWITCH_TYPE_LOGICAL, 4, SWITCH_FLAG_INVERTED), swtch);
  EXPECT_EQ(getSwitchPositionName(swtch), picker->getLabelText());
  picker->closeWindow();
  MODEL_RESET();
}

#endif
