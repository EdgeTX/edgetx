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

#pragma once

// The UI program with the RT program behind its port, and beside them an EdgeTX
// without a split (tests/reference). The reference does one step for each step
// of the RT, with the same inputs. run.sh sets the paths of the programs in
// RT_HOST and REFERENCE.

#include <gtest/gtest.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "model_select.h"
#include "storage/modelslist.h"
#include "targets/simu/rt_host_port.h"
#include "targets/simu/simulib.h"
#include "tests/rt_host/step_proto.h"
#include "tests/rtif_ui/ui_sync.h"

// Everything up, the throttle and the pots at their lowest value
inline StepIn inputsAtRest()
{
  StepIn in = {};
  in.uartIdle = true;
  in.battery = 80;
  for (int i = 0; i < 4; i++) in.analogs[i] = 2048;
  in.analogs[2] = 0;
  return in;
}

// Path of the reference program
inline std::string referencePath()
{
  const char* path = getenv("REFERENCE");
  if (!path) throw std::runtime_error("REFERENCE is not set, use run.sh ui");
  return path;
}

class Reference
{
 public:
  StepOut out = {};
  std::vector<TestCall> calls;  // for the next step
  RtHostImages images;          // answer to TestCall::READ_IMAGES
  SoundLog sounds = {};

  // Works on a copy of the directory
  void start(const std::string& settings)
  {
    const std::string path = referencePath();
    dir_ = settings + "-reference";
    std::filesystem::copy(settings, dir_,
                          std::filesystem::copy_options::recursive);
    int fds[2];
    ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds), 0);
    pid_ = fork();
    if (pid_ == 0) {
      dup2(fds[1], STDIN_FILENO);
      execl(path.c_str(), path.c_str(), dir_.c_str(), nullptr);
      _exit(127);
    }
    close(fds[1]);
    fd_ = fds[0];
  }

  ~Reference()
  {
    if (fd_ < 0) return;
    close(fd_);
    int status = 0;
    waitpid(pid_, &status, 0);
    EXPECT_EQ(status, 0) << "the reference failed, see its message";
    std::filesystem::remove_all(dir_);
  }

  void step(StepIn in)
  {
    in.callCount = calls.size();
    send(fd_, &in, sizeof(in), MSG_NOSIGNAL);
    send(fd_, calls.data(), calls.size() * sizeof(TestCall), MSG_NOSIGNAL);
    calls.clear();
    receive(&out, sizeof(out));
    std::string bytes(out.modules[0].txLen + out.modules[1].txLen, 0);
    receive(&bytes[0], bytes.size());
    if (out.hasImages) receive(&images, sizeof(images));
    std::string text(out.soundsLen, 0);
    receive(&text[0], text.size());
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);)
      (line[0] == 'E' ? sounds.events : sounds.others)
          .push_back(line.substr(1));
  }

  void selectModel(const char* file)
  {
    TestCall call = testCall(TestCall::SELECT_MODEL);
    strncpy(call.text, file, sizeof(call.text) - 1);
    calls.push_back(call);
  }

 private:
  void receive(void* data, size_t len)
  {
    if (len && recv(fd_, data, len, MSG_WAITALL) != (ssize_t)len)
      throw std::runtime_error("no answer from the reference");
  }

  std::string dir_;
  pid_t pid_ = -1;
  int fd_ = -1;
};

// The names of the values that differ
inline std::string differences(const StepOut& split, const StepOut& reference)
{
  std::ostringstream text;
  auto compare = [&](const char* name, int i, long long a, long long b) {
    if (a != b) text << name << i << ": " << a << ", reference " << b << "; ";
  };
  for (int i = 0; i < STEP_CHANNELS; i++)
    compare("CH", i + 1, split.channels[i], reference.channels[i]);
  for (int i = 0; i < 64; i++)
    compare("L", i + 1, split.logicalSwitches >> i & 1,
            reference.logicalSwitches >> i & 1);
  for (int i = 0; i < STEP_TIMERS; i++)
    compare("timer", i + 1, split.timers[i], reference.timers[i]);
  for (int i = 0; i < STEP_SENSORS; i++)
    compare("hash of sensor", i + 1, split.sensors[i], reference.sensors[i]);
  const StepJoystick& a = split.joystick;
  const StepJoystick& b = reference.joystick;
  if (a.descriptorLen != b.descriptorLen ||
      memcmp(a.descriptor, b.descriptor, sizeof(a.descriptor)))
    text << "joystick descriptor; ";
  if (a.reportLen != b.reportLen) text << "length of the joystick report; ";
  for (size_t i = 0; i < sizeof(a.report); i++)
    compare("joystick byte ", i, a.report[i], b.report[i]);
  return text.str();
}

struct UiCompare : public UiRtSync {
  Reference reference;
  StepIn in = inputsAtRest();
  std::function<void()> afterStep;  // of the RT and the reference
  uint32_t ms = 0;                  // steps of both
  uint32_t compared = 0;            // of them
  bool comparing = false;
  uint32_t rfOnMs = 0;  // step at which the RT has switched it on
  // At a model switch, the mixer of the reference runs up to the same moment as
  // that of the RT, and starts again at the same moment. Without it, a delay of
  // the old model can continue at different places.
  bool sameMixerRuns = false;

  ~UiCompare() { rtHostStep = nullptr; }

