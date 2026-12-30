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

// The RT firmware as a process of its own (tests/rt_host). The test gives its
// inputs in `in` and calls step() once for each millisecond, or connects it to
// a UI with Linkem, which calls start(), rxByte() and poll(). run.sh sets the
// path of the program in RT_HOST.

#include <fcntl.h>
#include <gtest/gtest.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "linkem.h"
#include "rtif_build_id.h"
#include "stubs.h"
#include "tests/rt_host/step_proto.h"
#include "tests/rt_host/test_images.h"

// The number of the model at the start and of the pushes of a test
constexpr uint32_t TEST_MODEL_ID = 0x7E57;

// What an RT keeps after its end: the no-init block and the flash,
// see step_proto.h
class RtMemory
{
 public:
  std::string noInitPath;
  std::string flashPath;

  RtMemory()
  {
    std::string pattern = testing::TempDir() + "/rtXXXXXX";
    dir_ = mkdtemp(&pattern[0]);
    noInitPath = dir_ + "/noinit";
    flashPath = dir_ + "/flash";
  }
  ~RtMemory()
  {
    unlink(noInitPath.c_str());
    unlink((dir_ + "/flash").c_str());  // flashPath can be "-"
    rmdir(dir_.c_str());
  }
  RtMemory(const RtMemory&) = delete;

  static std::vector<uint8_t> read(const std::string& path)
  {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
  }
  static void write(const std::string& path, const std::vector<uint8_t>& bytes)
  {
    std::ofstream(path, std::ios::binary)
        .write((const char*)bytes.data(), bytes.size());
  }

 private:
  std::string dir_;
};

class RtProcess
{
 public:
  StepIn in = {};
  StepOut out = {};
  std::vector<uint8_t> tx;      // sent in the last step
  std::vector<TestCall> calls;  // for the next step
  TestData data = {};           // answer to TestCall::READ
  // Answer to TestCall::READ_IMAGES
  struct Images {
    std::vector<uint8_t> radio;
    std::vector<uint8_t> model;
    uint32_t radioCrc;  // rtImageCrc()
    uint32_t modelCrc;
    bool operator==(const Images& other) const
    {
      return radio == other.radio && model == other.model;
    }
  } images;
  // From and to the modules: the first for the next step, the second of the
  // last step
  std::vector<uint8_t> moduleRx[STEP_MODULES];
  std::vector<uint8_t> moduleTx[STEP_MODULES];
  std::function<void()> afterStep;  // may be empty
  // The program has ended with a reset, or with FlashEmuConfig::POWER_OFF if
  // the test has set mayLosePower. Further steps do nothing.
  bool ended = false;
  bool mayLosePower = false;

  enum Kind { RUN, BUILD };

