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

// AX12 key/LED matrix, run from the 1 ms tick: every tick lights the next LED
// phase (PC2 high, one cathode K0-K2 driven low, the strobes as anodes); every
// KEYS_SCAN_PERIOD_MS-th tick then scans the keys (PC2 low, senses input
// pull-up, each strobe low in turn). Replaces keysInit/readKeys/readTrims of
// hal/key_driver.cpp and provides the board switch API for SA-SF and the group
// buttons.
//
// The cathodes not lit stay inputs with pull-up: nothing needs to drive them.
//
// After keysInit() the tick owns GPIOB CFGLR (K0-K2 switch between input
// and output): no other code may reconfigure PB0-PB7 from then on.

#include "at32_cmsis.h"

#include "board.h"
#include "hal/key_driver.h"
#include "hal/switch_driver.h"
#include "targets/common/arm/stm32/delays_driver.h"

// Settle time after a strobe goes low. The sense lines need up to 0.1 us; 2 us
// keeps a 20x margin, so the scan tick takes about 23 us at priority 0. The
// release of a cathode is fast because gpio_init(IN_PU) drives the line high for
// one RMW first (at32_gpio.cpp): if that order changes, measure again.
#define KEYS_SETTLE_US 2

#define KEYS_SCAN_PERIOD_MS 10

static const gpio_t _strobes[] = {
  KEYS_STROBE0_GPIO, KEYS_STROBE1_GPIO, KEYS_STROBE2_GPIO,
  KEYS_STROBE3_GPIO, KEYS_STROBE4_GPIO,
};

static const gpio_t _senses[] = {
  KEYS_SENSE0_GPIO, KEYS_SENSE1_GPIO, KEYS_SENSE2_GPIO,
  KEYS_SENSE3_GPIO, KEYS_SENSE4_GPIO,
};

#define N_STROBES (sizeof(_strobes) / sizeof(_strobes[0]))
#define N_SENSES (sizeof(_senses) / sizeof(_senses[0]))

// LED phases: cathode = sense index, LED bits
// first_bit.. map to the strobe indexes in anode[]
struct led_phase_t {
  uint8_t cathode;
  uint8_t first_bit;
  uint8_t n_bits;
  uint8_t anode[N_STROBES];
};

static const led_phase_t _led_phases[] = {
  {0, 0, 4, {0, 1, 2, 3}},     // K0 PB7: b0 PA15, b1 PC12, b2 PD2, b3 PC0
  {1, 4, 5, {1, 0, 2, 3, 4}},  // K1 PB6: b4 PC12, b5 PA15, b6 PD2, b7 PC0, b8 PC1
  {2, 9, 1, {0}},              // K2 PB5: b9 PA15
};

#define N_LED_PHASES (sizeof(_led_phases) / sizeof(_led_phases[0]))

#define NO_CATHODE 0xFF

static volatile bool _ready;
// Bit = strobe * 5 + sense; 1 = closed
static volatile uint32_t _matrix;
static volatile uint32_t _leds;
static uint8_t _led_phase;
static uint8_t _scan_div;
static uint8_t _lit_cathode;  // K index driven low, NO_CATHODE: all inputs

