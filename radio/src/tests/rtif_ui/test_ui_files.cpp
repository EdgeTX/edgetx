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

// An interruption or an error while the UI writes a file leaves the complete
// old file or the complete new one

#include <gtest/gtest.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>

#include "crc.h"
#include "edgetx.h"
#include "gui/colorlcd/model/model_select.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "sdcard.h"
#include "storage/modelslist.h"
#include "storage/sdcard_common.h"
#include "storage/sdcard_yaml.h"
#include "storage/storage.h"
#include "tests/rtif_ui/fake_rt.h"
#include "tests/rtif_ui/ui_program.h"

namespace fs = std::filesystem;

static const char FIRST[] = "model1.yml";
static const char SECOND[] = "model2.yml";

// -1: no error
static int readsUntilError = -1;

// Instead of the function of the C library, also for std::fstream
extern "C" ssize_t read(int fd, void* data, size_t size)
{
  if (readsUntilError >= 0 && !readsUntilError--) {
    errno = EIO;
    return -1;
  }
  return syscall(SYS_read, fd, data, size);
}

typedef std::chrono::steady_clock Clock;

static int64_t usSince(Clock::time_point start)
{
  return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() -
                                                               start)
      .count();
}

static bool endsWith(const std::string& text, const std::string& end)
{
  return text.size() >= end.size() &&
         !text.compare(text.size() - end.size(), end.size(), end);
}

static std::string valueOf(const std::string& file, const std::string& name)
{
  size_t pos = file.find(name);
  if (pos == std::string::npos) return "";
  pos += name.size();
  return file.substr(pos, file.find_first_of("\"\r\n", pos) - pos);
}

static ModelCell* cellOf(const char* file)
{
  for (auto& cell : modelCellManager)
    if (!strcmp(cell->modelFilename, file)) return cell;
  return nullptr;
}

// Many lines in the model, up to the limits of its arrays
static void fillModel()
{
  for (int i = 0; i < MAX_MIXERS; i++) {
    MixData& mix = g_model.mixData[i];
    mix.destCh = i * MAX_OUTPUT_CHANNELS / MAX_MIXERS;
    mix.srcRaw = MIXSRC_FIRST_STICK + i % 4;
    mix.weight = 50 + i % 50;
    mix.offset = i % 20;
    mix.delayUp = mix.speedDown = 1 + i % 9;
    nameSet(NAME_MIX, i, "MIXER.");
  }
  for (int i = 0; i < MAX_EXPOS; i++) {
    ExpoData& expo = g_model.expoData[i];
    expo.mode = 3;
    expo.chn = i * MAX_INPUTS / MAX_EXPOS;
    expo.srcRaw = MIXSRC_FIRST_STICK + i % 4;
    expo.weight = 60 + i % 40;
    nameSet(NAME_EXPO, i, "INPUT.");
  }
  for (int i = 0; i < MAX_LOGICAL_SWITCHES; i++) {
    LogicalSwitchData& ls = g_model.logicalSw[i];
    ls.func = LS_FUNC_VPOS;
    ls.v1 = MIXSRC_FIRST_STICK + i % 4;
    ls.v2 = i;
    ls.delay = ls.duration = 1 + i;
  }
  for (int i = 0; i < MAX_SPECIAL_FUNCTIONS; i++) {
    CustomFunctionData& cfn = g_model.customFn[i];
    cfn.swtch = SWSRC_FIRST_LOGICAL_SWITCH + i % MAX_LOGICAL_SWITCHES;
    cfn.func = FUNC_PLAY_TRACK;
    strncpy(cfn.play.name, "sounds", sizeof(cfn.play.name));
  }
  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    TelemetrySensor& sensor = g_model.telemetrySensors[i];
    sensor.id = 0x1000 + i;
    sensor.instance = 1;
    memcpy(sensor.label, "SENS", sizeof(sensor.label));
  }
  for (int i = 0; i < MAX_OUTPUT_CHANNELS; i++) {
    g_model.limitData[i].offset = 10 + i;
    nameSet(NAME_OUTPUT, i, "OUTPUT");
  }
  for (int i = 0; i < MAX_FLIGHT_MODES; i++) {
    nameSet(NAME_FLIGHT_MODE, i, "FLIGHTMODE");
    for (int j = 0; j < MAX_GVARS; j++) g_model.flightModeData[i].gvars[j] = 77;
  }
  memset(g_model.points, 33, sizeof(g_model.points));
  storageDirty(EE_MODEL);
}

// ---- Interruptions

