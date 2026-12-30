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

#include "android_storage.h"

#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>

static constexpr int ANDROID_10 = 29;

static const char TEXT_RF[] =
    "\n\nThe radio goes on with its last model. RF can be on, and there are "
    "no alarms.";
static const char TEXT_NOT_NOW[] = "EdgeTX cannot read its files now.";

enum Kind { MISSING, FOLDER, OTHER, UNREADABLE };

// Only "does not exist" is missing: storage that is not ready yet must not
// look like a new installation
static Kind kindOf(const std::string& path)
{
  struct stat info;
  if (stat(path.c_str(), &info)) return errno == ENOENT ? MISSING : UNREADABLE;
  if (!S_ISDIR(info.st_mode)) return OTHER;
  DIR* dir = opendir(path.c_str());
  if (!dir) return UNREADABLE;
  closedir(dir);
  return FOLDER;
}

// Returns what is wrong, empty: the folder is ready
static std::string prepareFolder(StorageHost& host, bool isOwnFolder,
                                 std::string& folder)
{
  // Android makes this folder, so without it the storage is not ready
  const std::string files = host.filesPath();
  if (!host.isMounted() || kindOf(files) != FOLDER) return TEXT_NOT_NOW;
  if (isOwnFolder) {
    folder = files;
    return "";
  }
  const size_t data = files.rfind("/Android/data/");
  if (data == std::string::npos) return TEXT_NOT_NOW;
  const std::string path = files.substr(0, data) + "/EdgeTX";
  switch (kindOf(path)) {
    case MISSING:
      if (mkdir(path.c_str(), 0770))
        return "The folder could not be made.\n" + path + ": " +
               strerror(errno);
      break;
    case FOLDER:
      break;
    case OTHER:
      return "/sdcard/EdgeTX is not a folder. Rename it.";
    case UNREADABLE:
      return TEXT_NOT_NOW;
  }
  folder = path;
  return "";
}

bool openAndroidStorage(StorageHost& host, int androidVersion,
                        std::string& folder)
{
  const bool isOwnFolder = androidVersion >= ANDROID_10;
  bool hasAsked = false;
  while (true) {
    std::string text;
    if (isOwnFolder || host.hasPermission()) {
      text = prepareFolder(host, isOwnFolder, folder);
      if (text.empty()) return true;
    } else {
      if (!hasAsked) host.askPermission();
      hasAsked = true;
      text =
          "EdgeTX needs access to its files in /sdcard/EdgeTX. Allow "
          "\"Storage\" for EdgeTX in the settings of Android.";
    }
    switch (host.ask(text + TEXT_RF)) {
      case StorageHost::QUIT:
        return false;
      case StorageHost::AGAIN:
        hasAsked = false;
        break;
      case StorageHost::NONE:
        break;
    }
  }
}