  // For models that are written before the start
  void prepare()
  {
    simuInit();
    simuFatfsSetPaths(ui.dir().c_str(), nullptr);
  }

  void applyInputs()
  {
    std::copy_n(in.analogs, STEP_ANALOGS, uiAnalogs.begin());
    for (int i = 0; i < switchGetMaxAllSwitches(); i++)
      simuSetSwitch(i, in.switches[i] - 1);
    for (int i = 0; i < MAX_KEYS; i++) simuSetKey(i, in.keys >> i & 1);
    for (int i = 0; i < MAX_TRIMS * 2; i++) simuSetTrim(i, in.trims >> i & 1);
  }

  // Both programs at the main view with RF on. Their clocks are equal, and the
  // mixers count the seconds from the same moment.
  void startBoth()
  {
    reference.start(ui.dir());
    applyInputs();
    rtHostStep = [this](const std::vector<uint8_t>& rx,
                        std::vector<uint8_t>& tx) {
      rtHostProcessStep(rx, tx);
      if (sameMixerRuns && pulses_ && !rtHostOut.pulses) {
        reference.calls.push_back(testCall(TestCall::HOLD_MIXER));
        reference.selectModel(selected_.c_str());
      } else if (sameMixerRuns && !pulses_ && rtHostOut.pulses) {
        reference.calls.push_back(testCall(TestCall::START_MIXER));
      }
      pulses_ = rtHostOut.pulses;
      reference.step(in);
      ms++;
      if (!rfOnMs && rtHostOut.pulses) rfOnMs = ms;
      compareStep();
      if (afterStep) afterStep();
    };
    ASSERT_TRUE(ui.startToMainView());
    ASSERT_TRUE(ui.runUntil(4000, [&] {
      return rtifUiMirrorOpen() && rfOnMs && reference.out.pulses;
    })) << rtHostStatus();
    // At its first run, a mixer counts the time since the start of the program,
    // but at most 2.55 s. The one of the RT has counted all of it. The other
    // leaves out whole seconds. The counter of both starts at 10 ms. With mixer
    // scripts, the RT starts later: then both leave out whole seconds.
    const uint32_t phase = rfOnMs < 2550 ? 540 : rfOnMs % 1000;
    ASSERT_TRUE(
        ui.runUntil(4000, [&] { return ms > 2550 && ms % 1000 == phase; }));
    reference.calls.push_back(testCall(TestCall::START_MIXER));
    ui.run(300);
    ASSERT_EQ(rtHostStarts, 1u);
  }

  void selectBoth(const char* file)
  {
    ui.call([=] {
      ModelCell* model = modelCellManager.getModel(file);
      ASSERT_TRUE(model) << file;
      ASSERT_FALSE(modelSelectLoad(model, true)) << file;
    });
    selected_ = file;
    if (!sameMixerRuns) reference.selectModel(file);
    // The reference does it in the next step, the RT needs some time
    ui.run(1);
    ASSERT_TRUE(ui.runUntil(4000, bothRun())) << file;
  }

  std::function<bool()> bothRun()
  {
    return [&] {
      return rtifUiMirrorOpen() && rtHostOut.pulses && reference.out.pulses;
    };
  }

  // The same edit in both. All values of the model, except those that the RT
  // image does not have, keep their place in the complete struct.
  void edit(const std::function<void()>& change)
  {
    static uint8_t before[sizeof(g_model)];
    memcpy(before, &g_model, sizeof(before));
    change();
    storageDirty(EE_MODEL);
    for (size_t i = 0; i < sizeof(before); i++) {
      const uint8_t value = ((const uint8_t*)&g_model)[i];
      if (value != before[i])
        reference.calls.push_back(
            testCall(TestCall::SET_BYTE, rtif::TARGET_MODEL, value, i));
    }
  }

  void callBoth(const TestCall& call)
  {
    rtHostCalls.push_back(call);
    reference.calls.push_back(call);
  }

  // The inputs rest. From here on, every step has to be equal.
  void startComparison()
  {
    ui.run(1000);
    callBoth(testCall(TestCall::RESTART));
    ui.run(100);
    comparing = true;
    compared = 0;
  }

  void compareStep()
  {
    if (!comparing) return;
    compared++;
    const std::string text = differences(rtHostOut, reference.out);
    if (text.empty()) return;
    comparing = false;  // the next ones follow from this one
    ADD_FAILURE() << "step " << compared << ": " << text;
  }

  // The settings and the values that the RT changes, for example trims
  void expectEqualImages()
  {
    callBoth(testCall(TestCall::READ_IMAGES));
    ui.run(3);
    auto places = [](const uint8_t* split, const uint8_t* reference, int size) {
      std::string text;
      for (int i = 0; i < size; i++)
        if (split[i] != reference[i]) text += " " + std::to_string(i);
      return text;
    };
    EXPECT_EQ(
        places(rtHostImages.model, reference.images.model, STEP_MODEL_SIZE), "")
        << "bytes of the RT image of the model";
    EXPECT_EQ(
        places(rtHostImages.radio, reference.images.radio, STEP_RADIO_SIZE), "")
        << "bytes of the RT image of the radio settings";
  }

  // Runs with these inputs
  void runInputs(uint32_t time)
  {
    applyInputs();
    ui.run(time);
  }

 private:
  uint8_t pulses_ = 0;  // of the RT in the last step
  std::string selected_;
};
