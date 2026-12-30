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

// rtif_ui_port.h over the serial device to the RC MCU.
// The environment variable RTIF_PORT has the name of another device.

#include "rt_serial_port.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/serial.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include <mutex>

#if defined(__ANDROID__)
#include <android/log.h>
#endif

#include "os/time.h"
#include "rtif/ui/rtif_ui_port.h"

static constexpr uint32_t REOPEN_MS = 100;
static constexpr uint32_t COUNTS_MS = 60000;
static constexpr uint32_t LISTEN_MS = 1000;
static constexpr int ORIGINAL_FRAMES = 3;  // within LISTEN_MS; it sends 160/s
static constexpr uint32_t SILENT_MS = 15000;

// For all below: the GUI thread and the link thread
static std::mutex mutex;

static int fd = -1;
static uint32_t triedMs;
static int lastError;
static uint32_t countedMs;

static RtPortMode mode;
static uint32_t modeMs;  // start of it
static RtIap iap;
static RtIap::State loggedState;
static bool wasOriginal;  // before FLASH, and it may still be there

// Which program sends?
static BootFrameParser parser;
static uint32_t frameMs[ORIGINAL_FRAMES];
static unsigned frames;
static bool hasHeard;
static uint32_t firstByteMs;
static uint32_t lastByteMs;

static void log(const char* format, ...)
{
  va_list args;
  va_start(args, format);
#if defined(__ANDROID__)
  __android_log_vprint(ANDROID_LOG_INFO, "rt_port", format, args);
#else
  fputs("rt_port: ", stderr);
  vfprintf(stderr, format, args);
  fputc('\n', stderr);
#endif
  va_end(args);
}

static bool setup()
{
  termios tio;
  if (tcgetattr(fd, &tio)) return false;
  cfmakeraw(&tio);
  tio.c_iflag = 0;  // cfmakeraw() leaves some flow control, which can stop us
  tio.c_cflag |= CLOCAL | CREAD;
  tio.c_cflag &= ~(CSTOPB | CRTSCTS);
  cfsetispeed(&tio, B921600);
  cfsetospeed(&tio, B921600);
  return !tcsetattr(fd, TCSANOW, &tio) && !tcflush(fd, TCIOFLUSH);
}

static void closePort()
{
  if (fd >= 0) {
    // The mark stays with the device while another program has it open
    ioctl(fd, TIOCNXCL);
    close(fd);
  }
  fd = -1;
}

static void openPort()
{
  const char* path = getenv("RTIF_PORT");
  if (!path) path = "/dev/ttyS0";
  triedMs = time_get_ms();
  fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
  int error = 0;
  if (fd < 0 || !setup()) {
    error = errno;
    closePort();
  }
  if (!error || error != lastError)
    log("open(%s): %s", path, error ? strerror(error) : "ok");
  lastError = error;
  // Keeps other apps away from the port, but not root
  if (!error && ioctl(fd, TIOCEXCL)) log("TIOCEXCL: %s", strerror(errno));
}

// The errors that the driver has counted since the start of Android
static void logCounts()
{
  static bool isLogged, isMissing;
  static serial_icounter_struct logged;
  if (time_get_ms() - countedMs < COUNTS_MS) return;
  countedMs = time_get_ms();
  serial_icounter_struct now = {};
  if (ioctl(fd, TIOCGICOUNT, &now)) {
    if (!isMissing) log("TIOCGICOUNT: %s", strerror(errno));
    isMissing = true;
    return;
  }
  if (isLogged && now.overrun == logged.overrun && now.frame == logged.frame &&
      now.parity == logged.parity && now.buf_overrun == logged.buf_overrun)
    return;
  log("received %u bytes, errors: overrun %d, frame %d, parity %d, buffer %d",
      (unsigned)now.rx, now.overrun, now.frame, now.parity, now.buf_overrun);
  isLogged = true;
  logged = now;
}

static bool failed(ssize_t result)
{
  return result == 0 || (result < 0 && errno != EAGAIN && errno != EINTR);
}

static size_t readPort(uint8_t* data, size_t size)
{
  if (fd < 0) {
    if (time_get_ms() - triedMs < REOPEN_MS) return 0;
    openPort();
    if (fd < 0) return 0;
  }
  logCounts();
  const ssize_t n = read(fd, data, size);
  if (n > 0) return n;
  if (failed(n)) {
    log("device lost");
    closePort();
  }
  return 0;
}

static void writePort(const uint8_t* data, size_t len)
{
  // A frame that does not fit is lost, the sender repeats it if it matters
  if (fd >= 0 && failed(write(fd, data, len))) {
    log("device lost");
    closePort();
  }
}

// ---- Modes

static void listen()
{
  mode = RtPortMode::LISTENING;
  modeMs = lastByteMs = time_get_ms();
  hasHeard = false;
  frames = 0;
  parser.reset();
}

static void giveToOriginal()
{
  log("original firmware");
  mode = RtPortMode::ORIGINAL;
  closePort();
}

static void hear(const uint8_t* data, size_t len)
{
  const uint32_t nowMs = time_get_ms();
  if (!hasHeard) firstByteMs = nowMs;
  hasHeard = true;
  lastByteMs = nowMs;
  while (len--) {
    parser.push(*data++);
    while (parser.next()) {
      // The bootloader sends only answers
      if (parser.src() != 2 || parser.dst() != 4 || parser.isAnswer()) continue;
      uint32_t& oldest = frameMs[(frames + 1) % ORIGINAL_FRAMES];
      frameMs[frames++ % ORIGINAL_FRAMES] = nowMs;
      if (frames >= ORIGINAL_FRAMES && nowMs - oldest <= LISTEN_MS) {
        giveToOriginal();
        return;
      }
    }
  }
}

