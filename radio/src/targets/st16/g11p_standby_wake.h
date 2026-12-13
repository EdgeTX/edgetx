#pragma once
#include "g11p_joystick.h"

// Standby has no keysPollingCycle. Require a stable release before arming,
// including after a failed conversion. One event per stable centre press.
struct G11pStandbyWake {
  bool armed = false;
  unsigned releases = 0, centres = 0;
  bool sample(bool fresh, uint16_t value) {
    if (!fresh) { armed = false; releases = centres = 0; return false; }
    if (g11pJoystickReleased(value)) {
      centres = 0;
      if (releases < 2) ++releases;
      if (releases == 2) armed = true;
    } else {
      releases = 0;
      if (armed && decodeJoystick(value) == G11P_JOY_ACT_CENTER) {
        if (++centres == 2) { centres = 0; armed = false; return true; }
      } else { centres = 0; armed = false; }
    }
    return false;
  }
};
