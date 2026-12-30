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

// The split radio and an EdgeTX without a split do the same

#include "tests/rtif_ui/compare_models.h"
#include "tests/rtif_ui/reference.h"

// ---- The comparison itself

TEST(Reference, TwoRunsAreEqual)
{
  UiProgram ui;  // only for its directory
  uint32_t traces[2];
  std::vector<int16_t> channels[2];
  for (int run = 0; run < 2; run++) {
    Reference reference;
    reference.start(ui.dir());
    reference.calls.push_back(testCall(TestCall::START_MIXER));
    StepIn in = inputsAtRest();
    for (int ms = 0; ms < 15000; ms++) {
      if (ms > 7000) in.analogs[0] = 1000 + ms / 7 % 2000;
      reference.step(in);
      channels[run].push_back(reference.out.channels[0]);
    }
    EXPECT_TRUE(reference.out.pulses);
    traces[run] = reference.out.trace;
  }
  EXPECT_EQ(traces[0], traces[1]);
  EXPECT_EQ(channels[0], channels[1]);
  EXPECT_NE(channels[0].front(), channels[0].back());
}

TEST_F(UiCompare, FindsAChangedWeight)
{
  ASSERT_NO_FATAL_FAILURE(startBoth());
  startComparison();
  in.analogs[0] = 3000;
  runInputs(3000);
  EXPECT_TRUE(comparing);
  comparing = false;
  edit([] { g_model.mixData[0].weight = makeSourceNumVal(50); });
  reference.calls.clear();
  ui.run(1000);
  EXPECT_NE(differences(rtHostOut, reference.out).find("CH1:"),
            std::string::npos);
  EXPECT_EQ(differences(rtHostOut, reference.out).find("CH2:"),
            std::string::npos);
}

// ---- Channels, logical switches and timers after each step

struct UiCompareModels : public UiCompare {
  static constexpr int PARTS = 4;  // tests for one kind of models

  void compareModels(const std::vector<std::string>& files, uint32_t time)
  {
    ASSERT_NO_FATAL_FAILURE(startBoth());
    sameMixerRuns = true;
    uint32_t seed = 1;
    for (const std::string& file : files) {
      in = inputsAtRest();
      applyInputs();
      ui.run(500);
      ASSERT_NO_FATAL_FAILURE(selectBoth(file.c_str()));
      const std::string name(g_model.name, LEN_MODEL_NAME);
      SCOPED_TRACE(name.c_str());
      startComparison();
      Movements movements(seed++);
      for (uint32_t i = 0; i < time && comparing; i++) {
        movements.step(in);
        if (g_model.telemetrySensors[0].isAvailable() && i % 150 == 0)
          receiveSensors(i);
        runInputs(1);
      }
      EXPECT_GE(compared, time);
      comparing = false;
    }
  }

  // Values for the first sensors of this model. Now and then nothing comes.
  void receiveSensors(uint32_t time)
  {
    if (time % 20000 > 14000) return;
    auto value = [this](int sensor, int unit, int number) {
      TestCall call = testCall(TestCall::TELEM_VALUE, sensor, unit);
      call.value = number;
      callBoth(call);
    };
    callBoth(testCall(TestCall::TELEM_RSSI, 0, 0, 80));
    value(0, 0, (time / 50) % 300 - 100);
    for (int cell = 0; cell < 3; cell++)
      value(1, 1, 3 << 24 | cell << 16 | (420 - (time / 500 + cell) % 90));
    value(2, 2, 48000000 + time * 10);
    value(2, 3, 11000000 - time * 7);
    TestCall text = testCall(TestCall::TELEM_TEXT, 3);
    snprintf(text.text, sizeof(text.text), "text %u", (unsigned)time / 3000);
    callBoth(text);
  }
};

struct UiCompareParts : public UiCompareModels,
                        public testing::WithParamInterface<int> {
};

TEST_P(UiCompareParts, Special)
{
  prepare();
  const std::vector<std::string> files = writeSpecialModels();
  ASSERT_EQ(files.size(), (size_t)PARTS);
  compareModels({files[GetParam()]}, 60000);
}

