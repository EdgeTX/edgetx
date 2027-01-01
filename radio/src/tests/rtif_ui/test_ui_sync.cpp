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

// The settings on their way from the UI to the RT

#include <gtest/gtest.h>
#include <string.h>

#include <fstream>
#include <sstream>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "hal/switch_driver.h"
#include "mixes.h"
#include "os/sleep.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_link.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "storage/sdcard_common.h"
#include "storage/storage.h"
#include "switches.h"
#include "targets/simu/simulib.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rtif_ui/ui_sync.h"

using namespace rtif;

// As the RT has it after a change
static LimitData changedLimit()
{
  LimitData limit = g_model.limitData[3];
  limit.offset = 123;
  return limit;
}

// Values that the RT refuses
static void spoilModel() { g_model.trimInc = 3; }
static void repairModel() { g_model.trimInc = 0; }
static void spoilRadio() { g_eeGeneral.bluetoothMode = 3; }
static void repairRadio() { g_eeGeneral.bluetoothMode = 0; }

// ---- With an RT that does what the test needs

TEST_F(UiSync, AtTheStartRadioThenModel)
{
  const auto& radio = rt.pushes[0];
  const auto& model = rt.pushes[1];
  EXPECT_EQ(radio.begin.target, TARGET_RADIO);
  EXPECT_EQ(model.begin.target, TARGET_MODEL);
  EXPECT_EQ(+model.begin.modelId, idOf(FIRST));
  EXPECT_EQ(rt.summary.radioCrc, uiRadioCrc());
  EXPECT_EQ(rt.summary.imageCrc, uiModelCrc());
  for (auto* push : {&radio, &model})
    EXPECT_EQ(+push->begin.crc32,
              ~crc32Add(~0u, push->image.data(), push->image.size()));
  // Nothing has changed
  ui.run(3000);
  EXPECT_EQ(pushes(), 0u);
}

TEST_F(UiSync, NoPushToAnRtThatHasAll)
{
  rt.summary.patchSeq = 77;
  newSession();
  EXPECT_TRUE(rtifUiMirrorOpen());
  ui.run(1000);
  EXPECT_EQ(pushes(), 0u);
  // The number of the changes of the RT goes back with the next push
  g_model.beepANACenter = 1;
  ui.run(500);
  ASSERT_EQ(pushes(), 1u);
  EXPECT_EQ(+rt.pushes.back().begin.patchSeqSeen, 77);
}

TEST_F(UiSync, NoImageCountsAsNotConfirmed)
{
  const struct {
    uint8_t flag;
    uint8_t target;
  } cases[] = {{SUMMARY_NO_RADIO, TARGET_RADIO},
               {SUMMARY_NO_MODEL, TARGET_MODEL}};
  for (auto& c : cases) {
    rt.summary.flags = c.flag;
    newSession();
    EXPECT_EQ(rtifUiMirrorOpen(), c.flag != SUMMARY_NO_MODEL);
    ui.run(500);
    EXPECT_EQ(pushes(), 1u) << "flag " << (int)c.flag;
    EXPECT_EQ(rt.pushes.back().begin.target, c.target);
    EXPECT_TRUE(rtifUiMirrorOpen());
  }
}

// None of these calls storageDirty()
TEST_F(UiSync, EachChangeWithoutACallThatReportsIt)
{
  ModuleData& module = g_model.moduleData[EXTERNAL_MODULE];
  const struct {
    const char* name;
    std::function<void()> change;
    uint8_t target;
  } cases[] = {
      {"flight mode", [] { g_model.flightModeData[1].fadeIn = 5; },
       TARGET_MODEL},
      {"flex switch",
       [] {
         setPotType(3, FLEX_SWITCH);
         switchConfigFlex(switchGetMaxSwitches(), 3);
       },
       TARGET_RADIO},
      {"bluetooth", [] { g_eeGeneral.bluetoothMode = BLUETOOTH_TRAINER; },
       TARGET_RADIO},
      {"bind options",
       [&] {
         module.pxx.receiverTelemetryOff = 1;
         module.pxx.receiverHigherChannels = 1;
       },
       TARGET_MODEL},
      {"flysky mode",
       [&] {
         module.type = MODULE_TYPE_FLYSKY_AFHDS2A;
         module.flysky.mode = 2;
         module.flysky.rfPower = 1;
       },
       TARGET_MODEL},
      {"no flight modes", [] { luaValue("model.deleteFlightModes() or 0"); },
       TARGET_MODEL},
      {"no inputs", [] { luaValue("model.deleteInputs() or 0"); },
       TARGET_MODEL},
      {"no mixes", [] { luaValue("model.deleteMixes() or 0"); }, TARGET_MODEL},
      {"sensor name", [] { strcpy(g_model.telemetrySensors[0].label, "Xyz"); },
       TARGET_MODEL},
      {"beep mode", [] { g_eeGeneral.beepMode = e_mode_quiet; }, TARGET_RADIO},
      {"curve", [] { g_model.points[1] = 50; }, TARGET_MODEL},
      {"special function", [] { g_model.customFn[20].func = FUNC_VARIO; },
       TARGET_MODEL},
  };
  for (auto& c : cases) {
    c.change();
    ui.run(700);
    EXPECT_EQ(pushes(), 1u) << c.name;
    EXPECT_EQ(rt.pushes.back().begin.target, c.target) << c.name;
  }
  EXPECT_EQ(rt.summary.radioCrc, uiRadioCrc());
  EXPECT_EQ(rt.summary.imageCrc, uiModelCrc());
}

