/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 */

#include "gtests.h"
#include "sourceref.h"

// ---- SourceRef struct tests ----

TEST(SourceRef, SizeIs16Bits)
{
  EXPECT_EQ(sizeof(SourceRef), 2u);
}

TEST(SourceRef, DefaultIsNone)
{
  SourceRef ref = {};
  EXPECT_TRUE(ref.isNone());
  EXPECT_FALSE(ref.isInverted());
  EXPECT_EQ(ref.index, 0);
}

TEST(SourceRef, ClearResetsAll)
{
  SourceRef ref = SourceRef_(SOURCE_TYPE_TELEMETRY, 42, SOURCE_FLAG_INVERTED);
  ref.clear();
  EXPECT_TRUE(ref.isNone());
  EXPECT_FALSE(ref.isInverted());
  EXPECT_EQ(ref.index, 0);
}

TEST(SourceRef, Equality)
{
  SourceRef a = SourceRef_(SOURCE_TYPE_STICK, 2);
  SourceRef b = SourceRef_(SOURCE_TYPE_STICK, 2);
  SourceRef c = SourceRef_(SOURCE_TYPE_STICK, 3);
  SourceRef d = SourceRef_(SOURCE_TYPE_POT, 2);

  EXPECT_EQ(a, b);
  EXPECT_NE(a, c);
  EXPECT_NE(a, d);
}

TEST(SourceRef, InvertedFlag)
{
  SourceRef ref = SourceRef_(SOURCE_TYPE_STICK, 1, SOURCE_FLAG_INVERTED);
  EXPECT_TRUE(ref.isInverted());
  EXPECT_EQ(ref.type, SOURCE_TYPE_STICK);
  EXPECT_EQ(ref.index, 1);
}

TEST(SourceRef, TelemetryModifier)
{
  SourceRef ref = TelemetryRef_(98, TELEM_MAX);
  EXPECT_EQ(ref.type, SOURCE_TYPE_TELEMETRY);
  EXPECT_EQ(ref.index, 98);
  EXPECT_EQ(ref.modifier, TELEM_MAX);
  EXPECT_EQ(ref.position(), 98 * 3 + 2);

  // value, min and max of a sensor follow each other
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_TELEMETRY, 3), TelemetryRef_(1));
  EXPECT_EQ(SourceRef_(SOURCE_TYPE_TELEMETRY, 4), TelemetryRef_(1, TELEM_MIN));
  EXPECT_NE(TelemetryRef_(1), TelemetryRef_(1, TELEM_MIN));
}

// Every type and position either survives, or gives NONE (sources) or a switch
// that does not exist: a number from a script must never end up as another
// valid source or switch
TEST(SourceRef, AllCombinations)
{
  for (int type = 0; type < 256; type++) {
    for (uint32_t pos = 0; pos < 0x10000; pos += (pos < 2048 ? 1 : 251)) {
      for (uint8_t flags : {0, 1}) {
        const uint32_t packed = pos | (flags << 16) | ((uint32_t)type << 24);

        SourceRef src = SourceRef::fromUint32(packed);
        bool fits = type < SOURCE_TYPE_LAST && pos / sourceModifierCount(type) < 256;
        ASSERT_EQ(src.toUint32(), fits ? packed : 0u) << type << ":" << pos;

        ValueOrSource vos = {};
        vos.setSource(src);
        bool fitsVos = type != SOURCE_TYPE_TELEMETRY || src.index < 128;
        ASSERT_EQ(vos.isSource, 1);
        ASSERT_EQ(vos.toSourceRef(), fitsVos ? src : SourceRef{}) << type << ":" << pos;

        SwitchRef sw = SwitchRef::fromUint32(packed);
        fits = type < SWITCH_TYPE_LAST && pos / switchModifierCount(type) < 255;
        if (fits) {
          ASSERT_EQ(sw.toUint32(), packed) << type << ":" << pos;
        } else {
          // not NONE, which would be always on, unless it was NONE already
          ASSERT_EQ(sw.isNone(), type == SWITCH_TYPE_NONE) << type << ":" << pos;
          ASSERT_FALSE(isSwitchRefInRange(sw)) << type << ":" << pos;
        }
      }
    }
  }
}

// ---- SwitchRef struct tests ----

TEST(SwitchRef, SizeIs16Bits)
{
  EXPECT_EQ(sizeof(SwitchRef), 2u);
}

TEST(SwitchRef, DefaultIsNone)
{
  SwitchRef ref = {};
  EXPECT_TRUE(ref.isNone());
  EXPECT_FALSE(ref.isInverted());
}

TEST(SwitchRef, InvertedFlag)
{
  SwitchRef ref = SwitchRef_(SWITCH_TYPE_LOGICAL, 5, SWITCH_FLAG_INVERTED);
  EXPECT_TRUE(ref.isInverted());
  EXPECT_EQ(ref.type, SWITCH_TYPE_LOGICAL);
  EXPECT_EQ(ref.index, 5);
}

