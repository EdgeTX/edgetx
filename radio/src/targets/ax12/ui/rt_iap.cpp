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

#include "rt_iap.h"

#include <string.h>

#include <algorithm>

static constexpr uint8_t SYNC_SHORT = 0xA6;
static constexpr uint8_t SYNC_LONG = 0xA7;
static constexpr uint8_t ADDR_APP = 0x04;
static constexpr uint8_t ADDR_MCU = 0x02;
static constexpr uint8_t CMD_INFO = 0x0D;
static constexpr uint8_t CMD_IAP = 0xC5;

// Requests of CMD_IAP: sub-command, offset (4 bytes), length (2 bytes), type of
// the program (0), CRC-8 of the data, 3 zeros, data. The answer has the same
// header, only that of READ has data. An END is different, see fillEnd().
static constexpr uint8_t SUB_WRITE = 0x01;
static constexpr uint8_t SUB_READ = 0x80;
static constexpr uint8_t SUB_END = 0xFF;
static constexpr size_t HEADER = 12;
static constexpr size_t END_LEN = 0x40;
static constexpr size_t END_ANSWER_LEN = 42;
static constexpr uint32_t END_CHUNK = 0x10000;

// The answer to CMD_INFO also has numbers of the unit: never log it
static constexpr size_t INFO_LEN = 0x60;
static constexpr size_t INFO_DATE = 0x0C;
static constexpr size_t INFO_NAME = 0x10;
static constexpr size_t INFO_NAME_LEN = 0x20;

static constexpr uint32_t PROGRAM = 0x08004000;
static constexpr uint32_t RAM = 0x20000000;
static constexpr uint32_t RAM_SIZE = 0x18000;

static constexpr uint32_t ANSWER_MS = 500;
static constexpr unsigned MAX_TRIES = 20;
// The bootloader waits this long after a frame, then it starts the program
static constexpr uint32_t WINDOW_MS = 5000;
static constexpr uint32_t HOLD_MS = 1000;
static constexpr uint32_t SILENCE_MS = 6000;
// After a reset the bootloader hears nothing for at least 500 ms. So a reset
// between two blocks cannot hide between the sending of the first one and the
// answer to the second one.
static constexpr uint32_t ONE_RUN_MS = 400;
static constexpr uint32_t RESULT_MS = 100;
static constexpr unsigned RESULT_TRIES = 10;
static constexpr unsigned MAX_PARKINGS = 3;
static constexpr unsigned MAX_REWRITES = 3;
static constexpr unsigned MAX_ENDS = 2;

static uint16_t get16(const uint8_t* p) { return p[0] | p[1] << 8; }

static uint32_t get32(const uint8_t* p)
{
  return get16(p) | (uint32_t)get16(p + 2) << 16;
}

static void put32(uint8_t* p, uint32_t value)
{
  for (int i = 0; i < 4; i++) p[i] = value >> 8 * i;
}

// CRC-8/MAXIM
static uint8_t crc8(const uint8_t* p, size_t len)
{
  uint8_t crc = 0;
  while (len--) {
    crc ^= *p++;
    for (int i = 0; i < 8; i++) crc = crc & 1 ? crc >> 1 ^ 0x8C : crc >> 1;
  }
  return crc;
}

// As zlib
static uint32_t crc32Add(uint32_t crc, uint8_t byte)
{
  crc = ~crc ^ byte;
  for (int i = 0; i < 8; i++) crc = crc & 1 ? crc >> 1 ^ 0xEDB88320 : crc >> 1;
  return ~crc;
}

// ---- Frames

void BootFrameParser::drop(size_t count)
{
  size_ -= count;
  memmove(buffer_, buffer_ + count, size_);
}

void BootFrameParser::push(uint8_t byte)
{
  // Never full after next() has returned false
  if (size_ < sizeof(buffer_)) buffer_[size_++] = byte;
}

bool BootFrameParser::next()
{
  drop(frame_);
  frame_ = 0;
  while (size_) {
    if (buffer_[0] == SYNC_SHORT || buffer_[0] == SYNC_LONG) {
      head_ = buffer_[0] == SYNC_LONG ? 3 : 2;
      if (size_ < head_) return false;
      const size_t len = head_ == 3 ? get16(buffer_ + 1) : buffer_[1];
      if (len >= head_ + 4 && len <= sizeof(buffer_)) {
        if (size_ < len) return false;
        if (crc8(buffer_ + 1, len - 2) == buffer_[len - 1]) {
          frame_ = len;
          return true;
        }
      }
    }
    drop(1);
  }
  return false;
}

