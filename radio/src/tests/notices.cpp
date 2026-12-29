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

#include "gtests.h"
#include "notices.h"

#include <atomic>
#include <thread>

static const char* const A = "first";
static const char* const B = "second";
static const char* const C = "third";

TEST(Notices, emptySlots)
{
  noticesReset();
  Notice n;
  EXPECT_FALSE(noticeTake(n));
  EXPECT_EQ(noticesPending(), 0);
}

TEST(Notices, postAndTake)
{
  noticesReset();
  EXPECT_TRUE(noticePost(A, "info"));
  EXPECT_EQ(noticesPending(), 1);

  Notice n;
  ASSERT_TRUE(noticeTake(n));
  EXPECT_EQ(n.text, A);
  EXPECT_STREQ(n.info, "info");
  EXPECT_EQ(n.level, NOTICE_CAUTION);
  EXPECT_FALSE(noticeTake(n));
}

TEST(Notices, warningBeforeCautionBeforeAdvisory)
{
  noticesReset();
  EXPECT_TRUE(noticePost(A, nullptr, NOTICE_ADVISORY));
  EXPECT_TRUE(noticePost(B, nullptr, NOTICE_CAUTION));
  EXPECT_TRUE(POPUP_WARNING_ON_UI_TASK(C));
  EXPECT_EQ(noticesPending(), 3);

  Notice n;
  ASSERT_TRUE(noticeTake(n));
  EXPECT_EQ(n.text, C);
  EXPECT_EQ(n.level, NOTICE_WARNING);
  ASSERT_TRUE(noticeTake(n));
  EXPECT_EQ(n.text, B);
  ASSERT_TRUE(noticeTake(n));
  EXPECT_EQ(n.text, A);
}

TEST(Notices, oneWaitingPerLevel)
{
  noticesReset();
  EXPECT_TRUE(noticePost(A));
  // a second caution is refused while the first waits, whatever its text
  EXPECT_FALSE(noticePost(A));
  EXPECT_FALSE(noticePost(B));
  // another level is unaffected
  EXPECT_TRUE(noticePost(C, nullptr, NOTICE_WARNING));
  EXPECT_EQ(noticesPending(), 2);

  // once taken, the level is free again
  Notice n;
  ASSERT_TRUE(noticeTake(n));
  EXPECT_EQ(n.text, C);
  ASSERT_TRUE(noticeTake(n));
  EXPECT_EQ(n.text, A);
  EXPECT_TRUE(noticePost(B));
}

TEST(Notices, nullTextIsRefused)
{
  noticesReset();
  EXPECT_FALSE(noticePost(nullptr));
  EXPECT_EQ(noticesPending(), 0);
}

// The slot is freed when the presenter takes the notice, not when the pilot
// dismisses it: a producer can post the next one while the first is on
// screen, and it waits in the slot until the presenter is free.
TEST(Notices, postWhileShownIsAccepted)
{
  noticesReset();
  EXPECT_TRUE(noticePost(A, nullptr, NOTICE_WARNING));

  Notice shown;
  ASSERT_TRUE(noticeTake(shown));  // now on screen, not yet dismissed
  EXPECT_TRUE(noticePost(B, nullptr, NOTICE_WARNING));
  EXPECT_EQ(noticesPending(), 1);

  Notice next;
  ASSERT_TRUE(noticeTake(next));  // after the dismissal
  EXPECT_EQ(shown.text, A);
  EXPECT_EQ(next.text, B);
}

// Two producer tasks (say telemetry and the SD logger) post to the same
// levels while the presenter takes. Every accepted notice is taken exactly
// once, and its text and info always come from the same post.
TEST(Notices, twoProducersAndPresenter)
{
  noticesReset();

  static const char* const textA = "producer A";
  static const char* const infoA = "info A";
  static const char* const textB = "producer B";
  static const char* const infoB = "info B";
  const int perProducer = 5000;

  std::atomic<int> producersDone{0};
  int takenA = 0, takenB = 0, mismatched = 0;

  auto producer = [&](const char* text, const char* info) {
    for (int i = 0; i < perProducer; i++) {
      // alternate levels so both contend for the same slots
      NoticeLevel level = (i & 1) ? NOTICE_WARNING : NOTICE_CAUTION;
      while (!noticePost(text, info, level)) std::this_thread::yield();
    }
    producersDone++;
  };

  std::thread a(producer, textA, infoA);
  std::thread b(producer, textB, infoB);

  Notice n;
  while (producersDone < 2 || noticesPending() > 0) {
    if (!noticeTake(n)) {
      std::this_thread::yield();
      continue;
    }
    if (n.text == textA && n.info == infoA)
      takenA++;
    else if (n.text == textB && n.info == infoB)
      takenB++;
    else
      mismatched++;
  }

  a.join();
  b.join();

  EXPECT_EQ(mismatched, 0);
  EXPECT_EQ(takenA, perProducer);
  EXPECT_EQ(takenB, perProducer);
  EXPECT_FALSE(noticeTake(n));
}

#if defined(GUI) && !defined(COLORLCD)
// B&W presenter: an advisory (bind done, update done) is an information
// popup, anything more urgent a warning popup.
TEST(Notices, bwPresenterShowsAdvisoryAsInformation)
{
  noticesReset();
  warningText = nullptr;
  popupMenuItemsCount = 0;

  EXPECT_TRUE(noticePost(A, nullptr, NOTICE_ADVISORY));
  presentNotices();
  EXPECT_EQ(warningText, A);
  EXPECT_EQ(warningType, WARNING_TYPE_INFO);

  // the screen is taken: the next notice waits for it
  EXPECT_TRUE(noticePost(B, "why", NOTICE_WARNING));
  presentNotices();
  EXPECT_EQ(warningText, A);
  EXPECT_EQ(noticesPending(), 1);

  warningText = nullptr;
  presentNotices();
  EXPECT_EQ(warningText, B);
  EXPECT_EQ(warningType, WARNING_TYPE_ASTERISK);
  EXPECT_EQ(noticesPending(), 0);

  warningText = nullptr;
  popupFunc = nullptr;
}
#endif