// Does not stand still while Android sleeps: the bootloader does not either
static uint32_t bootMs()
{
  timespec t = {};
  clock_gettime(CLOCK_BOOTTIME, &t);
  return (uint32_t)(t.tv_sec * 1000ull + t.tv_nsec / 1000000);
}

static void flashStep(uint8_t* data, size_t size)
{
  uint32_t nowMs;
  size_t len;
  do {
    // Before the read: a frame must not count as sent later than it was
    nowMs = bootMs();
    len = readPort(data, size);
    iap.rx(data, len, bootMs());
    if (len && iap.state() == RtIap::WRITTEN) hear(data, len);
  } while (len && mode == RtPortMode::FLASH);

  uint8_t frame[RtIap::MAX_FRAME];
  if (const size_t frameLen = iap.tx(frame, nowMs)) writePort(frame, frameLen);

  if (iap.state() == loggedState) return;
  loggedState = iap.state();
  // FAILED, too: nobody knows what is in page 0
  if (loggedState >= RtIap::WRITTEN) wasOriginal = false;
  static const char* const names[] = {
      "idle",      "entering", "ready",  "reading", "writing",
      "no answer", "written",  "parked", "failed"};
  log("flash: %s, %u frames without an answer", names[loggedState],
      iap.missed());
}

// ---- rtif_ui_port.h

void rtPortOpen()
{
  std::lock_guard<std::mutex> lock(mutex);
  lastError = 0;
  countedMs = time_get_ms();
  iap = RtIap();
  loggedState = RtIap::IDLE;
#if defined(RT_UPDATE)
  mode = RtPortMode::CLOSED;
#else
  listen();
  openPort();
#endif
}

void rtPortClose()
{
  std::lock_guard<std::mutex> lock(mutex);
  closePort();
}

size_t rtPortRead(uint8_t* data, size_t size)
{
  std::lock_guard<std::mutex> lock(mutex);
  switch (mode) {
    case RtPortMode::LISTENING:
      if (const size_t len = readPort(data, size)) hear(data, len);
      if (mode == RtPortMode::LISTENING && time_get_ms() - modeMs >= LISTEN_MS)
        mode = RtPortMode::LINK;
      break;
    case RtPortMode::LINK:
      if (const size_t len = readPort(data, size)) {
        // The MCU can start later than we do, or again with another program
        if (time_get_ms() - lastByteMs >= LISTEN_MS) hasHeard = false;
        if (!hasHeard || time_get_ms() - firstByteMs < LISTEN_MS)
          hear(data, len);
        lastByteMs = time_get_ms();
        if (mode == RtPortMode::LINK) return len;
      }
      break;
    case RtPortMode::CLOSED:
    case RtPortMode::ORIGINAL:
      break;
    case RtPortMode::FLASH:
      flashStep(data, size);
      break;
  }
  return 0;
}

void rtPortWrite(const uint8_t* data, size_t len)
{
  std::lock_guard<std::mutex> lock(mutex);
  if (mode == RtPortMode::LINK) writePort(data, len);
}

bool rtPortTxIdle()
{
  std::lock_guard<std::mutex> lock(mutex);
  int queued = 0;
  return mode == RtPortMode::LINK && fd >= 0 &&
         (ioctl(fd, TIOCOUTQ, &queued) || queued == 0);
}

// ---- rt_serial_port.h

RtPortStatus rtPortStatus()
{
  std::lock_guard<std::mutex> lock(mutex);
  return {mode, fd < 0 ? lastError : 0,
          mode == RtPortMode::LINK && time_get_ms() - lastByteMs >= SILENT_MS,
          iap.state(), iap.percent()};
}

void rtPortStart()
{
  std::lock_guard<std::mutex> lock(mutex);
  if (mode != RtPortMode::CLOSED) return;
  listen();
  openPort();
}

void rtPortFlashEnter(const uint8_t* parkingPage)
{
  std::lock_guard<std::mutex> lock(mutex);
  if (iap.state() == RtIap::WRITING) return;
  if (mode != RtPortMode::FLASH) wasOriginal = mode == RtPortMode::ORIGINAL;
  mode = RtPortMode::FLASH;
  iap.enter(parkingPage);
}

bool rtPortFlashPage0(uint8_t* page)
{
  std::lock_guard<std::mutex> lock(mutex);
  if (iap.state() != RtIap::READY) return false;
  memcpy(page, iap.page0(), RtIap::PAGE);
  return true;
}

bool rtPortFlashRead(uint8_t* area)
{
  std::lock_guard<std::mutex> lock(mutex);
  return iap.read(area);
}

bool rtPortFlashWrite(const uint8_t* image, size_t size, bool clearRest)
{
  std::lock_guard<std::mutex> lock(mutex);
  return iap.write(image, size, clearRest);
}

bool rtPortFlashEnd()
{
  std::lock_guard<std::mutex> lock(mutex);
  if (!iap.stop()) return false;
  if (mode != RtPortMode::FLASH) return true;
  // The original firmware starts again too late to be heard
  if (wasOriginal)
    giveToOriginal();
  else
    listen();
  return true;
}