TEST_P(UiCompareParts, Random)
{
  constexpr int COUNT = 20 / PARTS;
  prepare();
  compareModels(writeRandomModels(1 + COUNT * GetParam(), COUNT), 10000);
}

TEST_P(UiCompareParts, UnitTests)
{
  const std::string command = referencePath() + " " + ui.dir() + " --models";
  ASSERT_EQ(system((command + " >/dev/null").c_str()), 0);
  std::vector<std::string> files;
  for (int i = 101 + GetParam();; i += PARTS) {
    const std::string file = "model" + std::to_string(i) + ".yml";
    if (ui.modelFile(file.c_str()).empty()) break;
    files.push_back(file);
  }
  EXPECT_GT(files.size(), 5u);
  compareModels(files, 3000);
}

INSTANTIATE_TEST_SUITE_P(, UiCompareParts,
                         testing::Range(0, UiCompareModels::PARTS));

// ---- Sounds

static int switchDown(int sw) { return SWSRC_FIRST_SWITCH + 3 * sw + 2; }

static void addFunction(int swtch, Functions func, int value, int repeat = 0,
                        const char* file = nullptr)
{
  CustomFunctionData* cfn = g_model.customFn;
  while (cfn->swtch) cfn++;
  cfn->swtch = swtch;
  cfn->func = func;
  cfn->active = 1;
  cfn->repeat = repeat;
  if (file)
    memcpy(cfn->play.name, file, strlen(file));
  else
    cfn->all.val = value;
}

static std::string writeSoundModel()
{
  setBasicModel();
  addFunction(switchDown(0), FUNC_PLAY_SOUND, 0);
  addFunction(switchDown(0), FUNC_PLAY_VALUE, MIXSRC_FIRST_STICK);
  addFunction(switchDown(1), FUNC_PLAY_TRACK, 0, 1, "track");
  addFunction(switchDown(2), FUNC_PLAY_VALUE, MIXSRC_FIRST_CH + 1, 2);
  addFunction(switchDown(3), FUNC_PLAY_SOUND, 3, 1);
  addFunction(SWSRC_FIRST_LOGICAL_SWITCH, FUNC_PLAY_SOUND, 2);
  g_model.logicalSw[0].func = LS_FUNC_VPOS;
  g_model.logicalSw[0].v1 = MIXSRC_FIRST_STICK + 1;
  for (int i = 0; i < TIMERS; i++) {
    TimerData& timer = g_model.timers[i];
    timer.mode = TMRMODE_ON;
    timer.swtch = -(SWSRC_FIRST_SWITCH + 3 * 4);  // it is not up
    timer.start = 12 + 4 * i;
    timer.countdownBeep = i ? COUNTDOWN_BEEPS : COUNTDOWN_VOICE;
    timer.countdownStart = i - 1;
    timer.minuteBeep = 1;
  }
  return writeModelFile("sounds");
}

struct UiCompareSounds : public UiCompare {
  void startLog()
  {
    soundLog = {true, {}, {}};
    ui.run(1);  // takes what waits in the queue
    soundLog = {true, {}, {}};
    reference.sounds = {};
  }

  void expectSameSounds(size_t events, size_t others)
  {
    EXPECT_EQ(soundLog.events, reference.sounds.events);
    EXPECT_EQ(soundLog.others, reference.sounds.others);
    EXPECT_GE(soundLog.events.size(), events);
    EXPECT_GE(soundLog.others.size(), others);
  }

  void receiveRssi(int value, int seconds)
  {
    for (int i = 0; i < 2 * seconds; i++) {
      callBoth(testCall(TestCall::TELEM_RSSI, 0, 0, value));
      ui.run(500);
    }
  }
};