  // Null: a new RT without settings. Else the first step begins with a push of
  // this image (test_images.h), with the calls that change an image. The UI
  // that does this never reports that it runs. BUILD: only holds the image.
  // With a memory the RT starts from it, after this cause (STEP_POWER_ON ...),
  // and leaves it for the next one.
  explicit RtProcess(const char* image = nullptr, Kind kind = RUN,
                     const RtMemory* memory = nullptr,
                     int cause = STEP_POWER_ON) :
      image_(kind == RUN ? image : nullptr)
  {
    for (auto& analog : in.analogs) analog = 2048;
    in.battery = 80;

    const char* path = getenv("RT_HOST");
    int fds[2];
    if (!path || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds)) {
      ADD_FAILURE() << "RT_HOST is not set, use run.sh rt";
      return;
    }
    pid_ = fork();
    if (pid_ == 0) {
      dup2(fds[1], STDIN_FILENO);
      dup2(open("/dev/null", O_WRONLY), STDOUT_FILENO);  // debug output
      if (kind == BUILD)
        execl(path, path, "--build", image, nullptr);
      else if (memory)
        execl(path, path, memory->noInitPath.c_str(),
              memory->flashPath.c_str(), std::to_string(cause).c_str(),
              nullptr);
      else
        execl(path, path, nullptr);
      _exit(127);
    }
    close(fds[1]);
    fd_ = fds[0];
  }

  ~RtProcess()
  {
    if (fd_ >= 0) close(fd_);
    if (pid_ <= 0) return;
    int status = 0;
    waitpid(pid_, &status, 0);
    if (ended && WIFEXITED(status) && WEXITSTATUS(status) == 4) return;
    EXPECT_EQ(status, 0) << "the RT program failed, see its message";
  }

  RtProcess(const RtProcess&) = delete;
  RtProcess& operator=(const RtProcess&) = delete;

  void step(const std::vector<uint8_t>& rx = {}, bool uartIdle = true)
  {
    if (image_) pushImages();
    tx.clear();
    if (ended) return;
    in.rxLen = rx.size();
    in.uartIdle = uartIdle;
    in.callCount = calls.size();
    for (int i = 0; i < STEP_MODULES; i++)
      in.moduleRxLen[i] = moduleRx[i].size();
    transmit(&in, sizeof(in));
    transmit(rx.data(), rx.size());
    for (std::vector<uint8_t>& bytes : moduleRx) {
      transmit(bytes.data(), bytes.size());
      bytes.clear();
    }
    transmit(calls.data(), calls.size() * sizeof(TestCall));
    calls.clear();
    if (mayLosePower) {
      uint8_t byte;
      if (recv(fd_, &byte, 1, MSG_PEEK) <= 0) {
        ended = true;
        return;
      }
    }
    receive(&out, sizeof(out));
    tx.resize(out.txLen);
    receive(tx.data(), tx.size());
    for (int i = 0; i < STEP_MODULES; i++) {
      moduleTx[i].resize(out.modules[i].txLen);
      receive(moduleTx[i].data(), moduleTx[i].size());
    }
    if (out.hasData) receive(&data, sizeof(data));
    if (out.hasImages) {
      images.radio.resize(STEP_RADIO_SIZE);
      images.model.resize(STEP_MODEL_SIZE);
      receive(images.radio.data(), images.radio.size());
      receive(images.model.data(), images.model.size());
      receive(&images.radioCrc, sizeof(images.radioCrc));
      receive(&images.modelCrc, sizeof(images.modelCrc));
    }
    ended |= out.resetRequested || out.watchdogReset;
    if (!ended && afterStep) afterStep();
  }

  void set(TestField field, int index, int value)
  {
    calls.push_back(
        {TestCall::SET_FIELD, (uint8_t)index, field, value, {}});
  }

  void run(uint32_t ms)
  {
    while (ms--) step();
  }

  // The active images. Runs one step.
  const Images& readImages()
  {
    calls.push_back({TestCall::READ_IMAGES, 0, 0, 0, {}});
    step();
    return images;
  }

  // ---- For Linkem

  void start(uint32_t nowMs) { nextMs_ = nowMs; }

  void rxByte(uint8_t byte, uint32_t nowMs)
  {
    // Linkem does not call poll() while the line is busy
    stepsUntil(nowMs);
    rx_.push_back(byte);
  }

  size_t poll(uint8_t* wire, uint32_t nowMs)
  {
    stepsUntil(nowMs);
    if (nextMs_ > nowMs) return 0;  // one step for each millisecond
    nextStep(true);
    std::copy(tx.begin(), tx.end(), wire);
    return tx.size();
  }

 private:
  const char* image_;        // to be pushed
  std::vector<uint8_t> rx_;  // received since the last step
  uint32_t nextMs_ = 0;

  static bool changesImage(const TestCall& call)
  {
    switch (call.type) {
      case TestCall::MODULE_TYPE:
      case TestCall::SET_TRIM:
      case TestCall::SET_LIMITS:
      case TestCall::SET_FAILSAFE:
      case TestCall::BEEP_MODE:
      case TestCall::SET_CHECKSUM:
      case TestCall::TRAINER_MODE:
      case TestCall::SET_FIELD:
        return true;
      default:
        return false;
    }
  }

  void pushImages()
  {
    RtProcess settings(image_, BUILD);
    image_ = nullptr;
    const auto others =
        std::stable_partition(calls.begin(), calls.end(), changesImage);
    settings.calls.assign(calls.begin(), others);
    const std::vector<TestCall> later(others, calls.end());
    calls.clear();
    settings.readImages();

    const uint32_t nextMs = nextMs_;
    rtif::UiStub ui{rtif::Buffer{}};
    ui.uiState = rtif::UI_STARTING;
    memcpy(ui.cfg.buildId, RTIF_BUILD_ID, sizeof(ui.cfg.buildId));
    Linkem<rtif::UiStub, RtProcess> line(ui, *this);
    line.pipe[0].cfg.bytesPerMs = line.pipe[1].cfg.bytesPerMs = 500;
    line.runUntil(1000, [&] { return ui.link.up(); });
    for (uint8_t target : {rtif::TARGET_RADIO, rtif::TARGET_MODEL}) {
      std::vector<uint8_t>& image = target == rtif::TARGET_MODEL
                                        ? settings.images.model
                                        : settings.images.radio;
      EXPECT_TRUE(ui.push(target, TEST_MODEL_ID,
                          {image.data(), (uint32_t)image.size()}));
      line.runUntil(1000, [&] { return !ui.waiting(); });
      EXPECT_EQ(ui.answer.type, rtif::MSG_SYNC_ACK);
      EXPECT_EQ(ui.answer.payload[offsetof(rtif::SyncAck, result)],
                rtif::SYNC_OK);
    }
    line.run(10);  // the last acknowledgement
    calls = later;
    rx_.clear();
    nextMs_ = nextMs;
  }

  void nextStep(bool uartIdle)
  {
    step(rx_, uartIdle);
    rx_.clear();
    nextMs_++;
  }

  void stepsUntil(uint32_t nowMs)
  {
    while (nextMs_ < nowMs) nextStep(false);
  }

  void transmit(const void* data, size_t len)
  {
    if (len) send(fd_, data, len, MSG_NOSIGNAL);
  }

  void receive(void* data, size_t len)
  {
    if (!len || recv(fd_, data, len, MSG_WAITALL) == (ssize_t)len) return;
    // The program has ended. That fails this test, the others go on.
    ADD_FAILURE() << "no answer from the RT program";
    throw std::runtime_error("RT program");
  }

  pid_t pid_ = -1;
  int fd_ = -1;
};