TEST(SwitchRef, Equality)
{
  SwitchRef a = SwitchRef_(SWITCH_TYPE_SWITCH, 10);
  SwitchRef b = SwitchRef_(SWITCH_TYPE_SWITCH, 10);
  SwitchRef c = SwitchRef_(SWITCH_TYPE_LOGICAL, 10);

  EXPECT_EQ(a, b);
  EXPECT_NE(a, c);
}

TEST(SourceRef, InvalidFlags)
{
  // flags other than inverted are not silently dropped
  const uint32_t src = SourceRef_(SOURCE_TYPE_CHANNEL, 1).toUint32();
  EXPECT_TRUE(SourceRef::fromUint32(src | 0x020000).isNone());
  const uint32_t sw = SwitchRef_(SWITCH_TYPE_ON, 0).toUint32();
  EXPECT_FALSE(isSwitchRefInRange(SwitchRef::fromUint32(sw | 0x020000)));
  EXPECT_FALSE(getSwitch(SwitchRef::fromUint32(sw | 0x020000)));
}

TEST(SwitchRef, Modifiers)
{
  SwitchRef sw = SwitchRef_(SWITCH_TYPE_SWITCH, 3 * 4 + 2);
  EXPECT_EQ(sw.index, 4);
  EXPECT_EQ(sw.modifier, 2);

  SwitchRef trim = SwitchRef_(SWITCH_TYPE_TRIM, 2 * 5 + 1);
  EXPECT_EQ(trim.index, 5);
  EXPECT_EQ(trim.modifier, 1);

  SwitchRef pos = SwitchRef_(SWITCH_TYPE_MULTIPOS, 6 * 2 + 5);
  EXPECT_EQ(pos.index, 2);
  EXPECT_EQ(pos.modifier, 5);
}

// ---- ValueOrSource struct tests ----

TEST(ValueOrSource, SizeIs16Bits)
{
  EXPECT_EQ(sizeof(ValueOrSource), 2u);
}

TEST(ValueOrSource, NumericValue)
{
  ValueOrSource v = {};
  v.setNumeric(42);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), 42);
}

TEST(ValueOrSource, NegativeNumericValue)
{
  ValueOrSource v = {};
  v.setNumeric(-100);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), -100);
}

TEST(ValueOrSource, SourceReference)
{
  SourceRef src = SourceRef_(SOURCE_TYPE_GVAR, 3);
  ValueOrSource v = {};
  v.setSource(src);

  EXPECT_EQ(v.isSource, 1);
  EXPECT_EQ(v.srcType, SOURCE_TYPE_GVAR);

  SourceRef back = v.toSourceRef();
  EXPECT_EQ(back.type, SOURCE_TYPE_GVAR);
  EXPECT_EQ(back.index, 3);
}

TEST(ValueOrSource, TelemetrySourceReference)
{
  SourceRef src = SourceRef_(SOURCE_TYPE_TELEMETRY, 240);  // sensor 80
  ValueOrSource v = {};
  v.setSource(src);

  EXPECT_EQ(v.isSource, 1);
  EXPECT_EQ(v.srcType, SOURCE_TYPE_TELEMETRY);

  SourceRef back = v.toSourceRef();
  EXPECT_EQ(back.type, SOURCE_TYPE_TELEMETRY);
  EXPECT_EQ(back.index, 80);
  EXPECT_EQ(back.modifier, TELEM_VALUE);
}

TEST(ValueOrSource, Clear)
{
  ValueOrSource v = {};
  v.setSource(SourceRef_(SOURCE_TYPE_GVAR, 5));
  v.clear();
  EXPECT_EQ(v.value, 0);
  EXPECT_EQ(v.isSource, 0);
}

TEST(ValueOrSource, NumberIsLimited)
{
  ValueOrSource v = {};
  v.setNumeric(32767);
  EXPECT_EQ(v.numericValue(), 16383);
  v.setNumeric(-32768);
  EXPECT_EQ(v.numericValue(), -16384);
  EXPECT_EQ(v.isSource, 0);
}

TEST(ValueOrSource, SwitchBetweenModes)
{
  ValueOrSource v = {};

  // Start as numeric
  v.setNumeric(75);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), 75);

  // Switch to source
  v.setSource(SourceRef_(SOURCE_TYPE_GVAR, 2));
  EXPECT_EQ(v.isSource, 1);
  EXPECT_EQ(v.srcType, SOURCE_TYPE_GVAR);

  // Switch back to numeric
  v.setNumeric(-50);
  EXPECT_EQ(v.isSource, 0);
  EXPECT_EQ(v.numericValue(), -50);
}