TEST_F(UiCompareSounds, SameOrderAndContent)
{
  prepare();
  const std::string file = writeSoundModel();
  ASSERT_NO_FATAL_FAILURE(startBoth());
  ASSERT_NO_FATAL_FAILURE(selectBoth(file.c_str()));
  startComparison();
  ui.run(3000);  // no automatic sounds directly after a start

  startLog();
  Movements movements(1);
  for (int i = 0; i < 25000; i++) {
    movements.step(in);
    runInputs(1);
  }
  in = inputsAtRest();
  runInputs(500);
  expectSameSounds(20, 50);

  // The radio looks at these each second or each 10 s, not in the same moment
  // as the reference. So nothing else happens meanwhile.
  startLog();
  receiveRssi(80, 3);
  receiveRssi(44, 3);
  receiveRssi(30, 12);
  expectSameSounds(2, 0);
  startLog();
  g_eeGeneral.vBatWarn = in.battery + 5;
  storageDirty(EE_GENERAL);
  reference.calls.push_back(testCall(TestCall::SET_BYTE, rtif::TARGET_RADIO,
                                     g_eeGeneral.vBatWarn,
                                     offsetof(RadioData, vBatWarn)));
  ui.run(11000);
  ASSERT_FALSE(soundLog.events.empty());
  ASSERT_FALSE(reference.sounds.events.empty());
  EXPECT_EQ(soundLog.events[0], reference.sounds.events[0]);
  EXPECT_TRUE(comparing);
}

// ---- Frames for the modules

struct UiCompareRf : public UiCompare {
  struct Frames {
    uint32_t last[STEP_MODULES];  // StepModule::frames
    uint32_t count[STEP_MODULES];
    uint32_t gapMs[STEP_MODULES];  // since the last frame
    uint32_t maxGapMs[STEP_MODULES];

    void step(const StepOut& out)
    {
      for (int i = 0; i < STEP_MODULES; i++) {
        const uint32_t sent = out.modules[i].frames - last[i];
        last[i] = out.modules[i].frames;
        count[i] += sent;
        gapMs[i] = sent ? 0 : gapMs[i] + 1;
        maxGapMs[i] = std::max(maxGapMs[i], gapMs[i]);
      }
    }
    void clear()
    {
      for (int i = 0; i < STEP_MODULES; i++) count[i] = maxGapMs[i] = 0;
    }
  };
  Frames split = {};
  Frames whole = {};

  // Both modules in use
  static void setRfModel()
  {
    setBasicModel();
    ModuleData& internal = g_model.moduleData[INTERNAL_MODULE];
    internal.type = MODULE_TYPE_MULTIMODULE;
    internal.channelsCount = 8;
    internal.failsafeMode = FAILSAFE_HOLD;
    g_model.moduleData[EXTERNAL_MODULE].type = MODULE_TYPE_CROSSFIRE;
    g_model.moduleData[EXTERNAL_MODULE].channelsCount = 8;
  }

  void start(const std::string& file)
  {
    ASSERT_NO_FATAL_FAILURE(startBoth());
    afterStep = [this] {
      split.step(rtHostOut);
      whole.step(reference.out);
    };
    ASSERT_NO_FATAL_FAILURE(selectBoth(file.c_str()));
    ui.run(1000);
    for (int i = 0; i < STEP_MODULES; i++) {
      EXPECT_GT(split.last[i], 100u) << "module " << i;
      EXPECT_GT(whole.last[i], 100u) << "module " << i;
    }
  }
};

