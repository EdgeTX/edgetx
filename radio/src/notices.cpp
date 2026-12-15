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

#include "notices.h"

#include <atomic>

// A slot is empty (text is null), being written or read (text is BUSY), or
// holds a notice. It changes hands with a compare-and-swap, so several tasks
// can post while the presenter takes, with no lock and no critical section.
struct NoticeSlot {
  std::atomic<const char*> text;
  const char* info;
};

static NoticeSlot slots[NOTICE_LEVELS];
static const char BUSY[] = "";

bool noticePost(const char* text, const char* info, NoticeLevel level)
{
  if (!text) return false;

  NoticeSlot& slot = slots[level];
  const char* expected = nullptr;
  if (!slot.text.compare_exchange_strong(expected, BUSY)) return false;

  slot.info = info;
  slot.text.store(text);
  return true;
}

bool noticeTake(Notice& notice)
{
  for (int level = NOTICE_LEVELS - 1; level >= 0; level--) {
    NoticeSlot& slot = slots[level];
    const char* text = slot.text.load();
    if (!text || text == BUSY) continue;
    if (slot.text.compare_exchange_strong(text, BUSY)) {
      notice = {text, slot.info, (NoticeLevel)level};
      slot.text.store(nullptr);
      return true;
    }
  }
  return false;
}

uint8_t noticesPending()
{
  uint8_t n = 0;
  for (auto& slot : slots) {
    const char* text = slot.text.load();
    n += (text && text != BUSY);
  }
  return n;
}

void noticesReset()
{
  Notice n;
  while (noticeTake(n)) {}
}
