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

// Writes the program of the RC MCU through its bootloader. No port, no file, no
// GUI: it gets bytes and the time, and gives frames.
//
// The order protects against an interruption: a page 0 that only resets (the
// parking page) comes first, the real page 0 last. In between the MCU returns
// into the bootloader after each reset, and the user can start again.

#include <stddef.h>
#include <stdint.h>

// The frames of the bootloader and of the original firmware:
//   A6 LEN CMD SRC DST payload CRC, or A7 with a LEN of two bytes
class BootFrameParser
{
 public:
  void reset() { size_ = frame_ = 0; }
  void push(uint8_t byte);
  // To the next complete frame. It is valid until the next call of a function.
  bool next();

  uint8_t cmd() const { return buffer_[head_]; }
  uint8_t src() const { return buffer_[head_ + 1]; }
  uint8_t dst() const { return buffer_[head_ + 2]; }
  const uint8_t* payload() const { return buffer_ + head_ + 3; }
  size_t len() const { return frame_ - head_ - 4; }
  bool isAnswer() const;  // to one of the commands of RtIap

 private:
  void drop(size_t count);

  uint8_t buffer_[0x100];  // the longest frame
  size_t size_ = 0;
  size_t frame_ = 0;  // length of the current frame at the start of the buffer
  size_t head_ = 0;   // sync byte and length of it
};

class RtIap
{
 public:
  static constexpr uint32_t AREA = 0x34800;  // the program; behind it: settings
  static constexpr uint32_t PAGE = 0x800;
  static constexpr size_t MAX_FRAME = 160;

  enum State : uint8_t {
    IDLE,
    ENTERING,
    READY,  // in the bootloader, which is kept there
    READING,
    WRITING,
    // Results
    NO_ANSWER,  // nothing has been written
    WRITTEN,  // the bootloader has ended, the program should run
    PARKED,   // no program, the MCU returns into the bootloader
    FAILED,   // the MCU may have no program that starts
  };

  // nowMs is a clock that goes on while Android sleeps

  // From any program into the bootloader, then READY. write() needs the parking
  // page too. All buffers must stay valid while they are in use: until a
  // result, that of read() until READY, or until stop().
  void enter(const uint8_t* parkingPage);
  // READY only. PAGE bytes, as they are in the flash.
  const uint8_t* page0() const { return oldPage0_; }
  // READY only. Reads AREA bytes, then READY again.
  bool read(uint8_t* area);
  // READY only. clearRest: also the pages behind the image are written, with
  // 0xFF.
  bool write(const uint8_t* image, size_t size, bool clearRest);
  // Start values as the hardware needs them, also in the parking page
  static bool isProgram(const uint8_t* page0);
  // To IDLE. Not while WRITING.
  bool stop();

  State state() const { return state_; }
  uint8_t percent() const { return percent_; }  // of READING or WRITING
  unsigned missed() const { return missed_; }   // frames without a good answer

  void rx(const uint8_t* data, size_t len, uint32_t nowMs);
  // The next frame, or 0. All bytes that have arrived must be in rx() before:
  // they are not the answer to it.
  size_t tx(uint8_t (&frame)[MAX_FRAME], uint32_t nowMs);

 private:
  static constexpr uint32_t BLOCK = 128;

  enum Phase : uint8_t {
    ENTER,
    INFO,
    OLD_PAGE_0,
    HOLD,
    COPY,
    PARK,         // parking page into the buffer of the bootloader
    PARK_WRITE,   // block of page 1: the bootloader writes page 0
    PARK_CHECK,   // page 0 is read back
    PAGES,        // the others
    PAGES_WRITE,  // block of the parking page: the bootloader writes the last
    PAGES_CHECK,  // they are read back
    PAGE_0,
    END,
    RESULT,
  };
  enum Answer : uint8_t { NONE, GOOD, BAD };

  void go(Phase phase, uint32_t at = 0);
  void pause(uint32_t ms, uint32_t nowMs);
  void finish(State state);
  void giveUp();
  void dropBuffer(uint32_t nowMs);
  void hold(uint32_t nowMs);
  void park();
  void repeatPage0();
  void checkedPage0(uint32_t nowMs);
  void setPercent(uint32_t percent);
  uint32_t infoDate() const;
  bool hasBootName() const;
  void fillBlock(uint8_t* data) const;
  void fillEnd(uint8_t* p) const;
  Answer check() const;
  void good(uint32_t nowMs);
  void bad(uint32_t nowMs);

  BootFrameParser parser_;
  State state_ = IDLE;
  Phase phase_ = ENTER;
  uint32_t at_ = 0;   // offset in this phase
  uint32_t end_ = 0;  // of PAGES
  unsigned tries_ = 0;

  // The last frame
  uint8_t request_[12 + BLOCK] = {};  // payload
  bool waiting_ = false;
  uint32_t sentMs_ = 0;
  uint32_t previousSentMs_ = 0;

  uint32_t pauseMs_ = 0;
  uint32_t pauseStartMs_ = 0;

  uint8_t oldPage0_[PAGE] = {};
  bool hasOldProgram_ = false;  // page 0 belongs to it, nothing is written yet
  bool wasWaiting_ = false;     // the bootloader, before enter()
  uint32_t bootDate_ = 0;       // build date of the bootloader
  bool hasHadEnd_ = false;      // the same: page 0 can be of a refused image
  bool isParked_ = false;       // PARK_CHECK so far
  bool isOld_ = false;          // the same

  uint8_t* area_ = nullptr;
  const uint8_t* parkingPage_ = nullptr;
  const uint8_t* image_ = nullptr;
  uint32_t imageSize_ = 0;
  uint32_t total_ = 0;  // all pages
  unsigned parkings_ = 0;
  unsigned rewrites_ = 0;  // of one page
  unsigned ends_ = 0;

  uint8_t percent_ = 0;
  unsigned missed_ = 0;
};
