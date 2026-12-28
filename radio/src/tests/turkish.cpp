/* Copyright (C) EdgeTX. SPDX-License-Identifier: GPL-2.0-only */
#include "gtests.h"

#if defined(ALL_LANGS) && defined(RADIO_BUMBLEBEE)
#include "gui/common/stdlcd/fonts.h"
#include "gui/common/stdlcd/utf8.h"

extern void setLanguageFont(int n);

TEST(Turkish, LanguageTables)
{
  EXPECT_EQ(LANG_TR, getLanguageId("tr"));
  EXPECT_EQ(&trLanguagePack, languagePacks[LANG_TR]);
  EXPECT_EQ(&trLangStrings, langStrings[LANG_TR]);
  EXPECT_TRUE(isTextLangAvail(LANG_TR));
}

TEST(Turkish, BumblebeeDisplay)
{
  const auto* previous = currentLangStrings;
  currentLangStrings = &trLangStrings;
  setLanguageFont(LANG_TR);

  EXPECT_STREQ("Türkçe", trLanguagePack.name());
  EXPECT_STREQ("Ses dili", STR_VOICE_LANGUAGE);
  const char* text = "ÇçĞğİıÖöŞşÜü";
  uint8_t bytes = strlen(text);
  for (int i = 0; i < 12 && bytes; ++i) {
    EXPECT_EQ(FONT_LANG_START + i, map_utf8_char(text, bytes));
    ++text;
    --bytes;
  }
  EXPECT_EQ(0, bytes);

  // The slider starts at x=79 on the 128x64 setup page.
  EXPECT_LE(INDENT_WIDTH + getTextWidth(STR_WAV_VOLUME, strlen(STR_WAV_VOLUME)), 79);

  currentLangStrings = previous;
  for (int i = 0; i < LANG_COUNT; ++i) {
    if (langStrings[i] == previous) {
      setLanguageFont(i);
      break;
    }
  }
}
#endif