TEST_F(UiSync, WhatTheRtDoesNotNeedIsNotSent)
{
  strcpy(g_model.name, "OTHER");
  nameSet(NAME_MIX, 0, "Xyz");
  g_model.displayTrims ^= 1;
  g_eeGeneral.speakerVolume++;
  g_model.flightModeData[0].trim[0].value = 7;  // the RT changes it itself
  g_model.timers[0].value = 5;                  // the same
  storageDirty(EE_MODEL | EE_GENERAL);
  ui.run(1000);
  EXPECT_EQ(pushes(), 0u);

  // The same for each other byte that only the UI has
  const uint32_t model = uiModelCrc(), radio = uiRadioCrc();
  for (size_t i = sizeof(ModelCoreData); i < sizeof(ModelData); i++) {
    ((uint8_t*)&g_model)[i] ^= 0xFF;
    EXPECT_EQ(uiModelCrc(), model) << i;
    ((uint8_t*)&g_model)[i] ^= 0xFF;
  }
  for (size_t i = sizeof(RadioCoreData); i < sizeof(RadioData); i++) {
    ((uint8_t*)&g_eeGeneral)[i] ^= 0xFF;
    EXPECT_EQ(uiRadioCrc(), radio) << i;
    ((uint8_t*)&g_eeGeneral)[i] ^= 0xFF;
  }
}

TEST_F(UiSync, TheRtFollowsAValueThatTheUserTurns)
{
  for (int i = 0; i < 60; i++) {
    mixAddress(0)->weight = i;
    ui.run(50);
  }
  ui.run(500);
  const size_t count = pushes();
  EXPECT_GE(count, 8u);
  EXPECT_LE(count, 12u);
  EXPECT_EQ(rt.summary.imageCrc, uiModelCrc());
}

TEST_F(UiSync, ARadioImageThatAlwaysChangesDoesNotHoldBackTheModel)
{
  g_model.beepANACenter = 1;
  for (int i = 0; i < 100; i++) {
    g_eeGeneral.vBatWarn = 50 + i;
    ui.run(10);
  }
  EXPECT_EQ(rt.summary.imageCrc, uiModelCrc());
}

TEST_F(UiSync, WithoutAnAnswer)
{
  rt.pushResult = [](const FakeRt::Push&) { return -1; };
  const uint32_t before = rt.summary.imageCrc;
  g_model.beepANACenter = 1;
  ui.run(3 * 2300);
  EXPECT_EQ(uiBanner(), "");
  ui.run(1 * 2300 + 300);
  EXPECT_EQ(uiBanner(), "No answer from the radio part");
  ui.run(5000);
  EXPECT_EQ(pushes(), 4u);
  EXPECT_TRUE(rtifUiMirrorOpen());  // it runs this model in any case

  rt.pushResult = [](const FakeRt::Push&) { return SYNC_OK; };
  g_model.beepANACenter = 3;
  ui.run(500);
  EXPECT_EQ(uiBanner(), "");
  EXPECT_EQ(pushes(), 1u);
  EXPECT_NE(rt.summary.imageCrc, before);
}

TEST_F(UiSync, ARefusedImageIsNotSentAgain)
{
  const struct {
    int result;
    void (*spoil)();
    void (*repair)();
  } cases[] = {{SYNC_INVALID, spoilModel, repairModel},
               {SYNC_CRC, spoilModel, repairModel},
               {SYNC_INVALID, spoilRadio, repairRadio}};
  for (auto& c : cases) {
    rt.pushResult = [&](const FakeRt::Push&) { return c.result; };
    c.spoil();
    ui.run(2000);
    EXPECT_EQ(pushes(), 1u);
    EXPECT_NE(uiBanner(), "");
    EXPECT_TRUE(rtifUiMirrorOpen());
    // Once more for each connection
    newSession();
    ui.run(2000);
    EXPECT_EQ(pushes(), 1u);
    EXPECT_NE(uiBanner(), "");
    // The other image does not wait
    rt.pushResult = [](const FakeRt::Push&) { return SYNC_OK; };
    if (c.spoil == spoilRadio)
      g_model.beepANACenter ^= 1;
    else
      g_eeGeneral.vBatWarn ^= 1;
    ui.run(700);
    EXPECT_EQ(pushes(), 1u);
    EXPECT_NE(uiBanner(), "");
    // The user takes the change back
    c.repair();
    ui.run(700);
    EXPECT_EQ(uiBanner(), "");
    EXPECT_LE(pushes(), 1u);
  }
}

