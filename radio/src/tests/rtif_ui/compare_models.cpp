/*
 * Copyright (C) EdgeTX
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

#include "tests/rtif_ui/compare_models.h"

#include <gtest/gtest.h>

#include "edgetx.h"
#include "hal/switch_driver.h"
#include "model_init.h"
#include "storage/sdcard_yaml.h"
#include "telemetry/telemetry_sensors.h"

// ---- Files

void setBasicModel()
{
  // Not setModelDefaults(), it needs the display
  memset(&g_model, 0, sizeof(g_model));
  g_model.clearUserData();
  setDefaultInputs();
  for (int i = 0; i < 4; i++) {
    g_model.mixData[i].destCh = i;
    g_model.mixData[i].srcRaw = MIXSRC_FIRST_INPUT + i;
    g_model.mixData[i].weight = makeSourceNumVal(100);
  }
  g_model.rfAlarms.warning = 45;
  g_model.rfAlarms.critical = 42;
  for (int fm = 1; fm < MAX_FLIGHT_MODES; fm++)
    for (int i = 0; i < MAX_GVARS; i++)
      g_model.flightModeData[fm].gvars[i] = GVAR_MAX + 1;
}

std::string writeModelFile(const std::string& name)
{
  static int number = 10;  // the list of the models takes only model<number>
  strncpy(g_model.name, name.c_str(), sizeof(g_model.name));
  const std::string file = "model" + std::to_string(number++) + ".yml";
  EXPECT_EQ(writeModelYaml(file.c_str()), nullptr);
  return file;
}

// ---- Random models

namespace
{

class RandomModel
{
 public:
  explicit RandomModel(uint32_t seed) : random_(seed)
  {
    fades_ = smallValues_ = pick(0, 1);
  }

  void fill()
  {
    setBasicModel();
    curves();
    flightModes();
    for (int i = 0; i < MAX_EXPOS; i++) input(g_model.expoData[i], i);
    for (int i = 0; i < MAX_MIXERS; i++) mix(g_model.mixData[i], i);
    smallValues_ = fades_;
    for (LimitData& limit : g_model.limitData) output(limit);
    for (LogicalSwitchData& ls : g_model.logicalSw) logicalSwitch(ls);
    for (int i = 0; i < MAX_SPECIAL_FUNCTIONS; i++)
      function(g_model.customFn[i]);
    for (TimerData& timer : g_model.timers) {
      timer.mode = pick(TMRMODE_ON, TMRMODE_MAX);
      timer.swtch = pick(0, 1) ? switchSource() : SWSRC_NONE;
      timer.start = pick(0, 1) ? pick(5, 40) : 0;
      timer.showElapsed = pick(0, 1);
    }
    g_model.thrTraceSrc = pick(0, 6);
    g_model.thrTrim = pick(0, 1);
    g_model.extendedTrims = pick(0, 1);
    g_model.trimInc = pick(-2, 2);
    g_model.jitterFilter = pick(0, 2);
    g_model.swashR = {(uint8_t)pick(0, SWASH_TYPE_MAX),
                      (uint8_t)pick(0, 100),
                      MIXSRC_FIRST_STICK,
                      MIXSRC_FIRST_STICK + 1,
                      MIXSRC_FIRST_STICK + 3,
                      (int8_t)percent(),
                      (int8_t)percent(),
                      (int8_t)percent()};
    joystick();
  }

 private:
  std::mt19937 random_;
  bool fades_;  // between flight modes
  // The sum of fading modes and the product of two lines can overflow
  bool smallValues_;
  int second_;  // how the second line of the channel is added

  int pick(int low, int high) { return low + random_() % (high - low + 1); }
  int percent() { return pick(-100, 100); }

  int switchSource()
  {
    int source;
    switch (pick(0, 5)) {
      case 0:
        source = SWSRC_FIRST_LOGICAL_SWITCH + pick(0, MAX_LOGICAL_SWITCHES - 1);
        break;
      case 1:
        source = SWSRC_FIRST_FLIGHT_MODE + pick(0, MAX_FLIGHT_MODES - 1);
        break;
      case 2:
        source = SWSRC_FIRST_TRIM + pick(0, 7);
        break;
      case 3:  // the second pot has 6 positions
        source = SWSRC_FIRST_MULTIPOS_SWITCH + XPOTS_MULTIPOS_COUNT +
                 pick(0, XPOTS_MULTIPOS_COUNT - 1);
        break;
      default:
        source = SWSRC_FIRST_SWITCH + pick(0, 3 * switchGetMaxSwitches() - 1);
    }
    return pick(0, 3) ? source : -source;
  }

  // The menus do not offer an input as source of an input line
  int source(bool ofInput = false)
  {
    const int ranges[][2] = {
        {MIXSRC_FIRST_INPUT, MIXSRC_LAST_INPUT},
        {MIXSRC_FIRST_STICK, MIXSRC_FIRST_STICK + 3},
        {MIXSRC_FIRST_POT, MIXSRC_FIRST_POT + 1},
        {MIXSRC_MAX, MIXSRC_MAX},
        {MIXSRC_FIRST_HELI, MIXSRC_LAST_HELI},
        {MIXSRC_FIRST_TRIM, MIXSRC_FIRST_TRIM + 3},
        {MIXSRC_FIRST_SWITCH, MIXSRC_FIRST_SWITCH + 5},
        {MIXSRC_FIRST_LOGICAL_SWITCH, MIXSRC_LAST_LOGICAL_SWITCH},
        {MIXSRC_FIRST_CH, MIXSRC_LAST_CH},
        {MIXSRC_FIRST_GVAR, MIXSRC_LAST_GVAR}};
    const auto& range = ranges[pick(ofInput, DIM(ranges) - 1)];
    const int source = pick(range[0], range[1]);
    return pick(0, 4) ? source : -source;
  }

  // A number, or a source
  uint16_t value(int low, int high)
  {
    if (smallValues_) return makeSourceNumVal(pick(low, high) / 5);
    if (pick(0, 3)) return makeSourceNumVal(pick(low, high));
    return makeSourceNumVal(source(), true);
  }

  uint16_t limitValue(int low, int high)
  {
    if (pick(0, 5)) return makeLimitNumVal(pick(low, high));
    return makeLimitNumVal(MIXSRC_FIRST_GVAR + pick(0, MAX_GVARS - 1), true);
  }

  uint16_t modes() { return pick(0, 2) ? 0 : pick(1, 510); }

  CurveRef curve()
  {
    CurveRef ref = {};
    ref.type = pick(CURVE_REF_DIFF, CURVE_REF_CUSTOM);
    if (ref.type == CURVE_REF_FUNC)
      ref.value = makeSourceNumVal(pick(0, 6));
    else if (ref.type == CURVE_REF_CUSTOM)
      ref.value = makeSourceNumVal(pick(-MAX_CURVES, MAX_CURVES));
    else
      ref.value = value(-100, 100);
    return ref;
  }

  void curves()
  {
    int8_t* point = g_model.points;
    for (int i = 0; i < MAX_CURVES; i++) {
      CurveHeader& curve = g_model.curves[i];
      const int points = pick(3, 9);
      curve.points = points - 5;
      curve.smooth = pick(0, 1);
      curve.type = pick(0, 1);
      for (int j = 0; j < points; j++) *point++ = percent();
      if (curve.type != CURVE_TYPE_CUSTOM) continue;
      for (int j = 1; j < points - 1; j++)
        *point++ = -100 + 200 * j / (points - 1) + pick(-5, 5);
    }
    ASSERT_LE(point - g_model.points, MAX_CURVE_POINTS);
  }

  void flightModes()
  {
    for (int fm = 0; fm < MAX_FLIGHT_MODES; fm++) {
      FlightModeData& data = g_model.flightModeData[fm];
      data.fadeIn = fades_ * pick(0, 20);
      data.fadeOut = fades_ * pick(0, 20);
      if (fm) data.swtch = switchSource();
      for (trim_t& trim : data.trim) {
        // Own trim, or the one of another mode, or an offset to it
        trim.mode = fm ? pick(0, 2 * MAX_FLIGHT_MODES - 1) : 0;
        trim.value = pick(-125, 125);
      }
      for (int i = 0; i < MAX_GVARS; i++)
        data.gvars[i] = !fm || pick(0, 1)
                            ? pick(-100, 100)
                            : GVAR_MAX + pick(1, MAX_FLIGHT_MODES - 1);
    }
  }

  void input(ExpoData& line, int i)
  {
    line.chn = i / 2;
    line.mode = pick(1, 3);
    line.srcRaw = pick(0, 3) ? MIXSRC_FIRST_STICK + pick(0, 3) : source(true);
    line.weight = value(-100, 100);
    line.offset = value(-100, 100);
    line.swtch = i % 2 ? SWSRC_NONE : switchSource();
    line.flightModes = modes();
    line.curve = curve();
  }

  void mix(MixData& line, int i)
  {
    line.destCh = i / 2;
    if (i % 2 == 0) second_ = pick(MLTPX_ADD, MLTPX_REPL);
    smallValues_ = fades_ || second_ == MLTPX_MUL;
    line.srcRaw = source();
    line.weight = value(-200, 200);
    line.offset = value(-100, 100);
    line.swtch = pick(0, 1) ? switchSource() : SWSRC_NONE;
    line.flightModes = modes();
    line.mltpx = i % 2 ? second_ : MLTPX_ADD;
    line.carryTrim = pick(0, 1);
    line.curve = curve();
    line.delayPrec = pick(0, 1);
    line.speedPrec = pick(0, 1);
    line.delayUp = pick(0, 2) ? 0 : pick(1, 20);
    line.delayDown = pick(0, 2) ? 0 : pick(1, 20);
    line.speedUp = pick(0, 2) ? 0 : pick(1, 20);
    line.speedDown = pick(0, 2) ? 0 : pick(1, 20);
  }

  void output(LimitData& limit)
  {
    limit.min = limitValue(-500, 0);  // plus -100 %
    limit.max = limitValue(-500, 500);
    limit.offset = limitValue(-300, 300);
    limit.ppmCenter = pick(-50, 50);
    limit.symetrical = pick(0, 1);
    limit.revert = pick(0, 1);
    limit.curve = pick(0, 2) ? 0 : pick(-MAX_CURVES, MAX_CURVES);
  }

  void logicalSwitch(LogicalSwitchData& ls)
  {
    ls.func = pick(LS_FUNC_VEQUAL, LS_FUNC_COUNT - 1);
    switch (lswFamily(ls.func)) {
      case LS_FAMILY_OFS:
        ls.v1 = source();
        ls.v2 = percent();
        break;
      case LS_FAMILY_COMP:
        ls.v1 = source();
        ls.v2 = source();
        break;
      case LS_FAMILY_TIMER:
        ls.v1 = pick(-128, -100);  // 0.1 s to 2.9 s
        ls.v2 = pick(-128, -100);
        break;
      case LS_FAMILY_EDGE:
        ls.v1 = switchSource();
        ls.v2 = pick(-128, -115);
        ls.v3 = pick(-1, 10);
        break;
      default:
        ls.v1 = switchSource();
        ls.v2 = switchSource();
    }
    ls.andsw = pick(0, 3) ? SWSRC_NONE : switchSource();
    ls.delay = pick(0, 2) ? 0 : pick(1, 20);
    ls.duration = pick(0, 2) ? 0 : pick(1, 20);
  }

  void function(CustomFunctionData& cfn)
  {
    cfn.swtch = switchSource();
    cfn.active = 1;
    switch (pick(0, 5)) {
      case 0:
        cfn.func = FUNC_OVERRIDE_CHANNEL;
        cfn.all.param = pick(0, MAX_OUTPUT_CHANNELS - 1);
        cfn.all.val = percent();
        break;
      case 1:
        cfn.func = FUNC_SET_TIMER;
        cfn.all.param = pick(0, MAX_TIMERS - 1);
        cfn.all.val = pick(0, 100);
        break;
      case 2:
        cfn.func = FUNC_RESET;
        cfn.all.val = pick(FUNC_RESET_TIMER1, FUNC_RESET_TIMER3);
        break;
      case 3:
        cfn.func = FUNC_PLAY_SOUND;
        cfn.all.val = pick(0, 5);
        cfn.repeat = pick(0, 3);
        break;
      default:
        cfn.func = FUNC_ADJUST_GVAR;
        cfn.all.param = pick(0, MAX_GVARS - 1);
        cfn.all.mode = pick(FUNC_ADJUST_GVAR_CONSTANT, FUNC_ADJUST_GVAR_INCDEC);
        if (cfn.all.mode == FUNC_ADJUST_GVAR_GVAR)
          cfn.all.val = pick(0, MAX_GVARS - 1);
        else if (cfn.all.mode == FUNC_ADJUST_GVAR_SOURCE ||
                 cfn.all.mode == FUNC_ADJUST_GVAR_SOURCERAW)
          cfn.all.val = abs(source());
        else
          cfn.all.val = pick(-20, 20);
    }
  }

  // A hat switch needs a channel with the normal limits
  void joystick()
  {
    g_model.usbJoystickExtMode = pick(0, 3) > 0;
    g_model.usbJoystickIfMode = pick(0, USBJOYS_LAST);
    g_model.usbJoystickCircularCut = pick(0, USBJOYS_CC_LAST);
    for (USBJoystickChData& ch : g_model.usbJoystickCh) {
      ch.mode = pick(0, USBJOYS_CH_LAST);
      ch.param = pick(0, ch.mode == USBJOYS_CH_BUTTON ? USBJOYS_BTN_MODE_LAST
                         : ch.mode == USBJOYS_CH_AXIS ? USBJOYS_AXIS_LAST
                                                      : USBJOYS_SIM_HAT - 1);
      ch.inversion = pick(0, 1);
      ch.btn_num = pick(0, USBJ_BUTTON_SIZE - 1);
      ch.switch_npos = pick(0, 7);
    }
    if (pick(0, 1)) {
      const int i = pick(0, 7);
      g_model.usbJoystickCh[i].mode = USBJOYS_CH_SIM;
      g_model.usbJoystickCh[i].param = USBJOYS_SIM_HAT;
      g_model.limitData[i].min = g_model.limitData[i].max = 0;  // +-100 %
    }
  }
};

}  // namespace

std::vector<std::string> writeRandomModels(int first, int count)
{
  std::vector<std::string> files;
  for (int i = first; i < first + count; i++) {
    RandomModel(i).fill();
    files.push_back(writeModelFile("random" + std::to_string(i)));
  }
  return files;
}

// ---- Special models

std::vector<std::string> writeSpecialModels()
{
  std::vector<std::string> files;
  auto gvarSource = [](int i) {
    return makeSourceNumVal(MIXSRC_FIRST_GVAR + i, true);
  };

  // Values outside the limits, links to other flight modes
  setBasicModel();
  for (int i = 0; i < 4; i++) {
    g_model.gvars[i].min = GVAR_MAX - 50;  // -50 to 50
    g_model.gvars[i].max = GVAR_MAX - 50;
    g_model.flightModeData[0].gvars[i] = i % 2 ? 90 : -90;
    g_model.flightModeData[1].gvars[i] = GVAR_MAX + 2;          // to mode 2
    g_model.flightModeData[2].gvars[i] = GVAR_MAX + 1 + i % 2;  // 0 or 3
    g_model.flightModeData[3].gvars[i] = 70;
    g_model.mixData[i].weight = gvarSource(i);
    g_model.expoData[i].weight = gvarSource((i + 1) % 4);
  }
  for (int fm = 1; fm <= 3; fm++)
    g_model.flightModeData[fm].swtch = SWSRC_FIRST_SWITCH + 3 * (fm - 1) + 2;
  files.push_back(writeModelFile("gvars"));

  // A line without a source between two others
  setBasicModel();
  g_model.mixData[1].srcRaw = MIXSRC_NONE;
  g_model.mixData[1].weight = makeSourceNumVal(100);
  files.push_back(writeModelFile("gap"));

  // Sources in the limits of the outputs
  setBasicModel();
  for (int i = 0; i < 4; i++) {
    g_model.limitData[i].min =
        makeLimitNumVal(-(MIXSRC_FIRST_POT + i % 2), true);
    g_model.limitData[i].max = makeLimitNumVal(MIXSRC_FIRST_STICK + i, true);
    g_model.limitData[i].offset = makeLimitNumVal(MIXSRC_FIRST_GVAR + i, true);
    g_model.flightModeData[0].gvars[i] = 20 * i - 30;
  }
  files.push_back(writeModelFile("limits"));

  // Sensors: 0 number, 1 cells, 2 position, 3 text, 4 sum with a global
  // variable, 5 lowest cell, 6 distance, 7 maximum that is kept
  setBasicModel();
  const struct {
    const char* label;
    uint8_t unit;
    uint8_t formula;
  } sensors[] = {{"Num", UNIT_RAW, 0},
                 {"Cels", UNIT_CELLS, 0},
                 {"GPS", UNIT_GPS, 0},
                 {"Text", UNIT_TEXT, 0},
                 {"Sum", UNIT_RAW, TELEM_FORMULA_ADD},
                 {"Low", UNIT_VOLTS, TELEM_FORMULA_CELL},
                 {"Dist", UNIT_DIST, TELEM_FORMULA_DIST},
                 {"Max", UNIT_RAW, TELEM_FORMULA_MAX}};
  for (size_t i = 0; i < DIM(sensors); i++) {
    TelemetrySensor& sensor = g_model.telemetrySensors[i];
    sensor.init(sensors[i].label, sensors[i].unit);
    if (i < 4) {
      sensor.id = 0x5100 + i;
      continue;
    }
    sensor.type = TELEM_TYPE_CALCULATED;
    sensor.formula = sensors[i].formula;
  }
  g_model.telemetrySensors[4].calc.sources[0] = 1;
  g_model.telemetrySensors[4].calc.sources[1] = TELEM_CALC_SRC_GV1;
  g_model.telemetrySensors[5].prec = 2;
  g_model.telemetrySensors[5].cell.source = 2;
  g_model.telemetrySensors[5].cell.index = TELEM_CELL_INDEX_LOWEST;
  g_model.telemetrySensors[6].dist.gps = 3;
  g_model.telemetrySensors[7].calc.sources[0] = 1;
  g_model.telemetrySensors[7].persistent = 1;
  g_model.flightModeData[0].gvars[0] = 25;
  for (int i = 0; i < 4; i++) {  // the calculated ones
    g_model.mixData[i].srcRaw = MIXSRC_FIRST_TELEM + 3 * (4 + i);
    g_model.logicalSw[i].func = LS_FUNC_VPOS;
    g_model.logicalSw[i].v1 = MIXSRC_FIRST_TELEM + 3 * (4 + i);
    g_model.logicalSw[i].v2 = 50;
  }
  files.push_back(writeModelFile("sensors"));
  return files;
}

// ---- Inputs

void Movements::step(StepIn& in)
{
  constexpr int MULTIPOS = 5;  // the second pot
  constexpr int COUNT = 6;     // of the switches and of the function switches
  for (int i = 0; i < (int)DIM(analogs_); i++) {
    Analog& a = analogs_[i];
    const int distance = a.target - in.analogs[i];
    if (a.target >= 0 && distance) {
      in.analogs[i] += std::max(-a.speed, std::min(a.speed, distance));
    } else if (a.target < 0 || !a.restMs--) {
      a.target = pick(0, 4) ? pick(0, 4095) : 4095 * pick(0, 1);
      a.speed = pick(1, 40);
      a.restMs = pick(0, 500);
    }
  }
  if (!multiposMs_--) {
    multiposMs_ = pick(200, 2000);
    in.analogs[MULTIPOS] = 4095 * pick(0, 5) / 5;
  }
  if (!switchMs_--) {
    switchMs_ = pick(20, 400);
    in.switches[pick(0, COUNT - 1)] = pick(0, 2);
  }
  if (!functionSwitchMs_--) {
    // Pressed or released
    uint8_t& position = in.switches[COUNT + pick(0, COUNT - 1)];
    position = position ? 0 : 2;
    functionSwitchMs_ = pick(50, 500);
  }
  if (!trimMs_--) {
    in.trims = in.trims ? 0 : 1u << pick(0, 7);
    trimMs_ = pick(20, 600);
  }
}