TEST_F(UiCompareRf, Edits)
{
  prepare();
  setRfModel();
  ASSERT_NO_FATAL_FAILURE(start(writeModelFile("rf")));
  startComparison();
  const std::pair<const char*, std::function<void()>> edits[] = {
      {"weight", [] { g_model.mixData[0].weight = makeSourceNumVal(50); }},
      {"input", [] { g_model.expoData[1].offset = makeSourceNumVal(20); }},
      {"limit", [] { g_model.limitData[2].max = makeLimitNumVal(-300); }},
      {"logical switch",
       [] {
         g_model.logicalSw[3].func = LS_FUNC_VPOS;
         g_model.logicalSw[3].v1 = MIXSRC_FIRST_STICK;
       }},
      {"flight mode", [] { g_model.flightModeData[1].swtch = switchDown(0); }},
      {"curve",
       [] {
         g_model.points[2] = 40;
         g_model.mixData[1].curve.type = CURVE_REF_CUSTOM;
         g_model.mixData[1].curve.value = makeSourceNumVal(1);
       }},
      {"function",
       [] { addFunction(switchDown(1), FUNC_OVERRIDE_CHANNEL, 30); }},
      {"timer",
       [] {
         g_model.timers[0].mode = TMRMODE_ON;
         g_model.timers[0].swtch = switchDown(2);
       }},
      {"failsafe",
       [] {
         g_model.moduleData[INTERNAL_MODULE].failsafeMode = FAILSAFE_NOPULSES;
       }},
      {"channels",
       [] { g_model.moduleData[INTERNAL_MODULE].channelsStart = 4; }},
      {"protocol",
       [] { g_model.moduleData[INTERNAL_MODULE].multi.rfProtocol = 5; }},
      {"another module",
       [] {
         g_model.moduleData[EXTERNAL_MODULE].type = MODULE_TYPE_MULTIMODULE;
       }},
      {"module off",
       [] { g_model.moduleData[INTERNAL_MODULE].type = MODULE_TYPE_NONE; }},
  };
  Movements movements(1);
  for (const auto& [name, change] : edits) {
    SCOPED_TRACE(name);
    in = inputsAtRest();
    runInputs(500);
    EXPECT_TRUE(comparing);
    comparing = false;
    split.clear();
    whole.clear();
    edit(change);
    ui.run(1000);
    // The new timer counts from the moment at which the edit arrives
    if (!strcmp(name, "timer")) callBoth(testCall(TestCall::RESTART));
    const bool off = !strcmp(name, "module off");
    if (off) split.count[INTERNAL_MODULE] = whole.count[INTERNAL_MODULE] = 0;
    ui.run(500);
    comparing = true;
    ui.run(500);
    for (int i = 0; i < STEP_MODULES; i++) {
      EXPECT_LE(split.maxGapMs[i], whole.maxGapMs[i]) << "module " << i;
      EXPECT_EQ(split.count[i], whole.count[i]) << "module " << i;
    }
    if (off) EXPECT_EQ(split.count[INTERNAL_MODULE], 0u);
    for (int i = 0; i < 1000 && comparing; i++) {
      movements.step(in);
      runInputs(1);
    }
  }
  expectEqualImages();
}

// ---- Model switch

struct UiCompareSwitch : public UiCompareRf {
  // Two models with modules, sensors and values that the radio changes
  std::vector<std::string> writeModels()
  {
    std::vector<std::string> files;
    for (int n = 0; n < 2; n++) {
      setRfModel();
      for (int i = 0; i < 4; i++) {
        g_model.flightModeData[0].trim[i].value = 10 * i - 20 * n;
        g_model.flightModeData[0].gvars[i] = 5 * i + 30 * n;
      }
      g_model.mixData[1].weight = makeSourceNumVal(MIXSRC_FIRST_GVAR + 1, true);
      addFunction(switchDown(3), FUNC_ADJUST_GVAR, 40 + n);
      g_model.customFn[0].all.param = 1;
      g_model.logicalSw[0].func = LS_FUNC_VPOS;  // on at rest
      g_model.logicalSw[0].v1 = MIXSRC_FIRST_STICK;
      g_model.logicalSw[0].v2 = -50;
      g_model.logicalSw[1].func = LS_FUNC_STICKY;
      g_model.logicalSw[1].v1 = switchDown(0);
      g_model.logicalSw[1].v2 = switchDown(1);
      g_model.logicalSw[1].lsPersist = 1;
      for (int i = 0; i < 2; i++) {
        g_model.timers[i].mode = TMRMODE_ON;
        g_model.timers[i].swtch = switchDown(2);  // stopped at rest
        g_model.timers[i].start = 100 * i;
        g_model.timers[i].persistent = i ? 0 : 2;
        g_model.timers[i].value = 500 * (n + 1);
      }
      TelemetrySensor& sensor = g_model.telemetrySensors[0];
      sensor.init("Num");
      sensor.id = 0x5100;
      TelemetrySensor& maximum = g_model.telemetrySensors[1];
      maximum.init("Max");
      maximum.type = TELEM_TYPE_CALCULATED;
      maximum.formula = TELEM_FORMULA_MAX;
      maximum.calc.sources[0] = 1;
      maximum.persistent = 1;
      maximum.persistentValue = 70 + n;
      for (int i = 0; i < switchGetMaxSwitches(); i++) {
        if (!switchIsCustomSwitch(i)) continue;
        g_model.cfsSetType(i, SWITCH_2POS);
        g_model.cfsSetStart(i, FS_START_PREVIOUS);
      }
      files.push_back(writeModelFile(n ? "second" : "first"));
    }
    return files;
  }