TEST_F(UiSync, StaleWaitsForAChangeOfTheRtOrANewSession)
{
  rt.pushResult = [](const FakeRt::Push&) { return SYNC_STALE; };
  g_model.beepANACenter = 1;
  ui.run(3000);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_EQ(uiBanner(), "");
  rt.pushResult = [](const FakeRt::Push&) { return SYNC_OK; };
  g_eeGeneral.vBatWarn++;  // the other image does not wait
  ui.run(1000);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_EQ(rt.pushes.back().begin.target, TARGET_RADIO);
  newSession();
  ui.run(500);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_EQ(rt.summary.imageCrc, uiModelCrc());
}

// ---- The user selects another model, and comes back

static void openRequests()
{
  for (int i = 0; i < UiLink::OPEN_REQUESTS; i++)
    ASSERT_TRUE(uiLink.request(CmdOneArg{CMD_RESET_GLOBAL_TIMER, 0, 0}));
}

TEST_F(UiSync, BackBeforeThePushHasBegun)
{
  rt.result = [](const Bytes&) { return -1; };
  for (bool held : {false, true}) {
    if (held) openRequests();
    ui.run(50);
    ui.call([&] {
      selectModel(SECOND);
      if (held) rtifUiPoll();  // the push waits for a place
      EXPECT_FALSE(rtifUiMirrorOpen());
      selectModel(FIRST);
    });
    EXPECT_TRUE(rtifUiMirrorOpen());
    ui.run(4000);
    EXPECT_EQ(pushes(), 0u);
  }
}

// The answer for the second model comes after the first one is selected again
TEST_F(UiSync, BackBeforeTheAnswer)
{
  bool answersFirst = true;
  rt.pushResult = [&](const FakeRt::Push& push) {
    return push.begin.modelId == idOf(FIRST) && answersFirst ? (int)SYNC_OK
                                                             : -1;
  };
  for (int result : {(int)SYNC_OK, (int)SYNC_CRC, (int)SYNC_INVALID, -1}) {
    SCOPED_TRACE(result);
    answersFirst = true;
    ui.call([] { selectModel(SECOND); });
    ui.run(200);
    ASSERT_EQ(pushes(), 1u);
    ui.call([] { selectModel(FIRST); });
    EXPECT_FALSE(rtifUiMirrorOpen());
    channelOutputs[0] = 5;
    rt.fast.channels[0] = 111;  // of the second one
    if (result == SYNC_INVALID) rt.fast.flags |= FAST_NO_MODEL;
    answersFirst = false;
    if (result >= 0) rt.acknowledge(rt.pushes.back(), result);
    ui.run(300);
    // After a wrong CRC the RT still runs the first one
    EXPECT_EQ(rtifUiMirrorOpen(), result == SYNC_CRC);
    EXPECT_EQ(channelOutputs[0], result == SYNC_CRC ? 111 : 5);
    answersFirst = true;
    rt.fast.flags &= ~FAST_NO_MODEL;
    ui.run(4500);
    EXPECT_GE(pushes(), 1u);
    EXPECT_EQ(+rt.pushes.back().begin.modelId, idOf(FIRST));
    EXPECT_TRUE(rtifUiMirrorOpen());
    EXPECT_EQ(uiBanner(), "");
  }
}

TEST_F(UiSync, ARefusedModel)
{
  rt.pushResult = [&](const FakeRt::Push& push) {
    if (push.begin.modelId != idOf(SECOND)) return SYNC_OK;
    rt.fast.flags = FAST_NO_MODEL;
    return SYNC_INVALID;
  };
  ui.call([] { selectModel(SECOND); });
  ui.run(1000);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_FALSE(rtifUiMirrorOpen());
  EXPECT_NE(uiBanner(), "");
  // Back: no notice for the other one
  rt.fast.flags = FAST_PULSES;
  ui.call([] { selectModel(FIRST); });
  ui.run(500);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_TRUE(rtifUiMirrorOpen());
  EXPECT_EQ(uiBanner(), "");
}

// The RT has not executed the push of the second model. The first one has an
// edit that it does not take, but it runs it.
TEST_F(UiSync, BackToAModelWithARefusedEdit)
{
  rt.pushResult = [](const FakeRt::Push& push) {
    return push.begin.modelId == idOf(SECOND) ? -1 : (int)SYNC_INVALID;
  };
  spoilModel();
  ui.run(500);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_TRUE(rtifUiMirrorOpen());
  storageDirty(EE_MODEL);
  ui.call([] { selectModel(SECOND); });
  ui.run(300);
  ui.call([] { selectModel(FIRST); });
  spoilModel();
  EXPECT_FALSE(rtifUiMirrorOpen());
  ui.run(2500);
  EXPECT_EQ(pushes(), 2u);
  EXPECT_TRUE(rtifUiMirrorOpen());
  EXPECT_NE(uiBanner(), "");
}

TEST_F(UiSync, ARefusedRadioImageDuringTheSwitch)
{
  rt.pushResult = [](const FakeRt::Push& push) {
    return push.begin.target == TARGET_RADIO ? SYNC_INVALID : SYNC_OK;
  };
  // Also if both models are equal for the RT
  ui.call([] {
    spoilRadio();
    strncpy(g_eeGeneral.currModelFilename, SECOND, LEN_MODEL_FILENAME);
    rtifUiModelUnload();
    rtifUiModelLoaded();
  });
  ASSERT_TRUE(ui.runUntil(
      500, [this] { return rt.pushes.back().begin.target == TARGET_RADIO; }));
  ui.run(10);
  EXPECT_FALSE(rtifUiMirrorOpen());
  ui.run(500);
  EXPECT_EQ(pushes(), 2u);
  EXPECT_EQ(+rt.pushes.back().begin.modelId, idOf(SECOND));
  EXPECT_TRUE(rtifUiMirrorOpen());
  EXPECT_NE(uiBanner(), "");
}

