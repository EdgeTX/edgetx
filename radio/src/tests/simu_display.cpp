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

// The window of the simulator while the app is in the background, with
// stand-ins for SDL: only the headers are needed

#include <SDL.h>

#include "gtests.h"
#include "targets/simu/simu.h"

static int textureCalls;
static int flushed;

static int fakeQueryTexture(SDL_Texture*, Uint32*, int*, int* w, int* h)
{
  textureCalls++;
  *w = *h = 0;  // nothing to copy
  return 0;
}

static int fakeLockTexture(SDL_Texture*, const SDL_Rect*, void**, int*)
{
  textureCalls++;
  return 0;
}

static void fakeUnlockTexture(SDL_Texture*) { textureCalls++; }
static void fakeLcdFlushed() { flushed++; }

#define SDL_QueryTexture fakeQueryTexture
#define SDL_LockTexture fakeLockTexture
#define SDL_UnlockTexture fakeUnlockTexture
#define SDL_Log(...)
#define lcdFlushed fakeLcdFlushed
#include "targets/simu/display.cpp"
#undef lcdFlushed

class SimuDisplay : public testing::Test
{
 protected:
  void SetUp() override
  {
    simuLcdRefresh = false;  // set by the tests before
    reset();
  }

  void TearDown() override
  {
    setDisplayInBackground(false);
    simuLcdRefresh = false;
    refreshDisplay(nullptr);
  }

  void reset() { textureCalls = flushed = 0; }
};

TEST_F(SimuDisplay, drawsAndFlushes)
{
  refreshDisplay(nullptr);
  EXPECT_EQ(textureCalls, 0);

  simuLcdRefresh = true;
  refreshDisplay(nullptr);
  EXPECT_EQ(textureCalls, 3);
  EXPECT_EQ(flushed, 1);
  EXPECT_FALSE(simuLcdRefresh);
}

TEST_F(SimuDisplay, backgroundLetsTheUiGoOn)
{
  setDisplayInBackground(true);
  EXPECT_TRUE(isDisplayInBackground());
  for (int i = 1; i <= 3; i++) {
    simuLcdRefresh = true;
    refreshDisplay(nullptr);
    EXPECT_FALSE(simuLcdRefresh);
    EXPECT_EQ(flushed, i);
  }
  refreshDisplay(nullptr);
  EXPECT_EQ(flushed, 3);
  EXPECT_EQ(textureCalls, 0);
}

TEST_F(SimuDisplay, foregroundDrawsOnce)
{
  setDisplayInBackground(true);
  simuLcdRefresh = true;
  refreshDisplay(nullptr);
  reset();

  // The last picture of the UI, and LVGL is not told anything
  setDisplayInBackground(false);
  refreshDisplay(nullptr);
  EXPECT_EQ(textureCalls, 3);
  EXPECT_EQ(flushed, 0);
  refreshDisplay(nullptr);
  EXPECT_EQ(textureCalls, 3);
}

// The texture has the last picture, or the UI has not drawn anything yet
TEST_F(SimuDisplay, foregroundWithoutANewPicture)
{
  setDisplayInBackground(true);
  refreshDisplay(nullptr);
  setDisplayInBackground(false);
  refreshDisplay(nullptr);
  EXPECT_EQ(textureCalls, 0);
}