// The program and its RT in a child process. It ends with 0 if nothing has
// failed.
static void inChild(std::function<void()> func)
{
  std::cout.flush();
  const pid_t child = fork();
  ASSERT_GE(child, 0);
  if (!child) {
    func();
    std::cout.flush();
    _exit(testing::Test::HasFailure());
  }
  int status;
  ASSERT_EQ(waitpid(child, &status, 0), child);
  ASSERT_EQ(status, 0);
}

struct UiKill : public testing::TestWithParam<bool> {
  static constexpr int STARTS = 10;
  static constexpr int KILLS = 10;  // after each start

  UiProgram ui;
  std::mt19937 random{15};
  std::string oldTail;  // the last line of a model that nobody has edited

  std::string models() const { return ui.settingsDir() + "/MODELS"; }

  // All that writes a model or the radio settings, with other values each time
  void writeAll(int n)
  {
    ui.call([=] {
      snprintf(g_model.name, LEN_MODEL_NAME, "N%d", n);
      g_eeGeneral.inactivityTimer = 100 + n % 100;
      storageDirty(EE_MODEL | EE_GENERAL);
      storageCheck(true);
      ModelCell* second = cellOf(SECOND);
      ASSERT_TRUE(second);
      snprintf(second->modelName, LEN_MODEL_NAME, "S%d", n);
      second->updateModelFile();
      // As the menu copies a model
      char copy[LEN_MODEL_FILENAME + 1] = "model2.yml";
      ASSERT_TRUE(findNextFileIndex(copy, LEN_MODEL_FILENAME, MODELS_PATH));
      ASSERT_FALSE(sdCopyFile(SECOND, MODELS_PATH, copy, MODELS_PATH));
      ModelCell* cell = modelCellManager.addModel(copy, true, second);
      cell->setUniqueName();
      cell->updateModelFile();
      createModel();
      storageCheck(true);
    });
  }

  void expectCompleteFiles()
  {
    const std::string radio = ui.radioFile();
    const size_t start = radio.find('\n') + 1;
    ASSERT_NE(start, 0u);
    EXPECT_EQ(valueOf(radio, "checksum: "),
              std::to_string(crc16(0, (const uint8_t*)radio.c_str() + start,
                                   radio.size() - start, 0xFFFF)));
    const std::string current = valueOf(radio, "currModelFilename: \"");
    EXPECT_FALSE(current.empty());
    EXPECT_TRUE(fs::exists(models() + "/" + current)) << current;
    int count = 0;
    for (auto& entry : fs::directory_iterator(models())) {
      const std::string name = entry.path().filename();
      if (name.find("model") != 0 || !endsWith(name, ".yml")) continue;
      count++;
      const std::string text = ui.modelFile(name.c_str());
      EXPECT_EQ(text.find("semver"), 0u) << name;
      EXPECT_TRUE(endsWith(text, "view: 0\r\n") || endsWith(text, oldTail))
          << name << ", " << text.size() << " bytes";
      // Otherwise each start would have to read more of them. The next child
      // starts with the current model of this process.
      if (name != SECOND && name != current &&
          name != g_eeGeneral.currModelFilename)
        fs::remove(entry);
    }
    EXPECT_GE(count, 2);
  }

  void killAtRandomMoments(int first)
  {
    FakeRt rt;
    const std::string before = ui.radioFile();
    // Without any message. An older file would have another value.
    ASSERT_TRUE(ui.startToMainView());
    EXPECT_EQ(std::to_string(g_eeGeneral.inactivityTimer),
              valueOf(before, "inactivityTimer: "));
    EXPECT_EQ(g_eeGeneral.currModelFilename,
              valueOf(before, "currModelFilename: \""));
    ASSERT_TRUE(ui.runUntil(2000, rtifUiMirrorOpen));
    // The time belongs to the program, not to the disk
    uiFsync = [](int) { return 0; };
    auto start = Clock::now();
    inChild([&] { writeAll(first); });
    const int64_t us = usSince(start);
    expectCompleteFiles();
    for (int i = 1; i <= KILLS && !HasFailure(); i++) {
      const pid_t child = fork();
      ASSERT_GE(child, 0);
      if (!child)
        for (;;) writeAll(first + i);
      usleep(std::uniform_int_distribution<int64_t>(0, us)(random));
      kill(child, SIGKILL);
      waitpid(child, nullptr, 0);
      expectCompleteFiles();
    }
  }
};

TEST_P(UiKill, EachFileIsComplete)
{
  unsetenv("RT_HOST");
  if (GetParam()) {
    ui.separateSettings();
    // An older file in the directory of the content
    std::ofstream(ui.dir() + "/RADIO/radio.yml", std::ios::app)
        << "inactivityTimer: 99\n";
  }
  oldTail = "potsWarnEnabled: 1\n";
  ASSERT_TRUE(endsWith(ui.modelFile(SECOND), oldTail));
  inChild([&] {
    FakeRt rt;
    ASSERT_TRUE(ui.startToMainView());
    ui.call([] {
      fillModel();
      storageDirty(EE_GENERAL);
      storageCheck(true);
    });
  });
  for (int i = 0; i < STARTS && !HasFailure(); i++) {
    random.seed(i);
    inChild([&] { killAtRandomMoments(i * (KILLS + 1)); });
  }
}

