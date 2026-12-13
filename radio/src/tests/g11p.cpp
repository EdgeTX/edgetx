// SPDX-License-Identifier: GPL-2.0-only
#include "gtests.h"

#if defined(RADIO_G11P)
#include "targets/st16/g11p_battery_voltage.h"
#include "targets/st16/g11p_charge_control.h"
#include "targets/st16/g11p_standby_meter.h"
#include "targets/st16/g11p_standby_wake.h"
#include "targets/st16/g11p_switch_sample.h"

TEST(G11P, BatteryVoltage)
{
  using namespace g11p_battery_voltage;
  EXPECT_EQ(0, fromRaw(0));
  EXPECT_EQ(0, fromRaw(4095));
  EXPECT_EQ(831, fromRaw(3737));
  for (unsigned raw = 1; raw < 4095; ++raw) {
    EXPECT_EQ((uint64_t(raw) * 831 + 3737 / 2) / 3737, fromRaw(raw));
  }
  EXPECT_EQ(-1, g11p_meter::percent(0));
  EXPECT_EQ(0, g11p_meter::percent(700));
  EXPECT_EQ(50, g11p_meter::percent(770));
  EXPECT_EQ(100, g11p_meter::percent(840));
}

TEST(G11P, StandbyDisplayUsesOnlyFreshPreEnableFrames)
{
  using namespace g11p_passive;
  Trace trace;
  trace.enter(0);
  const Sample valid{true, true, 1, 0, 0, Adc::ok};
  g11p_meter::StandbyMeter meter;
  auto poll = [&](unsigned now, int cv) {
    const bool wasHigh = trace.sawHigh;
    trace.poll(now, valid);
    meter.observe(trace, !wasHigh && trace.sawHigh, cv);
  };
  for (unsigned t = 0; t <= 440; t += 20) poll(t, 700);
  poll(460, 770);
  poll(480, 840); // a single spike must not win
  poll(500, 835); // already charging: this value must not participate
  EXPECT_TRUE(trace.sawHigh);
  EXPECT_EQ(50, meter.value());
  for (unsigned t = 520; t < 15480; t += 20) poll(t, 840);
  EXPECT_EQ(50, meter.value());
  poll(15500, 840);
  EXPECT_EQ(-1, meter.value());

  trace.enter(0);
  for (unsigned t = 0; t < 480; t += 20) poll(t, 770);
  poll(480, 0); // missed conversion immediately before enable
  poll(500, 840);
  EXPECT_EQ(-1, meter.value());
}

TEST(G11P, StandbyRejectsStaleSamplesAndDoesNotRearm)
{
  using namespace g11p_passive;
  struct MockPin {
    static void write(bool) {}
  };
  g11p_charge::Control<MockPin> control;
  const Sample valid{true, true, 1, 0, 0, Adc::ok};
  control.enter(0);
  for (unsigned t = 0; t <= 500; t += 20) control.poll(t, valid);
  EXPECT_TRUE(control.outputHigh);
  control.poll(751, valid);
  EXPECT_FALSE(control.outputHigh);
  EXPECT_EQ(Reason::gap, control.trace.stop);
  for (unsigned t = 760; t <= 1500; t += 20) control.poll(t, valid);
  EXPECT_FALSE(control.outputHigh);
  EXPECT_EQ(1u, control.highWrites);
}

TEST(G11P, InputsRejectUnpublishedOrAmbiguousSamples)
{
  G11pStandbyWake wake;
  EXPECT_FALSE(wake.sample(true, 2082));
  EXPECT_FALSE(wake.sample(true, 4095));
  EXPECT_FALSE(wake.sample(false, 4095));
  EXPECT_FALSE(wake.sample(true, 4095));
  EXPECT_FALSE(wake.sample(true, 4095));
  EXPECT_FALSE(wake.sample(true, 2082));
  EXPECT_TRUE(wake.sample(true, 2082));
  EXPECT_FALSE(wake.sample(true, 2082));

  int position = 1;
  EXPECT_TRUE(g11p_switch::decode(g11p_switch::tr4, 2082, 0, 1, 2, position));
  EXPECT_EQ(0, position);
  EXPECT_FALSE(g11p_switch::decode(g11p_switch::tr4, 0, 0, 1, 2, position));
  EXPECT_EQ(0, position);
  EXPECT_TRUE(g11p_switch::decode(g11p_switch::sw4, 2758, 0, 1, 2, position));
  EXPECT_EQ(2, position);
}
#endif
