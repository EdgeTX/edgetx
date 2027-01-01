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

// EdgeTX without a split, with its menus and files, as a program for tests. It
// uses the messages of step_proto.h, but has no link.

#include <gtest/gtest.h>
#include <string.h>
#include <unistd.h>

#include "edgetx.h"
#include "model_select.h"
#include "os/task.h"
#include "os/time.h"
#include "storage/modelslist.h"
#include "storage/sdcard_yaml.h"
#include "storage/storage.h"
#include "targets/simu/simulib.h"
#include "tests/rt_host/os_stepped.h"
#include "tests/rt_host/step_io.h"
#include "tests/rtif_ui/ui_sounds.h"
#include "usb_joystick.h"

void per5ms();

// ---- What the simulator window and the native tasks provide otherwise

void simuQueueAudio(const uint8_t*, uint32_t) {}
void simuTrace(const char*) {}
void simuLcdNotify() { lcdFlushed(); }
void task_shutdown_all() {}
void watchdogSuspend(unsigned int) {}

// The mixer task calls it in each run. The joystick of the RT gets a report
// there, too.
void customMixerActions() { stepJoystickReport(); }

// ---- Calls that only this program knows

static void selectModel(const char* file)
{
  static char name[LEN_MODEL_FILENAME + 1];
  static task_handle_t handle;
  strncpy(name, file, LEN_MODEL_FILENAME);
  auto task = [] {
    ModelCell* model = modelCellManager.getModel(name);
    if (!model || modelSelectLoad(model, true))
      steppedFail("cannot load the model");
  };
  task_create(&handle, task, "test", nullptr, 0, 0);
}

static void execute(const TestCall& call)
{
  if (stepExecute(call)) return;
  switch (call.type) {
    case TestCall::START_MIXER:
      mixerStartMs = 0;
      setupUSBJoystick();  // as the RT for its new model
      break;
    case TestCall::HOLD_MIXER:
      mixerStartMs = UINT32_MAX;
      break;
    case TestCall::SELECT_MODEL:
      selectModel(call.text);
      break;
    case TestCall::READ_IMAGES:
      stepOut.hasImages = true;
      break;
    default:
      steppedFail("does not know this call");
  }
}

static void sendImages()
{
  rtif::rtImageSetFlexSwitches(g_eeGeneral);
  const RadioCoreData& radio = g_eeGeneral;
  const ModelCoreData& model = g_model;
  static_assert(sizeof(radio) == STEP_RADIO_SIZE &&
                sizeof(model) == STEP_MODEL_SIZE);
  stepTransmit(&radio, sizeof(radio));
  stepTransmit(&model, sizeof(model));
  const uint32_t crcs[] = {rtif::rtImageCrc(radio), rtif::rtImageCrc(model)};
  stepTransmit(crcs, sizeof(crcs));
}

static std::string takeSounds()
{
  std::string sounds;
  for (const std::string& sound : soundLog.events) sounds += "E" + sound + "\n";
  for (const std::string& sound : soundLog.others) sounds += "O" + sound + "\n";
  soundLog.events.clear();
  soundLog.others.clear();
  return sounds;
}

// ---- Models of the unit tests

int32_t lastAct;  // of tests/mixer.cpp

// Writes what each test leaves in g_model
class ModelWriter : public testing::EmptyTestEventListener
{
  std::vector<std::vector<uint8_t>> written_;

  void OnTestEnd(const testing::TestInfo& info) override
  {
    // The throttle rests at its lowest value
    g_model.disableThrottleWarning = g_model.throttleReversed;
    auto bytes = (const uint8_t*)&g_model;
    const std::vector<uint8_t> model(bytes, bytes + sizeof(g_model));
    for (const auto& other : written_)
      if (model == other) return;
    written_.push_back(model);
    strncpy(g_model.name, info.name(), sizeof(g_model.name));
    const std::string file =
        "model" + std::to_string(100 + written_.size()) + ".yml";
    if (writeModelYaml(file.c_str())) steppedFail("cannot write a model");
  }
};

static int writeUnitTestModels(int argc, char** argv)
{
  lcdInitDisplayDriver();
  testing::InitGoogleTest(&argc, argv);
  testing::UnitTest::GetInstance()->listeners().Append(new ModelWriter);
  return RUN_ALL_TESTS();
}

// Usage: reference <directory with RADIO and MODELS> [--models]
// --models: runs the unit tests of the mixer and writes their models there
// as model101.yml and so on
int main(int argc, char** argv)
{
  if (argc < 2) return 2;
  simuInit();
  simuFatfsSetPaths(argv[1], nullptr);
  if (argc > 2 && !strcmp(argv[2], "--models"))
    return writeUnitTestModels(argc, argv);
  g_tmr10ms = 1;  // as the RT program
  mixerStartMs = UINT32_MAX;
  soundLog.on = true;
  std::vector<uint8_t> noLink;
  while (stepReceive(noLink)) {
    stepApplyInputs();
    for (int i = 0; i < MAX_KEYS; i++) simuSetKey(i, stepIn.keys >> i & 1);
    for (int i = 0; i < MAX_TRIMS * 2; i++)
      simuSetTrim(i, stepIn.trims >> i & 1);
    if (!simuIsRunning()) simuStart();
    for (const TestCall& call : stepCalls) execute(call);
    if (time_get_ms() % 5 == 0) per5ms();
    steppedRun();
    uiSoundsStep();
    const std::string sounds = takeSounds();
    stepOut.soundsLen = sounds.size();
    stepAnswer({});
    if (stepOut.hasImages) sendImages();
    stepOut.hasImages = false;
    stepTransmit(sounds.data(), sounds.size());
  }
  _exit(0);  // the tasks still run
}