// Several messages wait until the main loop looks at them
TEST_F(UiSync, ResetsKeepTheirPlace)
{
  auto runLinkOnly = [this](uint32_t ms) { ui.call([ms] { sleep_ms(ms); }); };
  static bool blocked;
  auto block = [](void*) {
    blocked = true;
    while (blocked) sleep_ms(1);
  };
  // The new summary in the same iteration as the reset
  lv_async_call(block, nullptr);
  ASSERT_TRUE(ui.runUntil(200, [] { return blocked; }));
  rt.restart();
  runLinkOnly(1000);
  ASSERT_EQ(uiLink.peer(), UiLink::PEER_UP);
  blocked = false;
  ui.run(60);
  EXPECT_TRUE(rtifUiMirrorOpen());
  EXPECT_EQ(pushes(), 0u);

  // The answer OK in the same iteration as the reset, then the RT has no model
  rt.pushResult = [](const FakeRt::Push&) { return -1; };
  ui.call([] { selectModel(SECOND); });
  ui.run(300);
  ASSERT_EQ(pushes(), 1u);
  lv_async_call(block, nullptr);
  ASSERT_TRUE(ui.runUntil(200, [] { return blocked; }));
  rt.acknowledge(rt.pushes.back(), SYNC_OK);
  runLinkOnly(20);
  rt.summary.flags = SUMMARY_NO_MODEL;
  rt.fast.flags = FAST_NO_MODEL;
  rt.restart();
  runLinkOnly(1000);
  blocked = false;
  ui.run(60);
  EXPECT_FALSE(rtifUiMirrorOpen());
  ui.run(200);
  EXPECT_EQ(pushes(), 1u);
}

// For example while a dialog about the storage is open
TEST_F(UiSync, MessagesWaitForTheEndOfTheLoad)
{
  for (bool reset : {false, true}) {
    ui.call([] { rtifUiModelUnload(); });
    rt.summary.modelId = 1;
    newSession();
    g_model.beepANACenter ^= 1;
    if (reset) newSession();
    channelOutputs[0] = 5;
    rt.fast.channels[0] = 111;
    ui.run(1000);
    EXPECT_EQ(pushes(), 0u);
    EXPECT_EQ(channelOutputs[0], 5);
    ui.call([] { rtifUiModelLoaded(); });
    ui.run(500);
    EXPECT_EQ(pushes(), 1u);
    EXPECT_TRUE(rtifUiMirrorOpen());
    EXPECT_EQ(channelOutputs[0], 111);
  }
}

// ---- Changes that the RT makes

TEST_F(UiSync, APatchChangesOnlyItsBytes)
{
  using Model = ModelCoreData;
  g_model.flightModeData[0].trim[1].value = 33;  // here the UI has the new one
  mixAddress(1)->weight = 44;                    // not pushed yet
  const auto limit = changedLimit();
  const auto before = g_model;
  rt.patch(TARGET_MODEL, idOf(FIRST),
           offsetof(Model, limitData) + 3 * sizeof(limit), limit);
  FlightModeData modes[2];
  memcpy(modes, g_model.flightModeData, sizeof(modes));
  modes[0].trim[1].value = 0;
  modes[1].fadeIn = 9;
  rt.patch(TARGET_MODEL, idOf(FIRST), offsetof(Model, flightModeData), modes);
  ui.run(100);
  EXPECT_EQ(limitAddress(3)->offset, 123);
  EXPECT_EQ(g_model.flightModeData[0].trim[1].value, 33);
  EXPECT_EQ(g_model.flightModeData[1].fadeIn, 9);
  EXPECT_EQ(mixAddress(1)->weight, 44);
  EXPECT_STREQ(g_model.name, before.name);
  EXPECT_STREQ(g_model.telemetrySensors[0].label,
               before.telemetrySensors[0].label);
  // The push tells the RT that the UI has it
  ui.run(700);
  EXPECT_GE(pushes(), 1u);
  EXPECT_EQ(+rt.pushes.back().begin.patchSeqSeen, rt.summary.patchSeq);
}

TEST_F(UiSync, APatchThatChangesNothingIsConfirmedToo)
{
  const uint8_t value = g_model.trimInc;
  const ModelCoreHeader header = g_model.header;
  rt.patch(TARGET_MODEL, idOf(FIRST), 0, header);
  ui.run(700);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_EQ(rt.pushes.back().begin.target, TARGET_MODEL);
  EXPECT_EQ(g_model.trimInc, value);
}

