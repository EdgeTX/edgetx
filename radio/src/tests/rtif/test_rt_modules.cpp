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

// The RF modules at the ports of the RT

#include "crossfire_modules.h"

TEST(RtModules, GetChannelsAtTheirPeriod)
{
  RtProcess rt("basic");
  CrossfireModules modules(rt);
  rt.run(1000);
  const int before[] = {modules.channelFrames[0], modules.channelFrames[1]};
  modules.other[0].clear();
  modules.other[1].clear();
  rt.run(400);
  for (int i = 0; i < STEP_MODULES; i++) {
    EXPECT_TRUE(rt.out.modules[i].supply);
    EXPECT_FALSE(rt.out.modules[i].bootStrap);
    // Every 4 ms, the period of the mixer
    EXPECT_EQ(modules.channelFrames[i] - before[i], 100) << i;
    EXPECT_TRUE(modules.other[i].empty());
  }
}

TEST(RtModules, NoSupplyWithoutPulses)
{
  RtProcess rt("uncalibrated");
  CrossfireModules modules(rt);
  rt.run(1000);
  for (int i = 0; i < STEP_MODULES; i++) {
    EXPECT_FALSE(rt.out.modules[i].supply);
    EXPECT_EQ(rt.out.modules[i].baudrate, 0u);
    EXPECT_EQ(modules.channelFrames[i], 0);
  }
}
