/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include <QByteArray>
#include <QList>
#include <QPair>

// AppKit/CoreUI size SF Symbol images wrongly when the C numeric locale uses
// a decimal comma (seen on macOS 27: NSAlert aborts, menu checkmarks shrink).
// QApplication calls setlocale(LC_ALL, "") and AppKit caches the checkmark
// while it is constructed, so LC_NUMERIC must be "C" in the environment first.
class NumericLocaleEnvGuard
{
 public:
  NumericLocaleEnvGuard()
  {
#ifdef Q_OS_MACOS
    const QByteArray all = qgetenv("LC_ALL");
    save("LC_ALL");
    save("LC_NUMERIC");
    if (!all.isEmpty()) {
      for (const char *cat : {"LC_COLLATE", "LC_CTYPE", "LC_MESSAGES",
                              "LC_MONETARY", "LC_TIME"}) {
        save(cat);
        qputenv(cat, all);  // LC_ALL overrode these anyway
      }
    }
    qunsetenv("LC_ALL");
    qputenv("LC_NUMERIC", "C");
#endif
  }

  NumericLocaleEnvGuard(const NumericLocaleEnvGuard &) = delete;
  NumericLocaleEnvGuard &operator=(const NumericLocaleEnvGuard &) = delete;

  // Call once QApplication exists: the process locale is already set, and
  // child processes get the user's own environment back.
  void restore()
  {
    for (const auto &v : saved) {
      if (v.second.isNull())
        qunsetenv(v.first);
      else
        qputenv(v.first, v.second);
    }
    saved.clear();
  }

 private:
  void save(const char *name)
  {
    saved.append({name, qEnvironmentVariableIsSet(name) ? qgetenv(name)
                                                        : QByteArray()});
  }

  QList<QPair<const char *, QByteArray>> saved;
};