bool BootFrameParser::isAnswer() const
{
  return cmd() == CMD_INFO || cmd() == CMD_IAP;
}

// ---- Commands of the user

void RtIap::enter(const uint8_t* parkingPage)
{
  finish(ENTERING);
  parkingPage_ = parkingPage;
  hasOldProgram_ = false;
  wasWaiting_ = true;
  missed_ = 0;
  go(ENTER);
}

bool RtIap::read(uint8_t* area)
{
  if (state_ != READY) return false;
  finish(READING);
  area_ = area;
  percent_ = 0;
  go(COPY);
  return true;
}

bool RtIap::write(const uint8_t* image, size_t size, bool clearRest)
{
  if (state_ != READY || !size || size > AREA) return false;
  finish(WRITING);
  image_ = image;
  imageSize_ = size;
  // At least two: only a block of page 1 makes the bootloader write page 0
  total_ =
      clearRest ? AREA : std::max<uint32_t>((size + PAGE - 1) / PAGE, 2) * PAGE;
  percent_ = 0;
  ends_ = 0;
  park();
  return true;
}

bool RtIap::stop()
{
  if (state_ == WRITING) return false;
  finish(IDLE);
  return true;
}

// ---- Order of the phases

void RtIap::go(Phase phase, uint32_t at)
{
  phase_ = phase;
  at_ = at;
  tries_ = 0;
}

void RtIap::pause(uint32_t ms, uint32_t nowMs)
{
  pauseMs_ = ms;
  pauseStartMs_ = nowMs;
}

void RtIap::finish(State state)
{
  state_ = state;
  waiting_ = false;
  pauseMs_ = 0;
}

void RtIap::giveUp()
{
  switch (phase_) {
    case PARK:
      finish(hasOldProgram_ ? NO_ANSWER : FAILED);
      break;
    case PARK_WRITE:
    case PARK_CHECK:
      finish(FAILED);
      break;
    case PAGES:
    case PAGES_WRITE:
    case PAGES_CHECK:
    case PAGE_0:
      finish(PARKED);
      break;
    default:
      finish(NO_ANSWER);
  }
}

// Silence ends the wait of the bootloader, and it forgets the blocks that it
// has not written. Only above an old program: the MCU has no second window if
// page 0 is damaged.
void RtIap::dropBuffer(uint32_t nowMs)
{
  pause(SILENCE_MS, nowMs);
  go(ENTER);
}

void RtIap::hold(uint32_t nowMs)
{
  state_ = READY;
  pause(HOLD_MS, nowMs);
  go(HOLD);
}

void RtIap::park()
{
  parkings_ = 0;
  go(PARK);
}

// The bootloader may have lost the blocks so far
void RtIap::repeatPage0()
{
  at_ = 0;
  if (++tries_ > MAX_TRIES) giveUp();
}

void RtIap::checkedPage0(uint32_t nowMs)
{
  if (isParked_) {
    hasOldProgram_ = false;
    rewrites_ = 0;
    end_ = total_;
    if (ends_ >= MAX_ENDS)
      finish(PARKED);
    else
      go(PAGES, PAGE + BLOCK);  // the first block was that of PARK_WRITE
    return;
  }
  if (!isOld_) hasOldProgram_ = false;
  if (++parkings_ >= MAX_PARKINGS)
    finish(FAILED);
  else if (hasOldProgram_)
    // The bootloader now has a part of page 1. Another block of page 0 would
    // make it write that part below the old page 0.
    dropBuffer(nowMs);
  else
    // The old program is gone, silence would start a damaged one
    go(PARK);
}

void RtIap::setPercent(uint32_t percent)
{
  // Not back when a page is written again
  percent_ = std::max<uint32_t>(percent_, percent);
}

uint32_t RtIap::infoDate() const
{
  return get32(parser_.payload() + INFO_DATE);
}

// The bootloader adds this to the name at its start, and END removes it
bool RtIap::hasBootName() const
{
  static constexpr char END_OF_NAME[] = "-BOOT";
  static constexpr size_t LEN = sizeof(END_OF_NAME) - 1;
  const char* name = (const char*)parser_.payload() + INFO_NAME;
  const size_t len = strnlen(name, INFO_NAME_LEN);
  return len >= LEN && !memcmp(name + len - LEN, END_OF_NAME, LEN);
}

bool RtIap::isProgram(const uint8_t* page0)
{
  const uint32_t stack = get32(page0);
  const uint32_t start = get32(page0 + 4);
  return stack > RAM && stack <= RAM + RAM_SIZE && stack % 4 == 0 &&
         start % 2 == 1 && start > PROGRAM && start < PROGRAM + AREA;
}