INSTANTIATE_TEST_SUITE_P(All, UiKill, testing::Bool(),
                         [](const auto& info) {
                           return info.param ? "TwoDirectories"
                                             : "OneDirectory";
                         });

// ---- Errors

struct UiFiles : public testing::Test {
  FakeRt rt;
  UiProgram ui;

  void SetUp() override
  {
    signal(SIGXFSZ, SIG_IGN);
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(2000, rtifUiMirrorOpen));
    ui.call([] {
      fillModel();
      storageDirty(EE_GENERAL);
      storageCheck(true);
    });
    ui.run(1000);
  }

  // As if the storage were full after so many bytes of a file
  static void limitFiles(rlim_t bytes)
  {
    rlimit limit;
    getrlimit(RLIMIT_FSIZE, &limit);
    limit.rlim_cur = bytes;
    ASSERT_EQ(setrlimit(RLIMIT_FSIZE, &limit), 0);
  }

  // Name and content
  std::map<std::string, std::string> files() const
  {
    std::map<std::string, std::string> result;
    for (const char* dir : {"/MODELS", "/RADIO"})
      for (auto& entry : fs::directory_iterator(ui.dir() + dir)) {
        // This is still written in place
        if (entry.path().filename() == "labels.yml") continue;
        std::ifstream file(entry.path());
        result[entry.path()] = {std::istreambuf_iterator<char>(file), {}};
      }
    return result;
  }

  // Each function that writes a file fails and leaves all files as they are
  void expectErrors()
  {
    const auto before = files();
    g_model.trimInc ^= 1;
    g_eeGeneral.inactivityTimer++;
    ModelCell* second = cellOf(SECOND);
    ASSERT_TRUE(second);
    EXPECT_TRUE(writeModel());
    EXPECT_EQ(files(), before);
    EXPECT_TRUE(writeGeneralSettings());
    EXPECT_EQ(files(), before);
    EXPECT_FALSE(second->writeModelLabels("NEW"));
    EXPECT_EQ(files(), before);
    EXPECT_TRUE(sdCopyFile(FIRST, MODELS_PATH, "model7.yml", MODELS_PATH));
    EXPECT_EQ(files(), before);
  }
};

TEST_F(UiFiles, FullStorage)
{
  // In the first bytes, inside, in the last ones
  uiFsync = [](int) { return 0; };
  const size_t model = ui.modelFile(FIRST).size();
  ASSERT_GT(model, 20000u);
  const size_t second = ui.modelFile(SECOND).size();
  ASSERT_LT(second, model);
  for (size_t bytes :
       {(size_t)10, std::min(second, ui.radioFile().size()) - 100}) {
    SCOPED_TRACE(bytes);
    limitFiles(bytes);
    expectErrors();
    limitFiles(RLIM_INFINITY);
  }
  for (size_t bytes : {model / 2, model - 8000, model - 1}) {
    SCOPED_TRACE(bytes);
    const auto before = files();
    limitFiles(bytes);
    EXPECT_TRUE(writeModel());
    EXPECT_TRUE(sdCopyFile(FIRST, MODELS_PATH, "model7.yml", MODELS_PATH));
    limitFiles(RLIM_INFINITY);
    EXPECT_EQ(files(), before);
  }
  // The last bytes of the other files. The size of the radio settings depends on
  // the digits of the checksum, so they are saved once before.
  ASSERT_FALSE(writeGeneralSettings());
  const size_t radio = ui.radioFile().size();
  limitFiles(radio - 1);
  EXPECT_TRUE(writeGeneralSettings());
  limitFiles(second - 1);
  EXPECT_FALSE(cellOf(SECOND)->writeModelLabels(""));
  limitFiles(RLIM_INFINITY);
  EXPECT_EQ(ui.radioFile().size(), radio);
  EXPECT_EQ(ui.modelFile(SECOND).size(), second);
  EXPECT_FALSE(writeModel());
  EXPECT_FALSE(writeGeneralSettings());
  EXPECT_TRUE(cellOf(SECOND)->writeModelLabels("NEW"));
  EXPECT_NE(ui.modelFile(SECOND).find("NEW"), std::string::npos);
}

TEST_F(UiFiles, ErrorOfFsync)
{
  uiFsync = [](int) { return -1; };
  expectErrors();
}

