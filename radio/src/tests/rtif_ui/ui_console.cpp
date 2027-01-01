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

// The UI role as a program without a window, in real time and with its serial
// port, for a script that plays the user.
//
// usage: ui-console SDCARD
//
// Commands on stdin, each one gets one line that begins with "= " as
// its answer. EdgeTX prints other lines.
//   tree             the objects on the screen, see simuUiTreeData()
//   touch X Y        for 100 ms
//   drag X FROM TO   up or down
//   back             the Back key
//   power CHARGER PERCENT
//   app ACTIVE       the original app. At the start: environment ACTIVE_APP
//   android          how often its settings were opened, and whether this app
//                    starts with the radio (-1: not set)
//   shot FILE        the screen, RGB565

#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "edgetx.h"
#include "rt_update.h"
#include "targets/simu/simulib.h"

static std::atomic<bool> hasCharger{true};
static std::atomic<int> battery{100};

bool rtUpdateHasCharger(int& percent)
{
  percent = battery;
  return hasCharger;
}

static std::atomic<bool> isAppActive{getenv("ACTIVE_APP") != nullptr};
static std::atomic<int> openedSettings{0};
static std::atomic<int> startsWithRadio{-1};

bool rtUpdateIsAppActive(const char*) { return isAppActive; }
void rtUpdateOpenAppSettings(const char*) { openedSettings++; }
void rtUpdateStartWithRadio(bool on) { startsWithRadio = on; }

// With NO_DIRECTORY_SYNC in the environment it fails for a directory
extern "C" int __real_fsync(int fd);
extern "C" int __wrap_fsync(int fd)
{
  struct stat info;
  if (getenv("NO_DIRECTORY_SYNC") && !fstat(fd, &info) &&
      S_ISDIR(info.st_mode)) {
    errno = EIO;
    return -1;
  }
  return __real_fsync(fd);
}

uint16_t simuGetAnalog(uint8_t) { return 2048; }  // the RT has the inputs
void simuQueueAudio(const uint8_t*, uint32_t) {}
void simuTrace(const char*) {}
void simuLcdNotify() { simuLcdFlushed(); }

static void waitMs(int ms)
{
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

int main(int argc, char* argv[])
{
  if (argc != 2) return 2;
  simuInit();
  simuFatfsSetPaths(argv[1], nullptr);
  simuStart();

  std::string command;
  while (std::cin >> command) {
    std::string answer = "\n= ";
    if (command == "tree") {
      while (!simuUiTreeRequest(SIMU_UI_TREE_SKIP_HIDDEN)) waitMs(1);
      while (!simuUiTreeReady()) waitMs(1);
      answer.append(simuUiTreeData(), simuUiTreeSize());
    } else if (command == "touch") {
      int x, y;
      std::cin >> x >> y;
      simuTouchDown(x, y);
      waitMs(100);
      simuTouchUp();
      waitMs(100);
    } else if (command == "drag") {
      int x, y, to;
      std::cin >> x >> y >> to;
      const int step = to < y ? -10 : 10;
      for (; (to - y) * step > 0; y += step) {
        simuTouchDown(x, y);
        waitMs(20);
      }
      waitMs(200);  // no throw
      simuTouchUp();
      waitMs(100);
    } else if (command == "back") {
      simuSetKey(KEY_EXIT, true);
      waitMs(100);
      simuSetKey(KEY_EXIT, false);
      waitMs(100);
    } else if (command == "power") {
      int percent;
      bool charger;
      std::cin >> charger >> percent;
      hasCharger = charger;
      battery = percent;
    } else if (command == "app") {
      bool active;
      std::cin >> active;
      isAppActive = active;
    } else if (command == "android") {
      answer += std::to_string(openedSettings) + " " +
                std::to_string(startsWithRadio);
    } else if (command == "shot") {
      std::string name;
      std::cin >> name;
      std::vector<uint8_t> pixels(LCD_W * LCD_H * sizeof(pixel_t));
      simuLcdCopy(pixels.data(), pixels.size());
      std::ofstream(name, std::ios::binary)
          .write((const char*)pixels.data(), pixels.size());
    } else {
      return 2;
    }
    std::cout << answer + "\n" << std::flush;
  }
  _exit(0);
}
