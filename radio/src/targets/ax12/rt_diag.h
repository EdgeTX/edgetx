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

#pragma once

// State of the RT for a debugger, which can read it while the program runs. It is
// at the start of RTIF_NOINIT and survives a reset.

#include <stdint.h>

#define RT_DIAG_SIZE 256  // of the space in rt.ld
#define RT_DIAG_MAGIC 0x34474944  // "DIG4"

struct RtDiag {
  uint32_t magic;
  uint32_t bootCount;      // starts since power-on
  uint32_t ctrlsts;        // reset flags of the last start (CRM CTRLSTS)
  uint32_t watchdogResets;
  uint32_t uptimeMs;
  uint32_t loadPermille;   // CPU load of the last second
  uint32_t loadMaxPermille;
  uint32_t mixerMaxUs;     // longest mixer run
  uint32_t mixerRuns;
  uint32_t uartOverrun;
  uint32_t uartFraming;
  uint32_t uartNoise;
  uint32_t eventsDropped;
  uint32_t uiLink;         // 1: the UI is connected
  // Of the last fault, 0: none
  uint32_t faults;
  uint32_t faultPc;
  uint32_t faultLr;
  uint32_t faultCfsr;
  uint32_t faultBfar;
  uint32_t modelId;        // of the model that the RT runs, 0: none
  uint32_t noImages;       // SUMMARY_NO_RADIO, SUMMARY_NO_MODEL
  uint32_t startupHold;    // HOLD_*: keeps the pulses off
  uint32_t pulses;         // 1: the mixer runs with outputs
  // Internal module or the one in the bay, see also RtModuleDiag
  uint32_t moduleFrames;   // valid ones from the module
  uint32_t moduleCrcErrors;
  uint32_t moduleModelIds; // frames with the model ID to the module
  uint32_t moduleOverrun;
  uint32_t moduleFraming;
  uint32_t moduleNoise;
  uint32_t moduleGapUs;    // longest time between two channel frames
  uint32_t moduleSupplyMs; // from the start until the supply came on, 0: never
  uint32_t moduleFirstFrameMs;
  uint32_t modulePower;    // supplies that are on, internal module 1 (PB9),
                           // bay 2 (PB8) and 4 (PC15), which belong together
  uint32_t uplinkMax;      // highest uplink quality, above 0: a receiver was
                           // connected
  uint32_t moduleDropped;  // frames that the port has not let through
  uint32_t leftVertical;   // the stick, 0-4095, as the bootloader reads it
  // First block of a firmware for the bootloader, see rt_ui.h
  uint32_t matches;
  uint32_t matchReboots;   // those that have reset the RT
  uint32_t matchWriting;   // 1: at the last of these a slot was being written
  // These two also have the time without a UI
  uint32_t heartbeatGapMs; // longest time between two heartbeats of the UI
  uint32_t loopGapMs;      // longest time without progress of its main loop,
                           // seen at the heartbeats
  uint32_t linkResets;     // since the start of the RT
};
static_assert(sizeof(RtDiag) <= RT_DIAG_SIZE);
extern "C" volatile RtDiag rtDiag;  // rt.ld has its address
