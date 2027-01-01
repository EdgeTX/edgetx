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

#include "rt_original.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <vector>

#include "myeeprom.h"
#include "rt_bundle.h"
#include "rt_iap.h"
#include "rtif/rt_image.h"
#include "sdcard.h"
#include "targets/simu/simulib.h"

static constexpr char ORIGINAL[] = "original-";
static constexpr char UNVERIFIED[] = "unverified-";
static constexpr char TEMPORARY[] = FIRMWARES_PATH "/original.tmp";

static bool hasPrefix(const std::string& name, const char* prefix)
{
  return !name.compare(0, strlen(prefix), prefix);
}

static std::string pathOf(const std::string& name)
{
  return FIRMWARES_PATH "/" + name;
}

static std::string nameOf(const char* prefix, const uint8_t* data, size_t size)
{
  char name[32];
  snprintf(name, sizeof(name), "%s%08x.bin", prefix,
           (unsigned)~rtif::crc32Add(~0u, data, size));
  return name;
}

static std::vector<std::string> list(const char* prefix)
{
  std::vector<std::string> names;
  DIR dir;
  if (f_opendir(&dir, FIRMWARES_PATH) != FR_OK) return names;
  FILINFO info;
  while (f_readdir(&dir, &info) == FR_OK && info.fname[0])
    if (hasPrefix(info.fname, prefix)) names.push_back(info.fname);
  f_closedir(&dir);
  return names;
}

// Empty: not readable, or no program
static std::vector<uint8_t> load(const std::string& path)
{
  std::vector<uint8_t> data(RtIap::AREA + 1);
  FIL file;
  UINT size = 0;
  if (f_open(&file, path.c_str(), FA_READ) != FR_OK) return {};
  if (f_read(&file, data.data(), data.size(), &size) != FR_OK ||
      size > RtIap::AREA)
    size = 0;
  f_close(&file);
  data.resize(size);
  return data;
}

// The name has the CRC of the content, and it is a program, but not ours
static std::vector<RtOriginal> copies(const char* prefix)
{
  std::vector<RtOriginal> result;
  for (const std::string& name : list(prefix)) {
    std::vector<uint8_t> data = load(pathOf(name));
    if (data.size() < RtIap::PAGE ||
        name != nameOf(prefix, data.data(), data.size()) ||
        !RtIap::isProgram(data.data()) || rtBundleIsOurs(data.data()))
      continue;
    result.push_back({pathOf(name), std::move(data)});
  }
  return result;
}

std::vector<RtOriginal> rtOriginals()
{
  std::vector<RtOriginal> result = copies(ORIGINAL);
  for (RtOriginal& copy : copies(UNVERIFIED)) result.push_back(std::move(copy));
  return result;
}

std::string rtOriginalFind()
{
  const std::vector<RtOriginal> all = rtOriginals();
  return all.empty() ? std::string() : all[0].path;
}

// A copy with which the program area begins
static std::string find(const char* prefix, const uint8_t* area)
{
  for (const RtOriginal& copy : copies(prefix))
    if (!memcmp(area, copy.data.data(), copy.data.size())) return copy.path;
  return {};
}

// Else a loss of the supply can undo f_rename(), which syncs only the file
static bool syncDirectory()
{
  const int fd = open(simuFatfsGetRealPath(FIRMWARES_PATH).c_str(),
                      O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (fd < 0) return false;
  const bool ok = !fsync(fd);
  close(fd);
  return ok;
}

static bool write(const uint8_t* data, size_t size)
{
  FIL file;
  UINT written;
  if (f_open(&file, TEMPORARY, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
    return false;
  f_write(&file, data, size, &written);
  return f_close(&file) == FR_OK && written == size;
}

std::string rtOriginalStore(const uint8_t* area, bool isRecognised)
{
  std::string path = find(ORIGINAL, area);
  if (path.empty() && !isRecognised) path = find(UNVERIFIED, area);
  // Perhaps this has failed when the copy was made
  if (!path.empty()) return syncDirectory() ? path : std::string();

  size_t size = RtIap::AREA;
  while (size && area[size - 1] == 0xFF) size--;
  const std::string name =
      nameOf(isRecognised ? ORIGINAL : UNVERIFIED, area, size);
  path = pathOf(name);
  if (sdCheckAndCreateDirectory(FIRMWARES_PATH)) return {};
  if (!write(area, size) || f_rename(TEMPORARY, path.c_str()) != FR_OK) {
    f_unlink(TEMPORARY);
    return {};
  }
  const std::vector<uint8_t> data = load(path);
  if (!syncDirectory() || data.size() != size ||
      memcmp(data.data(), area, size))
    return {};
  if (isRecognised) {
    for (const std::string& old : list(ORIGINAL))
      if (old != name) f_unlink(pathOf(old).c_str());
    f_unlink(pathOf(nameOf(UNVERIFIED, area, size)).c_str());
  }
  return path;
}

bool rtOriginalIsUnverified(const std::string& path)
{
  return hasPrefix(path, pathOf(UNVERIFIED).c_str());
}