// Not in the first part of the file
TEST_F(UiFiles, ErrorOfReading)
{
  auto before = files();
  readsUntilError = 1;
  EXPECT_TRUE(sdCopyFile(FIRST, MODELS_PATH, "model7.yml", MODELS_PATH));
  EXPECT_EQ(readsUntilError, -1);
  EXPECT_EQ(files(), before);
  // Labels: it reads the model twice, and copies it the second time
  constexpr int MANY = 1000;
  readsUntilError = MANY;
  ASSERT_TRUE(cellOf(FIRST)->writeModelLabels("OLD"));
  const int reads = MANY - readsUntilError;
  before = files();
  readsUntilError = reads - 2;
  EXPECT_FALSE(cellOf(FIRST)->writeModelLabels("NEW"));
  EXPECT_EQ(readsUntilError, -1);
  EXPECT_EQ(files(), before);
}

// At each renaming, so also if the program were killed there
TEST_F(UiFiles, RadioSettingsNeverNameAMissingModel)
{
  int renamings = 0;
  auto check = [&] {
    const std::string radio = ui.radioFile();
    ASSERT_NE(radio, "") << "radio.yml is missing";
    const std::string model = valueOf(radio, "currModelFilename: \"");
    EXPECT_NE(model, "");
    EXPECT_NE(ui.modelFile(model.c_str()), "") << model << " is missing";
  };
  uiFsync = [&](int) {
    renamings++;
    check();
    return 0;
  };
  EXPECT_FALSE(writeGeneralSettings());
  EXPECT_EQ(renamings, 2);
  ui.call([] { createModel(); });
  EXPECT_GE(renamings, 5);
  check();
  EXPECT_EQ(valueOf(ui.radioFile(), "currModelFilename: \""),
            g_eeGeneral.currModelFilename);
  EXPECT_STRNE(g_eeGeneral.currModelFilename, FIRST);
}

// It stays marked as changed
TEST_F(UiFiles, SavedLaterAfterAnError)
{
  uiFsync = [](int) { return -1; };
  g_model.trimInc = 1;
  storageDirty(EE_MODEL);
  ui.call([] { storageCheck(true); });
  EXPECT_EQ(valueOf(ui.modelFile(FIRST), "trimInc: "), "0");
  EXPECT_TRUE(storageDirtyMsk & EE_MODEL);
  uiFsync = [](int) { return 0; };
  ui.run(12000);
  EXPECT_EQ(valueOf(ui.modelFile(FIRST), "trimInc: "), "1");
}

TEST_F(UiFiles, DuplicateModelWithAFullStorage)
{
  auto touch = [this](const char* text) {
    SCOPED_TRACE(text);
    ui.touch(uiButton(text));
    ui.run(300);
  };
  lv_point_t line;
  auto hasLine = [&] {
    return uiFindLine(STR_DUPLICATE_MODEL, line);
  };
  lv_async_call([](void*) { new ModelLabelsWindow(); }, nullptr);
  ui.run(500);
  const size_t count = modelCellManager.size();
  const auto before = files();
  for (bool full : {true, false}) {
    SCOPED_TRACE(full);
    // The first touch only selects it
    for (int i = 0; i < 2 && !hasLine(); i++) touch("SECOND");
    ASSERT_TRUE(hasLine());
    ui.touch(line);
    ui.run(300);
    if (full) limitFiles(ui.modelFile(SECOND).size() - 1);
    touch(STR_YES);
    limitFiles(RLIM_INFINITY);
    EXPECT_EQ(modelCellManager.size(), count + !full);
    if (full) EXPECT_EQ(files(), before);
  }
  EXPECT_EQ(files().size(), before.size() + 1);
}

// ---- Time for a model with all lines, on the disk of the PC

TEST_F(UiFiles, TimeForSaving)
{
  int64_t slowest[2] = {};
  int64_t sum[2] = {};
  constexpr int RUNS = 20;
  for (int i = 0; i < RUNS; i++) {
    auto start = Clock::now();
    ASSERT_FALSE(writeModel());
    const int64_t model = usSince(start);
    start = Clock::now();
    ASSERT_FALSE(writeGeneralSettings());
    const int64_t radio = usSince(start);
    slowest[0] = std::max(slowest[0], model);
    slowest[1] = std::max(slowest[1], radio);
    sum[0] += model;
    sum[1] += radio;
  }
  std::cout << "model with " << ui.modelFile(FIRST).size() << " bytes: mean "
            << sum[0] / RUNS / 1000 << " ms, longest " << slowest[0] / 1000
            << " ms; radio settings: mean " << sum[1] / RUNS / 1000
            << " ms, longest " << slowest[1] / 1000 << " ms\n";
}