TEST_F(UiSync, OnlyTheNumberOfAPatch)
{
  auto send = [this](uint16_t offset, Bytes data) {
    const EvConfigPatch head = {TARGET_MODEL, idOf(FIRST),
                                ++rt.summary.patchSeq, offset,
                                (uint8_t)data.size()};
    rt.send(MSG_EV_CONFIG_PATCH, bytesOf(head) + data);
    ui.run(700);
  };
  // Behind the end of the image
  send(sizeof(ModelCoreData) - 3, {1, 2, 3, 4});
  send(0xFFFF, {1, 2, 3, 4});
  send(0, {});
  EXPECT_EQ(rt.summary.imageCrc, uiModelCrc());
  EXPECT_EQ(pushes(), 0u);
  g_model.beepANACenter ^= 1;
  ui.run(500);
  EXPECT_EQ(+rt.pushes.back().begin.patchSeqSeen, rt.summary.patchSeq);
}

TEST_F(UiSync, APatchOfAnotherModelIsDropped)
{
  const auto limit = changedLimit();
  rt.patch(TARGET_MODEL, idOf(SECOND), offsetof(ModelCoreData, limitData),
           limit);
  ui.run(700);
  EXPECT_EQ(limitAddress(0)->offset, 0);
  // The RT has something else than the UI, whichever model this is
  EXPECT_EQ(pushes(), 1u);
}

TEST_F(UiSync, StaleEndsWithThePatch)
{
  rt.pushResult = [](const FakeRt::Push&) { return SYNC_STALE; };
  g_model.beepANACenter = 1;
  ui.run(1000);
  EXPECT_EQ(pushes(), 1u);
  rt.pushResult = [](const FakeRt::Push&) { return SYNC_OK; };
  const auto limit = changedLimit();
  rt.patch(TARGET_MODEL, idOf(FIRST),
           offsetof(ModelCoreData, limitData) + 3 * sizeof(limit), limit);
  ui.run(700);
  EXPECT_EQ(pushes(), 1u);
  EXPECT_EQ(rt.summary.imageCrc, uiModelCrc());
  EXPECT_EQ(limitAddress(3)->offset, 123);
  EXPECT_EQ(g_model.beepANACenter, 1);
}

// Two patches of one iteration: the file is written once, before the push
TEST_F(UiSync, APatchIsStoredBeforeItIsConfirmed)
{
  ui.selectModel(FIRST);
  ui.run(700);
  const auto limit = changedLimit();
  const size_t offset = offsetof(ModelCoreData, limitData);
  rt.pushResult = [this](const FakeRt::Push&) {
    const std::string file = ui.modelFile(FIRST);
    EXPECT_NE(file.find("offset: 123"), std::string::npos);
    return SYNC_OK;
  };
  ui.call([&] {
    // The main loop does not run in between
    rt.patch(TARGET_MODEL, idOf(FIRST), offset, limit);
    rt.patch(TARGET_MODEL, idOf(FIRST), offset + sizeof(limit), limit);
  });
  pushes();
  ui.run(700);
  EXPECT_EQ(limitAddress(0)->offset, 123);
  EXPECT_EQ(limitAddress(1)->offset, 123);
  EXPECT_EQ(pushes(), 1u);
}

TEST_F(UiSync, PatchesWaitForTheEndOfTheLoad)
{
  const auto limit = changedLimit();
  ui.call([] { rtifUiModelUnload(); });
  rt.patch(TARGET_MODEL, idOf(FIRST), offsetof(ModelCoreData, limitData),
           limit);
  g_model.beepANACenter ^= 1;
  ui.run(1000);
  EXPECT_EQ(pushes(), 0u);
  EXPECT_EQ(limitAddress(0)->offset, 0);
  ui.call([] { rtifUiModelLoaded(); });
  ui.run(700);
  EXPECT_EQ(limitAddress(0)->offset, 123);
  EXPECT_EQ(pushes(), 1u);
}

// A flex switch, because its input is not in the data of the radio settings
TEST(UiSyncStart, NoPushIfTheRtHasAll)
{
  FakeRt rt;
  UiProgram ui;
  const std::string file = ui.dir() + "/RADIO/radio.yml";
  std::stringstream text;
  text << std::ifstream(file).rdbuf();
  std::string settings = text.str();
  const std::string pot = "   P3:\n      type: ";
  const size_t type = settings.find(pot + "with_detent");
  ASSERT_NE(type, std::string::npos);
  settings.replace(type + pot.size(), strlen("with_detent"), "switch");
  std::ofstream(file) << settings
                      << "flexSwitches:\n   FL1:\n      channel: P3\n";
  rt.alive = false;
  ASSERT_TRUE(ui.startToMainView());
  ASSERT_EQ(switchGetFlexConfig_raw(0), 2);
  ASSERT_NE(uiLink.peer(), UiLink::PEER_UP);
  rt.summary = {idOf(FIRST), uiModelCrc(), uiRadioCrc(), 0, 0};
  rt.alive = true;
  EXPECT_TRUE(ui.runUntil(2000, rtifUiMirrorOpen));
  ui.run(1000);
  EXPECT_EQ(rt.pushes.size(), 0u);
  EXPECT_EQ(uiBanner(), "");
}

// ---- What the user sees

