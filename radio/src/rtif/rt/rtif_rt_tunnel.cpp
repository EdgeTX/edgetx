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

// Telemetry between a Crossfire module and the Lua scripts of the UI

#include <string.h>

#include "crc.h"
#include "edgetx.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "telemetry/crossfire.h"
#include "telemetry/telemetry.h"

using namespace rtif;

// ---- To the module, only for the link task

#define MIN_DISTANCE 40 /*ms*/

static bool isFrame(const uint8_t* frame, uint8_t len)
{
  // Address, length of the rest, type, data, CRC from the type on
  return len >= 4 && frame[0] == MODULE_ADDRESS && frame[1] == len - 2 &&
         crc8(frame + 2, len - 3) == frame[len - 1];
}

static bool isRateOk()
{
  static uint32_t lastMs;
  const uint32_t now = time_get_ms();
  if (now - lastMs < MIN_DISTANCE) return false;
  lastMs = now;
  return true;
}

void rtifTunnelTx(const uint8_t* payload, uint8_t len)
{
  const uint8_t module = payload[offsetof(TunTelem, module)];
  const uint8_t* frame = payload + sizeof(TunTelem);
  len -= sizeof(TunTelem);
  if (module >= NUM_MODULES ||
      moduleState[module].protocol != PROTOCOL_CHANNELS_CROSSFIRE ||
      !isFrame(frame, len) || !outputTelemetryBuffer.isAvailable() ||
      !isRateOk()) {
    rtMsgsDropped = rtMsgsDropped + 1;
    return;
  }
  // The mixer takes the buffer when the destination is set
  for (uint8_t i = 0; i < len; i++) outputTelemetryBuffer.pushByte(frame[i]);
  outputTelemetryBuffer.setDestination(
      module == INTERNAL_MODULE ? 0 : TELEMETRY_ENDPOINT_SPORT);
}

// ---- From the module. The timer task writes the frames into the ring, the
// link task reads them, both while the scheduler is suspended. Each frame
// follows its length and its module.

static uint8_t ring[256];
static uint8_t first;
static uint16_t count;
static bool subscribed;

void rtifTunnelSubscribe(bool on)
{
  scheduler_suspend();
  subscribed = on;
  count = 0;
  scheduler_resume();
}

static void push(uint8_t byte) { ring[(uint8_t)(first + count++)] = byte; }

static uint8_t pop()
{
  count--;
  return ring[first++];
}

void rtifTunnelRx(uint8_t module, const uint8_t* data, int length)
{
  scheduler_suspend();
  if (subscribed && length > 0 && length <= PROTO_TUNNEL_RX &&
      count + 2 + length <= (int)sizeof(ring)) {
    push(length);
    push(module);
    for (int i = 0; i < length; i++) push(data[i]);
  }
  scheduler_resume();
}

size_t rtifTunnelMessage(Link& link, uint8_t* msg)
{
  static uint8_t payload[sizeof(TunTelem) + PROTO_TUNNEL_RX];
  uint8_t len = 0;
  scheduler_suspend();
  if (count) {
    len = sizeof(TunTelem) + pop();
    for (uint8_t i = 0; i < len; i++) payload[i] = pop();
  }
  scheduler_resume();
  return len ? link.unreliable(MSG_TUN_TELEM_RX, payload, len, msg) : 0;
}
