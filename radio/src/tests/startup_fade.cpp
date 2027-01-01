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

// After a boot or a model load (#5976), a model whose flight modes are
// selected through logical switches must start straight in the flight mode
// its switches select: no detour through other modes, no fade, and outputs
// that don't move in the first cycles. While the mixer primes, it produces
// no outputs at all, and the startup special functions still run. A flight
// reset in flight must not move any output either.
//
// E-Soar Plus 3.1: Landing (FM3, 0.3 s fades) is L27 = CH17 < 100%, CH17
// follows the throttle stick (crow); Cruise (FM4) is L41, from SA. Before
// the fix, L27 saw CH17 from before the load (0 at boot) and the model went
// Thermal -> Landing -> Cruise, with overlapping fades.

#include <fstream>
#include <sstream>
#include <string>

#include "gtests.h"
#include "customfn.h"
#include "expos.h"
#include "mixes.h"
#include "hal/adc_driver.h"
#include "input_mapping.h"
#include "location.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_tree_walker.h"

#if defined(COLORLCD)

void loadCurves();

static bool loadModelFile(const char* name)
{
  std::ifstream f(std::string(TESTS_PATH) + "/mixer_models/" + name);
  if (!f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  std::string text = ss.str();

  // as readModelYaml(): the arena sections grow while parsing
  modelArenaInit();
  memset(&g_model, 0, sizeof(g_model));
  inputNameIndexReset();
  g_model.clearUserData();
  // GVars not set in a flight mode follow FM0
  g_modelArena.ensureSectionCapacity(ARENA_FLIGHT_MODES, MAX_FLIGHT_MODES);
  g_modelArena.ensureSectionCapacity(ARENA_GVAR_DATA, MAX_GVARS);
  g_modelArena.ensureSectionCapacity(ARENA_GVAR_VALUES,
                                     MAX_FLIGHT_MODES * MAX_GVARS);
  for (int p = 1; p < getFlightModeCount(); p++)
    for (int i = 0; i < getGVarCount(); i++) GVAR_VALUE(i, p) = GVAR_MAX + 1;
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
  YamlParser yp;
  yp.init(YamlTreeWalker::get_parser_calls(), &tree);
  yp.parse(text.c_str(), text.size());

  // as postModelLoad()
  updateMixCount();
  updateExpoCount();
  loadCurves();
  flightReset(false);
  customFunctionsReset();
  logicalSwitchesInit(false);
  return true;
}

// -1 without a "Thr" stick (surface radios)
static int throttleInput()
{
  for (int i = 0; i < adcGetMaxInputs(ADC_INPUT_MAIN); i++)
    if (!strcmp(getMainControlLabel(i), "Thr"))
      return inputMappingConvertMode(i);
  return -1;
}

static void setThrottle(int percent)
{
  anaSetFiltered(throttleInput(), percent * RESX / 100);
}

// All sticks but the throttle centred
static void centerSticks()
{
  for (int i = 0; i < adcGetMaxInputs(ADC_INPUT_MAIN); i++)
    if (strcmp(getMainControlLabel(i), "Thr"))
      anaSetFiltered(inputMappingConvertMode(i), 0);
}

// A startup special function (SWSRC_ONE): sets Timer3 to 42 s. Timers only
// run in doMixerPeriodicUpdates(), not called here: nothing else moves it.
static void addStartupFunction()
{
  CustomFunctionData* cfn = customFnAllocAt(MAX_SPECIAL_FUNCTIONS - 1);
  cfn->swtch = SwitchRef_(SWITCH_TYPE_ONE, 0);
  cfn->func = FUNC_SET_TIMER;
  cfn->all.param = 2;  // Timer3
  cfn->all.val.value = 42;
  cfn->active = true;
  timersStates[2].val = 0;
}

// Runs the mixer every periodMs for durationMs, as the mixer task does: the
// first cycle sees a 10ms tick (stale lastTMR), nothing is sent while
// evalMixes() primes, and s_mixer_first_run_done is set after the first
// cycle with outputs. Checks that priming leaves channelOutputs alone and
// ends within 3 cycles, that the flight mode never leaves expectedFm once
// there are outputs, and that the first outputs are those of the last cycle.
static void runAndCheck(const char* what, uint8_t expectedFm,
                        int periodMs = 3, int durationMs = 600)
{
  std::ostringstream trace;
  int16_t first[MAX_OUTPUT_CHANNELS];
  int primingCycles = 0;
  int lastFm = -1;
  bool started = false, left = false, touched = false;

  for (int ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++)
    channelOutputs[ch] = 1000 + ch;  // what the modules last got

  for (int ms = 0; ms < durationMs; ms += periodMs) {
    uint8_t tick10ms = ms == 0 ? 1 : (ms + periodMs) / 10 - ms / 10;
    g_tmr10ms += tick10ms;
    if (started && (ms + periodMs) / 100 != ms / 100)
      logicalSwitchesTimerTick();

    if (!evalMixes(tick10ms)) {
      EXPECT_FALSE(started) << what << ": primed again at " << ms << " ms";
      primingCycles++;
      for (int ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++)
        if (channelOutputs[ch] != 1000 + ch) touched = true;
      continue;
    }
    if (!started) memcpy(first, channelOutputs, sizeof(first));
    started = true;
    s_mixer_first_run_done = true;

    int fm = mixerCurrentFlightMode;
    if (fm != expectedFm) left = true;
    if (fm != lastFm) {
      trace << " " << ms + periodMs << "ms:FM" << fm;
      lastFm = fm;
    }
  }

  EXPECT_TRUE(started) << what << ": no outputs";
  EXPECT_LE(primingCycles, 3) << what;
  EXPECT_FALSE(touched) << what << ": outputs written while priming";
  EXPECT_FALSE(left) << what << ": flight modes" << trace.str();
  for (int ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++)
    EXPECT_EQ(first[ch], channelOutputs[ch])
        << what << ": CH" << ch + 1 << " moved after the first output";
  EXPECT_EQ(timersStates[2].val, 42)
      << what << ": startup special function missed";
}

static void coldStart(int sa, const char* model = "esoarplus310.yml")
{
  // before any reset: a skipped test leaves the radio settings alone
  if (throttleInput() < 0) GTEST_SKIP() << "no Thr stick";
  SYSTEM_RESET();
  MODEL_RESET();
  MIXER_RESET();  // ex_chans all 0, as at boot
  lastFlightMode = 255;
  g_tmr10ms = 100000;
  simuSetSwitch(0, sa);
  setThrottle(100);  // crow off
  ASSERT_TRUE(loadModelFile(model));
  addStartupFunction();
}

// coldStart() skipping or failing only returns from coldStart()
#define COLD_START(sa, ...)                                           \
  coldStart(sa, ##__VA_ARGS__);                                       \
  if (::testing::Test::IsSkipped() || ::testing::Test::HasFatalFailure()) \
  return

// Cruise is SA in the middle: not on radios with a 2-position SA (PL18)
#define SKIP_WITHOUT_3POS_SA()                 \
  if (g_model.getSwitchType(0) != SWITCH_3POS) \
  GTEST_SKIP() << "SA is not a 3-position switch"

TEST(StartupFade, bootInCruise)
{
  COLD_START(0);  // SA mid
  SKIP_WITHOUT_3POS_SA();
  runAndCheck("boot in Cruise", 4);
}

TEST(StartupFade, bootInThermal)
{
  COLD_START(1);  // SA down
  runAndCheck("boot in Thermal", 0);
}

TEST(StartupFade, bootInSpeed)
{
  COLD_START(-1);  // SA up
  runAndCheck("boot in Speed", 5);
}

// E-Soar Plus 3.1, X-tail variant as Mike Shellim set it up on a TX16S:
// camber and crow preset, Thermal fading in over 2 s and out over 3 s.
// Before the fix, the detour at boot (Thermal -> Landing -> Cruise) faded
// Thermal out over 3 s.
//
// Sticks centred: a special function sets GV8 (aileron differential) from
// CH14, and the GV8 saved in the model differs. Special functions run after
// the mixing, so with the aileron off centre CH1 moves once after the first
// output, on any firmware: priming doesn't run special functions.
TEST(StartupFade, xTailBootInCruise)
{
  COLD_START(0, "esoarplus310x.yml");  // SA mid
  SKIP_WITHOUT_3POS_SA();
  centerSticks();
  runAndCheck("X-tail boot in Cruise", 4);
}

TEST(StartupFade, xTailBootInThermal)
{
  COLD_START(1, "esoarplus310x.yml");  // SA down
  centerSticks();
  runAndCheck("X-tail boot in Thermal", 0);
}

TEST(StartupFade, modelChangeInCruise)
{
  // another model ran before: its channels are left in ex_chans
  COLD_START(0);
  SKIP_WITHOUT_3POS_SA();
  ASSERT_TRUE(loadModelFile("f3f.yml"));
  setThrottle(-100);
  for (int k = 0; k < 100; k++) {
    g_tmr10ms += 1;
    evalMixes(1);
  }
  setThrottle(100);
  ASSERT_TRUE(loadModelFile("esoarplus310.yml"));
  addStartupFunction();
  runAndCheck("model change in Cruise", 4);
}

TEST(StartupFade, flightResetInCruise)
{
  // flying in Cruise
  COLD_START(0);
  SKIP_WITHOUT_3POS_SA();
  runAndCheck("boot in Cruise", 4);
  int16_t steady[MAX_OUTPUT_CHANNELS];
  memcpy(steady, channelOutputs, sizeof(steady));

  // the logical switches restart false: before priming, the flight mode
  // dropped to Thermal until their next evaluation, outputs included
  flightReset(false);

  // no stale tick here: the mixer task keeps its 10 ms rhythm
  std::ostringstream moved;
  int primingCycles = 0, movedCycles = 0;
  for (int ms = 0; ms < 300; ms += 3) {
    uint8_t tick10ms = (ms + 3) / 10 - ms / 10;
    g_tmr10ms += tick10ms;
    if (!evalMixes(tick10ms)) {
      primingCycles++;
      continue;
    }
    s_mixer_first_run_done = true;
    if ((ms + 3) / 100 != ms / 100) logicalSwitchesTimerTick();

    bool off = mixerCurrentFlightMode != 4;
    for (int ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++)
      if (channelOutputs[ch] != steady[ch]) off = true;
    if (off && movedCycles++ < 3) {
      moved << " " << ms + 3 << "ms:FM" << (int)mixerCurrentFlightMode;
      for (int ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++)
        if (channelOutputs[ch] != steady[ch])
          moved << ",CH" << ch + 1 << "=" << channelOutputs[ch];
    }
  }
  EXPECT_LE(primingCycles, 3);
  EXPECT_EQ(movedCycles, 0) << "flight reset: outputs off Cruise in "
                            << movedCycles << " cycles:" << moved.str();
}

// One 3 ms mixer cycle at time ms, as the mixer task runs it
static bool mixerCycle(int& ms)
{
  uint8_t tick10ms = (ms + 3) / 10 - ms / 10;
  g_tmr10ms += tick10ms;
  bool outputs = evalMixes(tick10ms);
  if (outputs) {
    s_mixer_first_run_done = true;  // doMixerPeriodicUpdates()
    if ((ms + 3) / 100 != ms / 100) logicalSwitchesTimerTick();
  }
  ms += 3;
  return outputs;
}

// The startup special functions (SWSRC_ONE) run again after a flight reset,
// wherever the reset falls between two 10 ms ticks: SWSRC_ONE only lasts
// until the first cycle with outputs, and special functions only run on a
// 10 ms tick.
TEST(StartupFade, flightResetRunsStartupFunctions)
{
  for (int shift = 0; shift < 4; shift++) {
    COLD_START(1);  // Thermal: any SA
    runAndCheck("boot in Thermal", 0);
    int ms = 600;  // where runAndCheck() stopped
    for (int k = 0; k < shift; k++) mixerCycle(ms);
    int resetAt = ms % 10;

    timersStates[2].val = 0;
    flightReset(false);
    for (int k = 0; k < 20; k++) mixerCycle(ms);
    EXPECT_EQ(timersStates[2].val, 42)
        << "flight reset " << resetAt
        << " ms after a 10 ms tick: startup special function missed";
  }
}

#endif
