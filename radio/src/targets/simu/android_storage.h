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

// The folder of the Android app: /sdcard/EdgeTX. Android 10 and later does not
// give it to this app, which then uses its own folder in Android/data.

#include <string>

// What the storage needs from Android and from the window
class StorageHost
{
 public:
  virtual ~StorageHost() = default;

  // <root>/Android/data/<id>/files, empty: Android does not say
  virtual std::string filesPath() = 0;
  virtual bool isMounted() = 0;  // for reading and writing
  virtual bool hasPermission() = 0;
  virtual void askPermission() = 0;  // returns at once

  enum Answer { AGAIN, QUIT, NONE };
  // Shows a page with the buttons Again and Quit. NONE: no answer for one
  // second.
  virtual Answer ask(const std::string& text) = 0;
};

// Returns when the folder can be used. False: the app has to end, and no file
// may be read or written.
bool openAndroidStorage(StorageHost& host, int androidVersion,
                        std::string& folder);