// The answer to the last frame is there
void RtIap::good(uint32_t nowMs)
{
  const uint8_t* data = parser_.payload() + HEADER;
  switch (phase_) {
    case ENTER:
      phase_ = INFO;  // keeps the tries
      break;
    case INFO:
      if (nowMs - previousSentMs_ >= WINDOW_MS) {
        bad(nowMs);  // it can be the answer of a program
        break;
      }
      bootDate_ = infoDate();
      hasHadEnd_ = !hasBootName();
      go(hasOldProgram_ ? PARK : OLD_PAGE_0);
      break;
    case OLD_PAGE_0:
      memcpy(oldPage0_ + at_, data, BLOCK);
      go(OLD_PAGE_0, at_ + BLOCK);
      if (at_ < PAGE) break;
      hasOldProgram_ = isProgram(oldPage0_) && !hasHadEnd_ &&
                       memcmp(oldPage0_, parkingPage_, PAGE);
      if (hasOldProgram_ && wasWaiting_) {
        // It can still have blocks of a run that was stopped
        wasWaiting_ = hasOldProgram_ = false;
        dropBuffer(nowMs);
      } else {
        hold(nowMs);
      }
      break;
    case HOLD:
      hold(nowMs);
      break;
    case COPY:
      memcpy(area_ + at_, data, BLOCK);
      go(COPY, at_ + BLOCK);
      setPercent(at_ * 100 / AREA);
      if (at_ == AREA) hold(nowMs);
      break;
    case PARK:
    case PAGE_0:
      if (at_ && nowMs - previousSentMs_ > ONE_RUN_MS) {
        missed_++;
        repeatPage0();
        break;
      }
      at_ += BLOCK;
      if (at_ < PAGE) break;
      if (phase_ == PARK)
        go(PARK_WRITE, PAGE);
      else
        go(END);
      break;
    case PARK_WRITE:
      isParked_ = isOld_ = true;
      go(PARK_CHECK);
      break;
    case PARK_CHECK:
      isParked_ &= !memcmp(data, parkingPage_ + at_, BLOCK);
      isOld_ &= !memcmp(data, oldPage0_ + at_, BLOCK);
      go(PARK_CHECK, at_ + BLOCK);
      if (at_ == PAGE) checkedPage0(nowMs);
      break;
    case PAGES:
      go(PAGES, at_ + BLOCK);
      setPercent(at_ * 50 / total_);
      if (at_ == end_) go(PAGES_WRITE);
      break;
    case PAGES_WRITE:
      go(PAGES_CHECK, rewrites_ ? end_ - PAGE : PAGE);
      break;
    case PAGES_CHECK: {
      uint8_t block[BLOCK];
      fillBlock(block);
      if (!memcmp(data, block, BLOCK)) {
        go(PAGES_CHECK, at_ + BLOCK);
        setPercent(50 + at_ * 50 / total_);
        if (at_ % PAGE == 0) rewrites_ = 0;
        if (at_ == total_) go(PAGE_0);
      } else if (++rewrites_ > MAX_REWRITES) {
        finish(PARKED);
      } else {
        const uint32_t page = at_ / PAGE * PAGE;
        end_ = page + PAGE;
        go(PAGES, page);
      }
      break;
    }
    case END:
      go(RESULT);
      break;
    case RESULT:
      if (infoDate() != bootDate_) {
        finish(WRITTEN);  // the program answers
      } else {
        // Its check of the image has failed, or END was lost
        ends_++;
        percent_ = 0;
        park();
      }
      break;
  }
}

// The last frame was refused, or no answer has come
void RtIap::bad(uint32_t nowMs)
{
  missed_++;
  switch (phase_) {
    case PARK:
    case PAGE_0:
      repeatPage0();
      break;
    case HOLD:
      hold(nowMs);
      break;
    case END:
      // Never twice: it would reset an original firmware that already runs
      go(RESULT);
      break;
    case RESULT:
      if (++tries_ >= RESULT_TRIES) finish(WRITTEN);
      break;
    case ENTER:
      // It would have answered the first frame
      if (!tries_) wasWaiting_ = false;
      if (++tries_ >= MAX_TRIES) giveUp();
      break;
    case INFO:
      phase_ = ENTER;
      [[fallthrough]];
    default:
      if (++tries_ >= MAX_TRIES) giveUp();
  }
}

// ---- Bytes

