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

// Two byte pipes between two ends, with latency, limited bandwidth, bit
// errors, lost bytes and garbage. The clock is virtual and the random numbers
// have a fixed seed, so every run is the same.

#include <stddef.h>
#include <stdint.h>

#include <deque>
#include <functional>
#include <random>

#include "rtif/rtif_frame.h"

struct PipeConfig {
  uint32_t latencyMs = 0;
  uint32_t bytesPerMs = 100;
  // Each in parts per million of the bytes
  uint32_t bitErrors = 0;
  uint32_t drops = 0;
  uint32_t garbage = 0;  // a burst of 1 to 300 random bytes before the byte
};

class BytePipe
{
 public:
  PipeConfig cfg;

  explicit BytePipe(uint32_t seed) : rng_(seed) {}

  bool idle(uint64_t nowUs) const { return nowUs >= freeUs_; }

  void send(const uint8_t* data, size_t len, uint64_t nowUs)
  {
    if (freeUs_ < nowUs) freeUs_ = nowUs;
    for (size_t i = 0; i < len; i++) {
      if (hit(cfg.garbage))
        for (uint32_t n = 1 + rng_() % 300; n > 0; n--) put(rng_());
      uint8_t byte = data[i];
      if (hit(cfg.bitErrors)) byte ^= 1 << rng_() % 8;
      if (!hit(cfg.drops)) put(byte);
    }
  }

  bool receive(uint8_t& byte, uint64_t nowUs)
  {
    if (queue_.empty() || queue_.front().atUs > nowUs) return false;
    byte = queue_.front().byte;
    queue_.pop_front();
    return true;
  }

 private:
  struct InFlight {
    uint64_t atUs;
    uint8_t byte;
  };

  std::mt19937 rng_;
  uint64_t freeUs_ = 0;  // the transmitter is busy until then
  std::deque<InFlight> queue_;

  bool hit(uint32_t ppm) { return ppm && rng_() % 1000000 < ppm; }

  void put(uint8_t byte)
  {
    freeUs_ += 1000 / cfg.bytesPerMs;
    queue_.push_back({freeUs_ + cfg.latencyMs * 1000, byte});
  }
};

enum Direction { UI_TO_RT = 0, RT_TO_UI = 1 };

// Connects two ends. Each has
//   void start(uint32_t nowMs);
//   void rxByte(uint8_t byte, uint32_t nowMs);
//   size_t poll(uint8_t wire[MAX_WIRE], uint32_t nowMs);  // 0: nothing to send
template <class Ui, class Rt>
class Linkem
{
 public:
  Ui& ui;
  Rt& rt;
  BytePipe pipe[2];
  uint32_t startMs[2] = {0, 0};  // UI, RT: off until then
  uint32_t now = 0;
  // True: the frame gets lost. type is its message type.
  std::function<bool(Direction, uint8_t type)> lose;

  Linkem(Ui& u, Rt& r, uint32_t seed = 1) :
      ui(u), rt(r), pipe{BytePipe(seed), BytePipe(seed + 1000)}
  {
  }

  void step()
  {
    if (now == startMs[0]) ui.start(now);
    if (now == startMs[1]) rt.start(now);
    receive(RT_TO_UI, ui);
    receive(UI_TO_RT, rt);
    if (isOn(UI_TO_RT)) transmit(UI_TO_RT, ui);
    if (isOn(RT_TO_UI)) transmit(RT_TO_UI, rt);
    now++;
  }

  void run(uint32_t ms)
  {
    while (ms--) step();
  }

  // Returns the time until done() is true, or limitMs
  template <class Done>
  uint32_t runUntil(uint32_t limitMs, Done done)
  {
    uint32_t ms = 0;
    for (; ms < limitMs && !done(); ms++) step();
    return ms;
  }

  bool bothUp() const { return ui.link.up() && rt.link.up(); }

  uint32_t runUntilUp(uint32_t limitMs)
  {
    return runUntil(limitMs, [this] { return bothUp(); });
  }

 private:
  bool isOn(int end) const { return now >= startMs[end]; }

  template <class End>
  void receive(Direction dir, End& to)
  {
    uint8_t byte;
    while (pipe[dir].receive(byte, now * 1000ull))
      if (isOn(1 - dir)) to.rxByte(byte, now);
  }

  // Several short frames fit into one step
  template <class End>
  void transmit(Direction dir, End& from)
  {
    uint8_t wire[rtif::MAX_WIRE];
    for (uint64_t us = now * 1000ull; us < (now + 1) * 1000ull; us += 100) {
      if (!pipe[dir].idle(us)) continue;
      const size_t len = from.poll(wire, now);
      if (len == 0) return;
      if (lose && lose(dir, typeOf(wire, len))) continue;
      pipe[dir].send(wire, len, us);
    }
  }

  static uint8_t typeOf(const uint8_t* wire, size_t len)
  {
    rtif::Assembler rx;
    const uint8_t* msg = nullptr;
    size_t msgLen;
    for (size_t i = 0; i < len; i++) msg = rx.push(wire[i], msgLen);
    return msg ? msg[3] : 0;
  }
};