TEST(UiFieldNames, EachByteHasOne)
{
  char name[FIELD_NAME_SIZE];
  for (bool isModel : {false, true}) {
    const size_t size = isModel ? sizeof(ModelCoreData) : sizeof(RadioCoreData);
    for (size_t i = 0; i < size; i++) {
      rtImageFieldName(name, isModel, i);
      ASSERT_GT(strlen(name), 2u) << i;
      ASSERT_LT(strlen(name), sizeof(name) - 1) << i;  // not cut
    }
  }
  const size_t mix = offsetof(ModelCoreData, mixData) + 12 * sizeof(MixData);
  rtImageFieldName(name, true, mix - 1);
  EXPECT_STREQ(name, "mixData[11]");
  rtImageFieldName(name, true, mix);
  EXPECT_STREQ(name, "mixData[12]");
  rtImageFieldName(name, true, offsetof(ModelCoreData, trainerData) + 1);
  EXPECT_STREQ(name, "trainerData");
  rtImageFieldName(name, false, offsetof(RadioCoreData, vBatMin));
  EXPECT_STREQ(name, "vBatMin");
}

// The RT reports the end of the state without a model before the answer
TEST_F(UiSync, NoPreviousModelAfterNone)
{
  rt.pushResult = [this](const FakeRt::Push&) {
    rt.fast.flags = FAST_NO_MODEL;
    return SYNC_INVALID;
  };
  ui.call([] { selectModel(SECOND); });
  ui.run(2000);
  EXPECT_NE(uiBanner().find("Radio part has no model"), std::string::npos);
  rt.pushResult = [](const FakeRt::Push&) { return -1; };
  g_model.beepANACenter ^= 1;
  ui.run(500);
  rt.fast.flags = FAST_PULSES;
  ui.run(500);
  // The reason stays until the RT takes the new one
  EXPECT_EQ(uiBanner(), "Radio part rejected header");
  rt.acknowledge(rt.pushes.back(), SYNC_OK);
  ui.run(100);
  EXPECT_TRUE(rtifUiMirrorOpen());
}

TEST_F(UiSync, ThePreviousModelIsStillOnTheAir)
{
  rt.pushResult = [](const FakeRt::Push&) { return SYNC_CRC; };
  ui.call([] { selectModel(SECOND); });
  ui.run(700);
  EXPECT_EQ(uiBanner(), "No answer from the radio part");
  ui.run(400);
  EXPECT_EQ(uiBanner(),
            "No answer from the radio part\nRadio part has the previous model");
  // Its RF is off, for a reason that the UI does not show
  rt.fast.flags = 0;
  ui.run(1300);
  EXPECT_EQ(uiBanner(),
            "No answer from the radio part\nRadio part has the previous model\n"
            "RF off");
  // The RT has another model at first, but takes this one
  rt.pushResult = [](const FakeRt::Push&) { return SYNC_OK; };
  rt.fast.flags = FAST_PULSES;
  newSession();
  ui.run(100);
  for (int i = 0; i < 30; i++) {
    EXPECT_EQ(uiBanner(), "");
    ui.run(100);
  }
}

// ---- With the RT program

TEST_F(UiRtSync, TheRtGetsAllSettings)
{
  start();
  expectSameImages();
  mixAddress(0)->weight = makeSourceNumVal(-50);
  g_eeGeneral.vBatWarn++;
  uiAnalogs[0] = 3500;
  ui.run(1000);
  expectSameImages();
  EXPECT_LT(channelOutputs[0], -300);
  EXPECT_TRUE(rtHostOut.pulses);
}

TEST_F(UiRtSync, ARestartedRtGetsThemAgain)
{
  start();
  restartRt();
  ASSERT_TRUE(ui.runUntil(1000, rtifUiMirrorOpen));
  expectSameImages();
}

// RF stops only for the swap, not for the load of the file or a checklist
TEST_F(UiRtSync, ModelSwitch)
{
  start();
  const unsigned starts = rtHostStarts;
  uiAnalogs[0] = 3500;
  ui.run(200);
  for (const char* name : {SECOND, FIRST, SECOND}) {
    ui.call([name] { selectModel(name); });
    EXPECT_FALSE(rtifUiMirrorOpen());
    ASSERT_TRUE(ui.runUntil(1000, rtifUiMirrorOpen));
    ui.run(300);
    EXPECT_TRUE(rtHostOut.pulses);
    expectSameImages();
  }
  EXPECT_EQ(rtHostStarts, starts);
}

// At each step of the switch, and with a link reset at each step
TEST_F(UiRtSync, BackAtAnyTime)
{
  start();
  for (bool reset : {false, true}) {
    for (uint32_t ms = 0; ms < 600; ms += reset ? 60 : 25) {
      SCOPED_TRACE(ms);
      ui.call([] { selectModel(SECOND); });
      ui.run(ms);
      if (reset) {
        rtHostStep = [](const Bytes&, Bytes&) {};
        ui.run(400);
        rtHostStep = rtHostProcessStep;
      }
      ui.call([] { selectModel(FIRST); });
      ASSERT_TRUE(ui.runUntil(4000, rtifUiMirrorOpen));
      ui.run(700);
      ASSERT_TRUE(rtifUiMirrorOpen());
      ASSERT_NEAR(timersStates[0].val, 1100, 100);  // the second has 5000
      ASSERT_TRUE(rtHostOut.pulses);
      expectSameImages();
      if (HasFailure()) return;
    }
  }
}

