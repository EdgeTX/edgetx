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

// The values of the model that the RT changes while it runs: trims, global
// variables, states of sticky switches, failsafe. Each side reports its changes
// one by one, the images leave them out. All of this is in the main loop.

#include <string.h>

#include <bitset>

#include "edgetx.h"
#include "os/time.h"
#include "rtif/rtif_owned.h"
#include "rtif/ui/rtif_ui.h"
#include "rtif/ui/rtif_ui_parts.h"

using namespace rtif;

constexpr uint32_t REPORT_MS = 1000;  // for the report of a write, for a dump
constexpr uint8_t MAX_WRITE_VALUES = 16;
constexpr uint8_t NO_PART = 0xFF;

static uint16_t rtOwned[OWNED_COUNT];  // what the RT has reported

// Values on their way to the RT. The first report of each ends that.
static struct {
  std::bitset<OWNED_COUNT> active;
  uint16_t values[OWNED_COUNT];
  uint32_t ms[OWNED_COUNT];
} sent;

// Reports that the UI has dropped, because it had another model. The RT does
// not repeat them, so the next dump of this model counts as newer there.
static struct {
  uint32_t modelId;
  std::bitset<OWNED_COUNT> values;
} marks;

static struct {
  enum : uint8_t { NONE, REQUESTED, COMPLETE } state;
  uint8_t nextPart;
  uint32_t ms;  // of its transmission
} request;

static char notice[80];  // a value that the RT would not take, or empty

void rtifUiOwnedStart()
{
  marks = {};
  notice[0] = 0;
  rtifUiOwnedReset();
}

void rtifUiOwnedReset()
{
  request = {request.NONE, NO_PART, 0};
  sent.active.reset();
}

void rtifUiOwnedKeepMarks(uint32_t modelId)
{
  if (marks.modelId != modelId) marks = {};
}

// ---- What the RT reports

static void changeModel(int index, const OwnedValue& v)
{
  const uint16_t raw = v.value;
  if (readOwned(g_model, index) == raw) return;
  writeOwned(g_model, index, raw);
  storageDirty(EE_MODEL);
  if (v.field == OWNED_GVAR && g_model.gvars[v.idx & 15].popup) {
    gvarLastChanged = v.idx & 15;
    gvarDisplayTimer = GVAR_DISPLAY_TIME;
  }
}

static void mark(uint32_t modelId, int index)
{
  if (marks.modelId != modelId) marks = {modelId, {}};
  marks.values.set(index);
}

// Returns true if the value of this model had one
static bool unmark(int index)
{
  if (marks.modelId != rtifUiModelId() || !marks.values[index]) return false;
  marks.values.reset(index);
  return true;
}

// Calls func with the index and the value of each entry
template <class Func>
static void forEach(const uint8_t* p, uint8_t n, Func func)
{
  for (; n; n--, p += sizeof(OwnedValue)) {
    OwnedValue v;
    memcpy(&v, p, sizeof(v));
    const bool rtNewer = v.field & OWNED_RT_NEWER;
    v.field &= ~OWNED_RT_NEWER;
    if (ownedValueOk(v.field, v.idx, v.value)) func(ownedIndex(v), v, rtNewer);
  }
}

void rtifUiOwnedEvent(const uint8_t* payload)
{
  OwnedList list;
  memcpy(&list, payload, sizeof(list));
  const bool isMine = list.modelId == rtifUiModelId();
  forEach(payload + sizeof(list), list.n,
          [&](int index, const OwnedValue& v, bool) {
            if (!isMine) {
              mark(list.modelId, index);
              return;
            }
            const uint16_t raw = v.value;
            rtOwned[index] = raw;
            unmark(index);
            // The report of the own write: the UI can have a later value
            const bool isEcho = sent.active[index] && sent.values[index] == raw;
            sent.active.reset(index);
            if (!isEcho) changeModel(index, v);
          });
}

void rtifUiOwnedDump(const uint8_t* payload)
{
  OwnedDump head;
  memcpy(&head, payload, sizeof(head));
  const bool isMine = head.modelId == rtifUiModelId();
  forEach(payload + sizeof(head), head.n,
          [&](int index, const OwnedValue& v, bool rtNewer) {
            if (!isMine) {
              if (rtNewer) mark(head.modelId, index);
              return;
            }
            rtOwned[index] = v.value;
            // Otherwise the next comparison sends the value of the UI
            if (unmark(index) || rtNewer) changeModel(index, v);
          });

  // Each part counts, but the dump is complete only with all of them in order
  if (head.part != 0 && head.part != request.nextPart) {
    request.nextPart = NO_PART;
    return;
  }
  request.nextPart = head.last ? NO_PART : head.part + 1;
  if (head.last && request.state == request.REQUESTED)
    request.state = request.COMPLETE;
}

// ---- What the UI sends

bool rtifUiOwnedPoll()
{
  if (!rtifUiMirrorOpen()) {
    request.state = request.NONE;
    return true;
  }
  if (request.state == request.COMPLETE) return true;
  const uint32_t now = time_get_ms();
  if ((request.state == request.NONE || now - request.ms >= REPORT_MS) &&
      uiLink.send(MSG_OWNED_DUMP_REQ, nullptr, 0)) {
    request.state = request.REQUESTED;
    request.ms = now;
    sent.active.reset();
  }
  return false;
}

static bool write(const int* indices, uint8_t n)
{
  uint8_t p[sizeof(OwnedList) + MAX_WRITE_VALUES * sizeof(OwnedValue)];
  const OwnedList list = {rtifUiModelId(), n};
  memcpy(p, &list, sizeof(list));
  for (uint8_t i = 0; i < n; i++) {
    const OwnedValue v =
        toOwnedValue(indices[i], readOwned(g_model, indices[i]));
    memcpy(p + sizeof(list) + i * sizeof(v), &v, sizeof(v));
  }
  if (!uiLink.send(MSG_OWNED_WRITE, p, sizeof(list) + n * sizeof(OwnedValue)))
    return false;
  for (uint8_t i = 0; i < n; i++) {
    sent.active.set(indices[i]);
    sent.values[indices[i]] = readOwned(g_model, indices[i]);
    sent.ms[indices[i]] = time_get_ms();
  }
  return true;
}

bool rtifUiOwnedCompare()
{
  const uint32_t now = time_get_ms();
  int indices[MAX_WRITE_VALUES];
  uint8_t n = 0;
  bool hasPlace = true;
  notice[0] = 0;
  for (int i = 0; i < OWNED_COUNT; i++) {
    const uint16_t raw = readOwned(g_model, i);
    const OwnedValue v = toOwnedValue(i, raw);
    if (!ownedValueOk(v.field, v.idx, v.value)) {
      // Only a trim or a global variable can be wrong
      if (!notice[0])
        snprintf(notice, sizeof(notice), "%s flightModeData[%d]",
                 STR_RT_REJECTED, v.idx >> 4);
      continue;
    }
    if (request.state != request.COMPLETE || !hasPlace || raw == rtOwned[i])
      continue;
    if (sent.active[i] && now - sent.ms[i] < REPORT_MS) continue;
    indices[n++] = i;
    if (n < MAX_WRITE_VALUES) continue;
    hasPlace = write(indices, n);
    n = 0;
  }
  return hasPlace && (!n || write(indices, n));
}

const char* rtifUiOwnedBanner() { return notice[0] ? notice : nullptr; }
