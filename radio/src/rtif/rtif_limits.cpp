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

// Compares the limits of the protocol with those of EdgeTX. The protocol core
// has its own constants, so that it does not depend on EdgeTX. This file
// contains no code.

#include "edgetx.h"
#include "hal/key_driver.h"
#include "hal/module_driver.h"
#include "rtif/rt_image.h"
#include "rtif/rtif_proto.h"
#include "telemetry/crossfire.h"
#include "telemetry/telemetry_holders.h"
#include "telemetry/telemetry_sensors.h"

#if defined(RTIF_ROLE_RT)
#include "rtif/rt/rtif_rt.h"
#endif

using namespace rtif;

#define SAME(protocol, edgetx)                        \
  static_assert(int32_t(protocol) == int32_t(edgetx), \
                "Limit of the protocol: " #edgetx)
#define FITS(protocol, edgetx)                        \
  static_assert(int32_t(edgetx) <= int32_t(protocol), \
                "Limit of the protocol: " #edgetx)

// Inputs and channels
SAME(PROTO_MAX_INPUTS, MAX_STICKS + MAX_POTS);
FITS(sizeof(StInputsTail::switches) * 8 / 2, MAX_SWITCHES);
FITS(sizeof(StInputsTail::keys) * 8, MAX_KEYS);
SAME(sizeof(StFast::cfsState) * 8, DATA_FUNCTION_SWITCHES);
SAME(PROTO_CHANNELS, MAX_OUTPUT_CHANNELS);
SAME(PROTO_SUB_EX_CHANS, MAX_OUTPUT_CHANNELS);
SAME(PROTO_SUB_ANAS, MAX_INPUTS);
SAME(PROTO_SUB_TRAINER, MAX_TRAINER_CHANNELS);
FITS(INT16_MAX, MIXSRC_LAST);

// Model
SAME(PROTO_LOGICAL_SWITCHES, MAX_LOGICAL_SWITCHES);
SAME(PROTO_FLIGHT_MODES, MAX_FLIGHT_MODES);
SAME(PROTO_TRIMS, MAX_TRIMS);
SAME(PROTO_LAST_TRIM_MODE, TRIM_MODE_3POS);
SAME(PROTO_TRIM_MODE_NONE, TRIM_MODE_NONE);
SAME(PROTO_GVARS, MAX_GVARS);
SAME(PROTO_GVAR_MIN, GVAR_MIN);
SAME(PROTO_GVAR_MAX, GVAR_MAX + MAX_FLIGHT_MODES - 1);
SAME(sizeof(StFast::functions[0]), sizeof(MASK_FUNC_TYPE));
SAME(sizeof(StFast::functionSwitches[0]), sizeof(MASK_CFN_TYPE));
FITS(sizeof(MASK_CFN_TYPE) * 8, MAX_SPECIAL_FUNCTIONS);
SAME(PROTO_FILE_NAME, LEN_FUNCTION_NAME);
SAME(PROTO_SCRIPTS, MAX_SCRIPTS);
SAME(PROTO_SCRIPT_OUTPUTS, MAX_SCRIPT_OUTPUTS);
SAME(PROTO_MODULES, NUM_MODULES);
SAME(PROTO_TIMERS, MAX_TIMERS);
SAME(6161, RTIMG_MODEL_SIZE);
SAME(918, RTIMG_RADIO_SIZE);

// Telemetry
SAME(PROTO_SENSORS, MAX_TELEMETRY_SENSORS);
SAME(PROTO_CELLS, MAX_CELLS);
SAME(PROTO_SENSOR_TEXT, TELEMETRY_SENSOR_TEXT_LENGTH);
SAME(PROTO_MODULE_NAME, CRSF_NAME_MAXSIZE);
#if defined(RTIF_ROLE_RT)
SAME(PROTO_TUNNEL_RX, TELEMETRY_RX_PACKET_SIZE);
SAME(PROTO_TUNNEL_TX, TELEMETRY_OUTPUT_BUFFER_SIZE);
SAME(TARGET_RADIO, RTIF_TARGET_RADIO);
SAME(TARGET_MODEL, RTIF_TARGET_MODEL);
#endif

// Numbers of enumerations
SAME(0, MODULE_MODE_NORMAL);
SAME(1, MODULE_MODE_SPECTRUM_ANALYSER);
SAME(2, MODULE_MODE_GET_HARDWARE_INFO);
SAME(3, MODULE_MODE_MODULE_SETTINGS);
SAME(4, MODULE_MODE_REGISTER);
SAME(5, MODULE_MODE_BIND);
SAME(6, MODULE_MODE_SHARE);
SAME(7, MODULE_MODE_RANGECHECK);
SAME(8, MODULE_MODE_RESET);
SAME(9, MODULE_MODE_AUTHENTICATION);
SAME(PROTO_LAST_MODULE_MODE, MODULE_MODE_OTA_UPDATE);

SAME(0, PROTOCOL_CHANNELS_UNINITIALIZED);
SAME(1, PROTOCOL_CHANNELS_NONE);
SAME(2, PROTOCOL_CHANNELS_PPM);
SAME(3, PROTOCOL_CHANNELS_PXX1);
SAME(4, PROTOCOL_CHANNELS_DSM2);
SAME(5, PROTOCOL_CHANNELS_CROSSFIRE);
SAME(6, PROTOCOL_CHANNELS_MULTIMODULE);
SAME(7, PROTOCOL_CHANNELS_SBUS);
SAME(8, PROTOCOL_CHANNELS_PXX2);
SAME(9, PROTOCOL_CHANNELS_AFHDS2A);
SAME(10, PROTOCOL_CHANNELS_AFHDS3);
SAME(11, PROTOCOL_CHANNELS_GHOST);
SAME(PROTO_LAST_CHANNELS_PROTOCOL, PROTOCOL_CHANNELS_DSMP);

SAME(CALIB_STEP_START, CALIB_START);
SAME(CALIB_STEP_MIDPOINT, CALIB_SET_MIDPOINT);
SAME(CALIB_STEP_MOVE_STICKS, CALIB_MOVE_STICKS);
SAME(CALIB_STEP_STORE, CALIB_STORE);

SAME(PROTO_FIRST_EVENT_CATEGORY, PHASE_AUDIO_CATEGORY);
SAME(3, SWITCH_AUDIO_CATEGORY);
SAME(PROTO_LAST_EVENT_CATEGORY, LOGICAL_SWITCH_AUDIO_CATEGORY);

// The first value finds a condition in the middle of AUDIO_SOUNDS: the
// numbers must be the same on all boards
SAME(41, AU_SPECIAL_SOUND_FIRST);
SAME(PROTO_AUDIO_EVENTS, AU_SPECIAL_SOUND_LAST);