TEST_F(UiRtSync, ARefusedModelEndsRf)
{
  start();
  ui.call([] {
    selectModel(SECOND);
    g_model.moduleData[INTERNAL_MODULE].failsafeMode = 7;
  });
  ui.run(1500);
  EXPECT_FALSE(rtHostOut.pulses);
  EXPECT_FALSE(rtifUiMirrorOpen());
  EXPECT_EQ(uiBanner(),
            "Radio part rejected moduleData[0]\nRadio part has no model");
  // The RT does not remember the first one either
  restartRt();
  ui.run(1500);
  EXPECT_FALSE(rtHostOut.pulses);
  EXPECT_FALSE(rtifUiMirrorOpen());

  uiAnalogs[2] = 3000;  // the throttle
  g_model.moduleData[INTERNAL_MODULE].failsafeMode = 0;
  ui.run(1500);
  EXPECT_FALSE(rtHostOut.pulses);
  EXPECT_TRUE(rtifUiMirrorOpen());
  expectSameImages();
  uiAnalogs[2] = 0;
  ASSERT_TRUE(ui.runUntil(2000, [] { return rtHostOut.pulses; }));
}

TEST_F(UiRtSync, ARefusedEditDoesNotTouchRf)
{
  start();
  bool rf = true, open = true;
  auto run = [&](int ms) {
    while (ms--) {
      ui.step();
      rf &= !!rtHostOut.pulses;
      open &= rtifUiMirrorOpen();
    }
  };
  spoilModel();
  run(1000);
  spoilRadio();
  run(1000);
  EXPECT_NE(uiBanner(), "");
  repairModel();
  repairRadio();
  run(1000);
  EXPECT_TRUE(rf);
  EXPECT_TRUE(open);
  EXPECT_EQ(uiBanner(), "");
  expectSameImages();
}

TEST_F(UiRtSync, FlexSwitch)
{
  start();
  const uint8_t sw = switchGetMaxSwitches();
  const int input = adcGetInputOffset(ADC_INPUT_FLEX) + 2;
  g_eeGeneral.switchSetType(sw, SWITCH_3POS);
  for (int pot : {2, 3}) setPotType(pot, FLEX_SWITCH);
  switchConfigFlex(sw, 2);
  ui.run(700);
  const struct {
    uint16_t raw;
    SwitchHwPos pos;
  } positions[] = {
      {100, SWITCH_HW_UP}, {2048, SWITCH_HW_MID}, {4000, SWITCH_HW_DOWN}};
  for (auto& p : positions) {
    uiAnalogs[input] = p.raw;
    ui.run(200);
    EXPECT_EQ(switchGetPosition(sw), p.pos);
  }
  // Another input, then none
  switchConfigFlex(sw, 3);
  uiAnalogs[input + 1] = 2048;
  ui.run(700);
  EXPECT_EQ(switchGetPosition(sw), SWITCH_HW_MID);
  switchConfigFlex(sw, -1);
  ui.run(700);
  EXPECT_EQ(switchGetPosition(sw), SWITCH_HW_UP);
}

TEST_F(UiRtSync, NewSensorsGetTheirNames)
{
  start();
  int count = 0;
  for (auto& sensor : g_model.telemetrySensors) count += sensor.isAvailable();
  // As long as the main loop has not seen the patch, both sides change the
  // model
  g_model.flightModeData[0].gvars[2] = 77;
  mixAddress(0)->weight = 55;
  rtHostCalls = {testCall(TestCall::DISCOVER, 0, 0, 18)};
  ui.run(2000);
  int now = 0;
  for (auto& sensor : g_model.telemetrySensors)
    if (sensor.isAvailable()) now++;
  EXPECT_EQ(now, count + 18);
  EXPECT_EQ(g_model.flightModeData[0].gvars[2], 77);
  EXPECT_EQ(mixAddress(0)->weight, 55);
  expectSameImages();
  // The file has the name that the RT has given
  const std::string label(
      g_model.telemetrySensors[count].label,
      strnlen(g_model.telemetrySensors[count].label, TELEM_LABEL_LEN));
  EXPECT_NE(label, "");
  EXPECT_NE(ui.modelFile(FIRST).find("label: \"" + label + "\""),
            std::string::npos);
  // A name of the user stays, also over a new connection
  strncpy(g_model.telemetrySensors[count].label, "Mine", TELEM_LABEL_LEN);
  restartRt();
  ui.run(2000);
  EXPECT_FALSE(
      strncmp(g_model.telemetrySensors[count].label, "Mine", TELEM_LABEL_LEN));
  expectSameImages();
}

TEST_F(UiRtSync, AllSensorsWhileTheMainLoopIsBusy)
{
  start();
  memset(g_model.telemetrySensors, 0, sizeof(g_model.telemetrySensors));
  ui.run(700);
  static bool blocked;
  lv_async_call(
      [](void*) {
        blocked = true;
        while (blocked) sleep_ms(1);
      },
      nullptr);
  ASSERT_TRUE(ui.runUntil(200, [] { return blocked; }));
  const uint32_t session = uiLink.session();
  rtHostCalls = {testCall(TestCall::DISCOVER, 0, 0, MAX_TELEMETRY_SENSORS)};
  ui.run(2000);
  blocked = false;
  ui.run(3000);
  EXPECT_EQ(uiLink.session(), session);
  for (auto& sensor : g_model.telemetrySensors)
    EXPECT_TRUE(sensor.isAvailable());
  expectSameImages();
}

