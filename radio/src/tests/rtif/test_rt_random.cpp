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

// Many pushes of random images while the RT changes its images itself. The RT
// must have the image of the UI or its own one, and never a mixture.

#include <array>
#include <cstdlib>
#include <random>

#include "rt_link.h"

using namespace rtif;

constexpr int PUSHES_PER_START = 50;

struct RandomPushes : RtLink {
  std::mt19937& rng;
  uint32_t activeModel = TEST_MODEL_ID;  // of the RT, 0: none
  std::vector<uint32_t> begins;          // times of the last pushes

  explicit RandomPushes(std::mt19937& r) : RtLink("basic"), rng(r)
  {
    connectUi();
  }

  int random(int n) { return rng() % n; }

  void setBytes(uint8_t target, const std::vector<uint8_t>& from,
                const std::vector<uint8_t>& to)
  {
    for (size_t i = 0; i < to.size(); i++)
      if (from[i] != to[i])
        images.calls.push_back(
            {TestCall::SET_BYTE, target, to[i], (int32_t)i, {}});
  }

  void editImageOfTheUi(uint8_t target)
  {
    static constexpr struct {
      uint8_t target;
      TestField field;
      int indices, min, count;
    } FIELDS[] = {
        {TARGET_RADIO, FIELD_BATTERY_WARNING, 1, 60, 30},
        {TARGET_RADIO, FIELD_TRAINER_CONTACTS, 1, 0, 2},
        {TARGET_RADIO, FIELD_FLEX_INPUT, 1, 200, 1},  // not valid
        {TARGET_MODEL, FIELD_MIX_WEIGHT, 4, -100, 200},
        {TARGET_MODEL, FIELD_SENSOR_ID, 99, 1, 1000},
        {TARGET_MODEL, FIELD_GVAR_LIMIT, 9, 1, 1000},
        {TARGET_MODEL, FIELD_TRIM_MODE, 4, 20, 1},  // not valid
    };
    for (int n = random(4); n > 0; n--) {
      if (random(2)) {
        const int size =
            target == TARGET_MODEL ? STEP_MODEL_SIZE : STEP_RADIO_SIZE;
        images.calls.push_back({TestCall::SET_BYTE,
                                target,
                                (uint8_t)random(256),
                                random(size),
                                {}});
        continue;
      }
      const auto& f = FIELDS[random(std::size(FIELDS))];
      if (f.target == target)
        images.set(f.field, random(f.indices), f.min + random(f.count));
    }
  }

  void editImagesOfTheRt()
  {
    switch (random(4)) {
      case 0:
        rt.calls.push_back({TestCall::DISCOVER, (uint8_t)random(99), 0, 1, {}});
        break;
      case 1:
        rt.calls.push_back({TestCall::PATCH,
                            (uint8_t)random(2),
                            9,
                            random(STEP_RADIO_SIZE - 9),
                            {}});
        break;
      case 2:
        rt.calls.push_back({TestCall::SET_TRIM, 0, 0, random(200) - 100, {}});
        break;
    }
  }

  void applyPatches()
  {
    for (const Received& r : all(MSG_EV_CONFIG_PATCH)) {
      const EvConfigPatch p = as<EvConfigPatch>(r);
      for (int i = 0; i < p.len; i++)
        images.calls.push_back({TestCall::SET_BYTE,
                                p.target,
                                r.msg.payload[sizeof(p) + i],
                                p.offset + i,
                                {}});
    }
  }

  // Returns the answer
  int pushOnce()
  {
    const uint8_t target = random(2);
    const bool isModel = target == TARGET_MODEL;
    uint32_t modelId = activeModel;
    if (!modelId || !random(6)) modelId = TEST_MODEL_ID + random(3);
    const bool isSwitch = isModel && modelId != activeModel;

    const RtProcess::Images old = images.readImages();
    editImageOfTheUi(target);
    const RtProcess::Images wanted = images.readImages();
    // Not more than 5 in a second
    if (begins.size() >= 5)
      while (line.now - begins[begins.size() - 5] < 1010) line.step();
    received.clear();
    editImagesOfTheRt();
    if (!random(4)) line.run(random(20));  // the UI can know of the edit
    const RtProcess::Images before = readImages();

    begins.push_back(line.now);
    startPush(target, modelId);
    const bool damaged = !random(16);
    if (damaged) pushed[random(pushed.size())] ^= 1 << random(8);
    line.runUntil(2500, [&] { return !ui.waiting(); });
    const int result = lastAck(0);
    const RtProcess::Images& after = readImages();

    const uint32_t otherBefore = isModel ? before.radioCrc : before.modelCrc;
    const uint32_t otherAfter = isModel ? after.radioCrc : after.modelCrc;
    EXPECT_EQ(otherAfter, otherBefore);
    const uint32_t crc = isModel ? after.modelCrc : after.radioCrc;
    EXPECT_EQ(+ack.crc, crc);
    EXPECT_EQ(result == SYNC_CRC, damaged);
    if (result == SYNC_OK) {
      EXPECT_EQ(crc, isModel ? wanted.modelCrc : wanted.radioCrc);
      if (isModel) activeModel = modelId;
    } else if (result == SYNC_INVALID && isSwitch) {
      EXPECT_EQ(after.model, std::vector<uint8_t>(STEP_MODEL_SIZE, 0));
      activeModel = 0;
    } else {
      EXPECT_EQ(crc, isModel ? before.modelCrc : before.radioCrc);
      EXPECT_FALSE(result == SYNC_STALE && isSwitch);
    }
    if (result == SYNC_INVALID)
      setBytes(target, isModel ? wanted.model : wanted.radio,
               isModel ? old.model : old.radio);
    applyPatches();
    return result;
  }
};

// RTIF_PUSHES sets another number of them, --gtest_random_seed another start
TEST(RtRandom, Pushes)
{
  const char* env = getenv("RTIF_PUSHES");
  const int pushes = env ? atoi(env) : 500;
  std::mt19937 rng(GTEST_FLAG_GET(random_seed));
  std::array<int, 4> results = {};
  for (int i = 0; i < pushes && !HasFailure();) {
    RandomPushes l(rng);
    for (int n = 0; n < PUSHES_PER_START && i < pushes; n++, i++) {
      const int result = l.pushOnce();
      ASSERT_GE(result, 0) << "no answer to push " << i;
      ASSERT_LT(result, (int)results.size());
      results[result]++;
      ASSERT_FALSE(HasFailure()) << "push " << i;
    }
    EXPECT_EQ(l.ui.link.counters().resets, 0u);
  }
  for (int result : {SYNC_OK, SYNC_CRC, SYNC_INVALID, SYNC_STALE})
    EXPECT_GT(results[result], pushes / 50) << result;
}
