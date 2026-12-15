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