// Discovered on the first one while the second one is selected
TEST_F(UiRtSync, ASensorForTheOtherModel)
{
  start();
  for (bool returns : {true, false}) {
    ui.call([&] {
      selectModel(SECOND);
      rtHostCalls = {testCall(TestCall::DISCOVER, returns, 0, 1)};
      sleep_ms(3);
      if (returns) selectModel(FIRST);
    });
    ui.run(2000);
    EXPECT_TRUE(rtifUiMirrorOpen());
    EXPECT_TRUE(rtHostOut.pulses);
    EXPECT_EQ(uiBanner(), "");
    expectSameImages();
  }
  EXPECT_EQ(ui.modelFile(SECOND).find("5101"), std::string::npos);
}

// The page shows what the RT has stored
TEST_F(UiRtSync, CommandsThatChangeTheModel)
{
  start();
  uiAnalogs[1] = 3000;
  g_model.flightModeData[0].trim[0].value = 40;
  ui.run(700);
  copySticksToOffset(1);
  ui.run(700);
  EXPECT_GT(limitAddress(1)->offset, 100);
  copyMinMaxToOutputs(1);
  ui.run(700);
  EXPECT_EQ(limitAddress(4)->min, limitAddress(1)->min);
  expectSameImages();
}

// With the switches of the RT
TEST_F(UiRtSync, SwitchesOfTheWarning)
{
  start();
  setAllPreflightSwitchStates();
  const auto warning = g_model.switchWarning;
  EXPECT_NE(warning, 0u);
  simuSetSwitch(0, 1);
  ui.run(200);
  setAllPreflightSwitchStates();
  EXPECT_NE(g_model.switchWarning, warning);
  ui.run(700);
  expectSameImages();
}

TEST_F(UiRtSync, TrimsToOffsets)
{
  start();
  auto setTrim = [this] {
    rtHostCalls = {testCall(TestCall::SET_TRIM, 0, 0, 100)};
    ui.run(50);
  };
  setTrim();
  copyTrimsToOffset(0);
  ui.run(700);
  const int offset = limitAddress(0)->offset;
  EXPECT_GT(offset, 10);
  expectSameImages();
  setTrim();
  moveTrimsToOffsets();
  ui.run(700);
  EXPECT_GT(limitAddress(0)->offset, offset);
  expectSameImages();
}

// The RT patches the model while the channel range is at its limit
TEST_F(UiRtSync, APatchKeepsTheChannelRange)
{
  start();
  ModuleData& module = g_model.moduleData[EXTERNAL_MODULE];
  setModuleType(EXTERNAL_MODULE, MODULE_TYPE_PPM);
  module.channelsStart = 24;
  module.channelsCount = maxModuleChannels_M8(EXTERNAL_MODULE);
  const auto count = module.channelsCount;
  ui.run(700);
  EXPECT_EQ(uiBanner(), "");
  uiAnalogs[1] = 3000;
  ui.run(100);
  copySticksToOffset(1);
  ui.run(700);
  EXPECT_GT(limitAddress(1)->offset, 100);
  EXPECT_EQ(module.channelsStart, 24);
  EXPECT_EQ(module.channelsCount, count);
  expectSameImages();
}

TEST_F(UiRtSync, AFullTableEndsTheDiscovery)
{
  start();
  RTIF_SET_ALLOW_NEW_SENSORS(true);
  ui.run(1500);
  ASSERT_TRUE(allowNewSensors);
  // More than there are places
  rtHostCalls = {testCall(TestCall::DISCOVER, 0, 0, MAX_TELEMETRY_SENSORS)};
  ui.run(3000);
  EXPECT_FALSE(allowNewSensors);
  EXPECT_LT(availableTelemetryIndex(), 0);
  expectSameImages();
}

// The script makes the sensors, the RT keeps their values
TEST_F(UiRtSync, NewSensorsOfAScript)
{
  start();
  allowNewSensors = true;
  RTIF_SET_ALLOW_NEW_SENSORS(true);
  ui.run(300);
  const int first = availableTelemetryIndex();
  for (int ms = 0; ms < 1500; ms += 50) {
    luaValue(
        "(function() for i = 1, 10 do"
        " setTelemetryValue(0x5200 + i, 0, 1, 100 + i, 0, 0, 'S' .. i)"
        " end return 1 end)()");
    ui.run(50);
  }
  for (int i = 0; i < 10; i++) {
    const TelemetrySensor& sensor = g_model.telemetrySensors[first + i];
    EXPECT_EQ(sensor.id, 0x5201 + i);
    EXPECT_EQ(sensor.label[0], 'S');
    EXPECT_EQ(telemetryItems[first + i].value, 101 + i);
  }
  EXPECT_EQ(uiBanner(), "");
  ui.run(700);
  expectSameImages();
}