void keysInit()
{
  _ready = false;
  for (auto pin : _strobes) {
    gpio_clear(pin);
    gpio_init(pin, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  }
  for (auto pin : _senses) gpio_init(pin, GPIO_IN_PU, GPIO_PIN_SPEED_LOW);

  gpio_clear(LEDS_ENABLE_GPIO);
  gpio_init(LEDS_ENABLE_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);

  // charge state to Android: both signals off
  gpio_set(CHARGE_STATE1_GPIO);
  gpio_init(CHARGE_STATE1_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_set(CHARGE_STATE2_GPIO);
  gpio_init(CHARGE_STATE2_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);

  _matrix = 0;
  _lit_cathode = NO_CATHODE;
  _led_phase = 0;
  _scan_div = 0;
  _ready = true;
}

void ledsSetMatrix(uint32_t bits) { _leds = bits; }

static void _release_cathode()
{
  if (_lit_cathode == NO_CATHODE) return;
  gpio_init(_senses[_lit_cathode], GPIO_IN_PU, GPIO_PIN_SPEED_LOW);
  _lit_cathode = NO_CATHODE;
}

static void _led_tick()
{
  const led_phase_t& ph = _led_phases[_led_phase];
  if (++_led_phase >= N_LED_PHASES) _led_phase = 0;

  for (auto pin : _strobes) gpio_clear(pin);  // anodes off first
  _release_cathode();  // the phases use distinct cathodes K0-K2 in turn
  gpio_clear(_senses[ph.cathode]);
  gpio_init(_senses[ph.cathode], GPIO_OUT, GPIO_PIN_SPEED_LOW);
  _lit_cathode = ph.cathode;
  gpio_set(LEDS_ENABLE_GPIO);

  uint32_t leds = _leds >> ph.first_bit;
  for (uint8_t b = 0; b < ph.n_bits; b++) {
    if (leds & (1UL << b)) gpio_set(_strobes[ph.anode[b]]);
  }
}

static uint32_t _scan()
{
  gpio_clear(LEDS_ENABLE_GPIO);
  _release_cathode();  // all senses are inputs with pull-up now
  for (auto pin : _strobes) gpio_set(pin);

  uint32_t m = 0;
  for (uint8_t s = 0; s < N_STROBES; s++) {
    gpio_clear(_strobes[s]);
    delay_us(KEYS_SETTLE_US);
    for (uint8_t k = 0; k < N_SENSES; k++) {
      if (!gpio_read(_senses[k])) m |= 1UL << (s * N_SENSES + k);
    }
    gpio_set(_strobes[s]);
  }
  return m;
}

void keysTick1ms()
{
  if (!_ready) return;

  _led_tick();
  if (++_scan_div >= KEYS_SCAN_PERIOD_MS) {
    _scan_div = 0;
    _matrix = _scan();
  }
}

// No EdgeTX navigation keys on the AX12 (the UI runs on Android)
uint32_t readKeys() { return 0; }

// Trim bits in EdgeTX order (LH-, LH+, LV-, LV+, RV-, RV+, RH-, RH+) from the
// matrix bits (T4 = LH, T3 = LV, T2 = RV, T1 = RH)
static const uint8_t _trim_bits[] = {23, 22, 11, 16, 1, 6, 18, 17};

uint32_t readTrims()
{
  uint32_t m = _matrix;
  uint32_t trims = 0;
  for (uint8_t i = 0; i < sizeof(_trim_bits); i++) {
    if (m & (1UL << _trim_bits[i])) trims |= 1UL << i;
  }
  return trims;
}

// 2-pos: bit set = up. 3-pos: up bit / none = middle / down bit
#define NO_BIT 0xFF

struct ax12_switch_t {
  char name[4];
  uint8_t up_bit;    // NO_BIT: button
  uint8_t down_bit;  // NO_BIT: 2-pos
};

static const ax12_switch_t _switches[] = {
  {"SA", 13, NO_BIT},
  {"SB", 8, 3},
  {"SC", 7, 2},
  {"SD", 12, NO_BIT},
  {"SE", 9, 4},
  {"SF", 19, 14},
  // Group buttons from left to right, the function switches: pressed = down
  {"SW1", NO_BIT, 21},
  {"SW2", NO_BIT, 20},
  {"SW3", NO_BIT, 15},
  {"SW4", NO_BIT, 10},
  {"SW5", NO_BIT, 0},
  {"SW6", NO_BIT, 5},
};

#define FIRST_CUSTOM_SWITCH 6

#define N_SWITCHES (sizeof(_switches) / sizeof(_switches[0]))

// the matrix is set up by keysInit()
void boardInitSwitches() {}

uint8_t boardGetMaxSwitches() { return N_SWITCHES; }

SwitchHwPos boardSwitchGetPosition(uint8_t idx)
{
  if (idx >= N_SWITCHES) return SWITCH_HW_UP;
  const ax12_switch_t& sw = _switches[idx];
  uint32_t m = _matrix;
  if (sw.up_bit == NO_BIT)
    return (m & (1UL << sw.down_bit)) ? SWITCH_HW_DOWN : SWITCH_HW_UP;
  if (sw.down_bit == NO_BIT)
    return (m & (1UL << sw.up_bit)) ? SWITCH_HW_UP : SWITCH_HW_DOWN;
  if (m & (1UL << sw.up_bit)) return SWITCH_HW_UP;
  if (m & (1UL << sw.down_bit)) return SWITCH_HW_DOWN;
  return SWITCH_HW_MID;
}

const char* boardSwitchGetName(uint8_t idx)
{
  return idx < N_SWITCHES ? _switches[idx].name : "";
}

SwitchHwType boardSwitchGetType(uint8_t idx)
{
  return (idx < FIRST_CUSTOM_SWITCH && _switches[idx].down_bit != NO_BIT)
             ? SWITCH_HW_3POS
             : SWITCH_HW_2POS;
}

SwitchConfig boardSwitchGetDefaultConfig(uint8_t idx)
{
  if (idx >= N_SWITCHES) return SWITCH_NONE;
  return boardSwitchGetType(idx) == SWITCH_HW_2POS ? SWITCH_2POS : SWITCH_3POS;
}

bool boardIsCustomSwitch(uint8_t idx)
{
  return idx >= FIRST_CUSTOM_SWITCH && idx < N_SWITCHES;
}

uint8_t boardGetCustomSwitchIdx(uint8_t idx)
{
  return idx - FIRST_CUSTOM_SWITCH;
}
