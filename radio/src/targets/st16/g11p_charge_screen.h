#pragma once

// Read-only controller state for the charge screen. Neither flag is a
// measurement of battery current, state of charge, or charge termination.
struct G11pChargeScreenState {
  bool active;
  bool stopped;
};
G11pChargeScreenState g11pGetChargeScreenState();
// Display cache only, -1 if unavailable. Never triggers an ADC conversion.
int g11pStandbyPercent();