// The data for the block at at_
void RtIap::fillBlock(uint8_t* data) const
{
  if (phase_ == PARK || phase_ == PAGES_WRITE) {
    memcpy(data, parkingPage_ + at_, BLOCK);
    return;
  }
  memset(data, 0xFF, BLOCK);
  if (at_ < imageSize_)
    memcpy(data, image_ + at_, std::min(BLOCK, imageSize_ - at_));
}

// Sub-command, a zero, length, 4 zeros, CRC-32 of each 64 KB
void RtIap::fillEnd(uint8_t* p) const
{
  const uint32_t length = (imageSize_ + 3) / 4 * 4;
  memset(p, 0, END_LEN);
  p[0] = SUB_END;
  put32(p + 2, length);
  uint32_t crc = 0;
  for (uint32_t i = 0; i < length; i++) {
    crc = crc32Add(crc, i < imageSize_ ? image_[i] : 0xFF);
    if ((i + 1) % END_CHUNK == 0 || i + 1 == length) {
      put32(p + 10 + i / END_CHUNK * 4, crc);
      crc = 0;
    }
  }
}

size_t RtIap::tx(uint8_t (&frame)[MAX_FRAME], uint32_t nowMs)
{
  if (waiting_) {
    if (nowMs - sentMs_ < (phase_ == RESULT ? RESULT_MS : ANSWER_MS)) return 0;
    waiting_ = false;
    bad(nowMs);
  }
  if (state_ == IDLE || state_ > WRITING) return 0;
  if (nowMs - pauseStartMs_ < pauseMs_) return 0;
  pauseMs_ = 0;

  uint8_t cmd = CMD_IAP;
  uint8_t* p = request_;
  size_t len = HEADER;
  memset(p, 0, HEADER);
  put32(p + 1, at_);
  switch (phase_) {
    case ENTER:  // no data: the bootloader answers and changes nothing
      p[0] = SUB_WRITE;
      break;
    case INFO:
    case HOLD:
    case RESULT:
      cmd = CMD_INFO;
      len = 0;
      break;
    case END:
      fillEnd(p);
      len = END_LEN;
      break;
    default:
      // Never outside the area of the program
      if (at_ > AREA - BLOCK) {
        giveUp();
        return 0;
      }
      p[5] = BLOCK;
      if (phase_ == OLD_PAGE_0 || phase_ == COPY || phase_ == PARK_CHECK ||
          phase_ == PAGES_CHECK) {
        p[0] = SUB_READ;
      } else {
        p[0] = SUB_WRITE;
        fillBlock(p + HEADER);
        p[8] = crc8(p + HEADER, BLOCK);
        len += BLOCK;
      }
  }

  frame[0] = SYNC_SHORT;
  frame[1] = len + 6;
  frame[2] = cmd;
  frame[3] = ADDR_APP;
  frame[4] = ADDR_MCU;
  memcpy(frame + 5, p, len);
  frame[len + 5] = crc8(frame + 1, len + 4);

  parser_.reset();
  waiting_ = true;
  previousSentMs_ = sentMs_;
  sentMs_ = nowMs;
  return len + 6;
}

// An echo of our own frame has another length than the answer
RtIap::Answer RtIap::check() const
{
  const uint8_t* p = parser_.payload();
  const size_t len = parser_.len();
  if (phase_ == INFO || phase_ == HOLD || phase_ == RESULT)
    return parser_.cmd() == CMD_INFO && len == INFO_LEN ? GOOD : NONE;
  if (parser_.cmd() != CMD_IAP || !len || p[0] != request_[0]) return NONE;
  if (p[0] == SUB_END) return len == END_ANSWER_LEN ? GOOD : NONE;
  if (len < HEADER || memcmp(p + 1, request_ + 1, 4)) return NONE;
  const bool isSameLen = !memcmp(p + 5, request_ + 5, 2);
  if (p[0] == SUB_READ)
    return isSameLen && len == HEADER + BLOCK && crc8(p + HEADER, BLOCK) == p[8]
               ? GOOD
               : NONE;
  if (len != HEADER) return NONE;
  return isSameLen && p[8] == request_[8] ? GOOD : BAD;
}

void RtIap::rx(const uint8_t* data, size_t len, uint32_t nowMs)
{
  while (len--) {
    parser_.push(*data++);
    while (parser_.next()) {
      const Answer answer = waiting_ ? check() : NONE;
      if (answer == NONE) continue;
      waiting_ = false;
      if (answer == GOOD)
        good(nowMs);
      else
        bad(nowMs);
    }
  }
}
