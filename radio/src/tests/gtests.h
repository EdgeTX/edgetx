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

#include <math.h>
#include <gtest/gtest.h>

#include "edgetx.h"
#include "simulib.h"
#include "model_init.h"
#include "switches.h"
#include "hal/switch_driver.h"

#define CHANNEL_MAX (1024*256)

extern int32_t lastAct;

// from hal/adc_driver.cpp
extern void anaResetFiltered();
extern void anaSetFiltered(uint8_t chan, uint16_t val);

bool doMixerCalculations();

extern const char * zchar2string(const char * zstring, int size);
extern const char * nchar2string(const char * string, int size);
#define EXPECT_ZSTREQ(c_string, z_string)   EXPECT_STREQ(c_string, zchar2string(z_string, sizeof(z_string)))
#define EXPECT_STRNEQ(c_string, n_string)   EXPECT_STREQ(c_string, nchar2string(n_string, sizeof(n_string)))

#if defined(RADIO_GX12)
#define RADIO_RESET() \
  g_eeGeneral.switchSetType(0, SWITCH_2POS); \
  g_eeGeneral.switchSetType(1, SWITCH_3POS); \
  g_eeGeneral.switchSetType(2, SWITCH_3POS); \
  g_eeGeneral.switchSetType(3, SWITCH_2POS); \
  g_eeGeneral.switchSetType(4, SWITCH_3POS); \
  g_eeGeneral.switchSetType(5, SWITCH_2POS); \
  g_eeGeneral.switchSetType(6, SWITCH_TOGGLE); \
  g_eeGeneral.switchSetType(7, SWITCH_TOGGLE)
#else
#define RADIO_RESET() \
  g_eeGeneral.switchSetType(0, SWITCH_3POS); \
  g_eeGeneral.switchSetType(1, SWITCH_3POS); \
  g_eeGeneral.switchSetType(2, SWITCH_3POS); \
  g_eeGeneral.switchSetType(3, SWITCH_3POS); \
  g_eeGeneral.switchSetType(4, SWITCH_3POS); \
  g_eeGeneral.switchSetType(5, SWITCH_2POS); \
  g_eeGeneral.switchSetType(6, SWITCH_3POS); \
  g_eeGeneral.switchSetType(7, SWITCH_TOGGLE)
#endif

inline void SYSTEM_RESET()
{
#if !defined(STORAGE_MODELSLIST)
  memset(modelHeaders, 0, sizeof(modelHeaders));
#endif
  generalDefault();
  g_eeGeneral.templateSetup = 0;
  for (int i=0; i<switchGetMaxAllSwitches(); i++) {
    simuSetSwitch(i, -1);
  }
}

inline void MODEL_RESET()
{
  memset(&g_model, 0, sizeof(g_model));
  g_model.clearUserData();
  anaResetFiltered();
  extern uint8_t s_mixer_first_run_done;
  s_mixer_first_run_done = false;
  while (!evalMixes(1));  // finishes priming, resets fp_act
  lastFlightMode = 255;
}

inline void MIXER_RESET()
{
  memset(channelOutputs, 0, sizeof(channelOutputs));
  memset(chans, 0, sizeof(chans));
  memset(ex_chans, 0, sizeof(ex_chans));
  memset(act, 0, sizeof(act));
  memset(mixState, 0, sizeof(mixState));
  mixerCurrentFlightMode = lastFlightMode = 0;
  lastAct = 0;
  logicalSwitchesReset();
}

inline ValueOrSource vosNumber(int value)
{
  ValueOrSource v = {};
  v.setNumeric(value);
  return v;
}

inline ValueOrSource vosSource(const SourceRef& source)
{
  ValueOrSource v = {};
  v.setSource(source);
  return v;
}

// Find a hardware switch matching the given type (SWITCH_3POS, SWITCH_2POS,
// etc.), skipping function switches. Pass SWITCH_NONE to match any type.
// Pass startAfter to find a second (or further) distinct switch, continuing
// the scan after that index. Returns the switch index, or -1 if none found.
inline int findHwSwitch(int type = SWITCH_NONE, int startAfter = -1)
{
  for (int sw = startAfter + 1; sw < switchGetMaxAllSwitches(); sw++) {
    auto swType = g_model.getSwitchType(sw);
    if (swType == SWITCH_NONE) continue;
#if defined(FUNCTION_SWITCHES)
    if (switchIsCustomSwitch(sw)) continue;
#endif
    if (type == SWITCH_NONE || swType == type) return sw;
  }
  return -1;
}

inline void TELEMETRY_RESET()
{
  telemetryData.clear();
  telemetryData.rssi.set(100);
  for (int i=0; i<MAX_TELEMETRY_SENSORS; i++) {
    telemetryItems[i].clear();
  }
  memclear(g_model.telemetrySensors, sizeof(g_model.telemetrySensors));
}

class EdgeTxTest : public testing::Test 
{
  protected:  // You should make the members protected s.t. they can be
              // accessed from sub-classes.

    // virtual void SetUp() will be called before each test is run.  You
    // should define it if you need to initialize the varaibles.
    // Otherwise, this can be skipped.
    virtual void SetUp() 
    {
      SYSTEM_RESET();
      MODEL_RESET();
      MIXER_RESET();
      setModelDefaults();
      RADIO_RESET();
    }
};