  void telemetry()
  {
    TestCall value = testCall(TestCall::TELEM_VALUE);
    value.value = 90;
    callBoth(testCall(TestCall::TELEM_RSSI, 0, 0, 80));
    callBoth(value);
  }

  // The inputs rest. Both do the same after it, without a restart.
  void switchModel(const std::string& file)
  {
    SCOPED_TRACE(file);
    comparing = false;
    split.clear();
    whole.clear();
    selectBoth(file.c_str());
    ui.run(1000);
    for (int i = 0; i < STEP_MODULES; i++) {
      std::cout << "without frames for module " << i << ": "
                << split.maxGapMs[i] << " ms, reference " << whole.maxGapMs[i]
                << " ms\n";
      // After SYNC_ACK, the UI waits for new states, and then starts RF: two
      // periods of its main loop of 50 ms, and the way of the messages
      EXPECT_LE(split.maxGapMs[i], whole.maxGapMs[i] + 2 * 50 + 30);
    }
    EXPECT_EQ(differences(rtHostOut, reference.out), "");
    expectEqualImages();
  }

  void moveFor(uint32_t time)
  {
    Movements movements(time);
    for (uint32_t i = 0; i < time && comparing; i++) {
      movements.step(in);
      runInputs(1);
    }
    EXPECT_TRUE(comparing);
    in = inputsAtRest();
    runInputs(500);
  }
};

TEST_F(UiCompareSwitch, SameStateAfterASwitch)
{
  prepare();
  const std::vector<std::string> files = writeModels();
  ASSERT_NO_FATAL_FAILURE(start(files[0]));
  EXPECT_EQ(rtHostOut.timers[0], 500);
  telemetry();
  ui.run(1000);
  EXPECT_EQ(differences(rtHostOut, reference.out), "");
  switchModel(files[1]);
  startComparison();
  moveFor(10000);
}

TEST_F(UiCompareSwitch, ThereAndBack)
{
  prepare();
  const std::vector<std::string> files = writeModels();
  ASSERT_NO_FATAL_FAILURE(start(files[0]));
  startComparison();
  const StepOut before = rtHostOut;
  in.trims = 2;
  runInputs(300);
  in.trims = 0;
  in.switches[0] = in.switches[2] = in.switches[3] = 2;
  in.switches[6] = 2;  // the first function switch
  runInputs(3500);
  in = inputsAtRest();
  runInputs(1000);
  EXPECT_TRUE(comparing);
  EXPECT_NE(rtHostOut.trim, before.trim);
  const int timer = rtHostOut.timers[0];
  EXPECT_NE(timer, before.timers[0]);
  EXPECT_NE(rtHostOut.logicalSwitches, before.logicalSwitches);
  const int trim = rtHostOut.trim;
  expectEqualImages();
  ModelData changed = g_model;
  EXPECT_EQ(changed.flightModeData[0].gvars[1], 40);
  EXPECT_NE(changed.cfsState(6), 0);

  switchModel(files[1]);
  EXPECT_NE(rtHostOut.trim, trim);
  switchModel(files[0]);
  EXPECT_EQ(rtHostOut.trim, trim);
  EXPECT_EQ(g_model.flightModeData[0].gvars[1], 40);
  EXPECT_EQ(g_model.cfsState(6), changed.cfsState(6));
  EXPECT_EQ(rtHostOut.timers[0], timer);
  startComparison();
  moveFor(10000);
}
