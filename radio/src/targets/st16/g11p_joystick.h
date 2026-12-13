#pragma once
#include <stdint.h>

enum G11PJoyAction {
  G11P_JOY_ACT_NONE = 0,
  G11P_JOY_ACT_UP,
  G11P_JOY_ACT_DOWN,
  G11P_JOY_ACT_LEFT,
  G11P_JOY_ACT_RIGHT,
  G11P_JOY_ACT_CENTER,
};


// Measured 12-bit TR_ADC on G11P JP. Accept stable plateaus only;
// leave gaps between directions and reject zero/uninitialized samples.
static inline bool g11pJoystickReleased(uint16_t v)
{
  return v >= 4095 - 96 && v <= 4095;
}

static inline G11PJoyAction decodeJoystick(uint16_t v)
{
  constexpr int margin = 96;
  if (v >= 692  - margin && v <= 692  + margin) return G11P_JOY_ACT_RIGHT;
  if (v >= 1381 - margin && v <= 1381 + margin) return G11P_JOY_ACT_UP;
  if (v >= 2082 - margin && v <= 2082 + margin) return G11P_JOY_ACT_CENTER;
  if (v >= 2778 - margin && v <= 2778 + margin) return G11P_JOY_ACT_LEFT;
  if (v >= 3468 - margin && v <= 3468 + margin) return G11P_JOY_ACT_DOWN;
  return G11P_JOY_ACT_NONE;
}
