#pragma once
#include <stdint.h>
// Functional freshness marker: required by standby qualification and wake.
// Increment only after the completed scan has published its analog values.
extern volatile uint32_t g11pInputPublication;
