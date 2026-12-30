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

// Telemetry between a Crossfire or Multi module and the UI with its Lua scripts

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
#define HOTT_TIME 300   /*ms*/

// While a script shows the text pages of HoTT, each frame has this byte. The
// link task writes it while the scheduler is suspended.
static struct {
  uint8_t module;
  uint8_t byte;
  bool on;
  uint32_t ms;  // of its arrival
} hott;

static bool isFrame(const uint8_t* frame, uint8_t len)
{
  // Address, length of the rest, type, data, CRC from the type on
  return len >= 4 && frame[0] == MODULE_ADDRESS && frame[1] == len - 2 &&
         crc8(frame + 2, len - 3) == frame[len - 1];
}

static uint32_t lastMs;  // of the last accepted one

static bool isRateOk()
{
  const uint32_t now = time_get_ms();
  if (now - lastMs < MIN_DISTANCE) return false;
  lastMs = now;
  return true;
}

static bool isMulti(uint8_t module)
{
  return moduleState[module].protocol == PROTOCOL_CHANNELS_MULTIMODULE &&
         isModuleMultimodule(module);
}

static uint8_t endpointOf(uint8_t module)
{
  return module == INTERNAL_MODULE ? 0 : TELEMETRY_ENDPOINT_SPORT;
}

static bool isValid(uint8_t module, const uint8_t* frame, uint8_t len)
{
  if (module >= NUM_MODULES) return false;
  if (isMulti(module)) return len <= PROTO_MULTI_TX;
  return moduleState[module].protocol == PROTOCOL_CHANNELS_CROSSFIRE &&
         isModuleCrossfire(module) && isFrame(frame, len);
}

void rtifTunnelTx(const uint8_t* payload, uint8_t len)
{
  const uint8_t module = payload[offsetof(TunTelem, module)];
  const uint8_t* frame = payload + sizeof(TunTelem);
  len -= sizeof(TunTelem);
  const bool valid = isValid(module, frame, len);
  const bool isHott = valid && isMulti(module) && IS_HOTT_MULTI(module);
  if (!valid || (!isHott && !outputTelemetryBuffer.isAvailable()) ||
      !isRateOk()) {
    rtMsgsDropped = rtMsgsDropped + 1;
    return;
  }
  if (isHott) {
    scheduler_suspend();
    hott = {module, frame[len - 1], true, time_get_ms()};
    scheduler_resume();
    return;
  }
  // The mixer takes the buffer when the destination is set
  for (uint8_t i = 0; i < len; i++) outputTelemetryBuffer.pushByte(frame[i]);
  outputTelemetryBuffer.setDestination(endpointOf(module));
}

bool rtifTunnelCredit()
{
  return outputTelemetryBuffer.isAvailable() ||
         time_get_ms() - lastMs < MIN_DISTANCE;
}

uint8_t rtifMultiBytes(uint8_t module, uint8_t* to)
{
  if (IS_HOTT_MULTI(module)) {
    if (time_get_ms() - hott.ms >= HOTT_TIME) hott.on = false;
    if (!hott.on || hott.module != module) return 0;
    *to = hott.byte;
    return 1;
  }
  if (outputTelemetryBuffer.destination != endpointOf(module)) return 0;
  const uint8_t len = outputTelemetryBuffer.size;
  memcpy(to, outputTelemetryBuffer.data, len);
  outputTelemetryBuffer.reset();
  return len;
}

void rtifTunnelClear()
{
  outputTelemetryBuffer.reset();
  hott.on = false;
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

void rtifTunnelRx(uint8_t module, const uint8_t* data, int length, bool always)
{
  scheduler_suspend();
  if ((subscribed || always) && length > 0 && length <= PROTO_TUNNEL_RX &&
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
