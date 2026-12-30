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

// Reports of the owned values: the RT sends them when they change, takes over
// those of the UI and sends all of them on request. rtNewer marks a change of
// the RT until it is sure that the UI has handled it.

#include <string.h>

#include "edgetx.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"
#include "rtif/rtif_owned.h"
#include "switches.h"

using namespace rtif;

#define SCAN_PERIOD 100 /*ms*/
#define MAX_EVENT_VALUES 39
#define MAX_DUMP_VALUES 38

// One for each owned value
struct Bits {
  uint32_t words[(OWNED_COUNT + 31) / 32];
  bool get(int i) const { return words[i / 32] >> i % 32 & 1; }
  void set(int i, bool on)
  {
    const uint32_t bit = 1u << i % 32;
    words[i / 32] = on ? words[i / 32] | bit : words[i / 32] & ~bit;
  }
};

// Written by the link task, and by housekeeping when the model changes. The
// scheduler is suspended for both.
static struct {
  uint16_t reported[OWNED_COUNT];
  uint8_t reportSeq[OWNED_COUNT];  // of the frame with the last report
  Bits toReport;
  Bits rtNewer;
  Bits seqValid;
  Bits clearPending;  // the UI has the value, rtNewer ends soon
} owned;

static uint8_t lastAck = 0xFF;

// uiLoopCounter of the first heartbeat after the last acknowledged report
static uint32_t baseline;
static enum : uint8_t {
  BASELINE_NONE,
  BASELINE_NEXT,
  BASELINE_SET
} baselineState;

static struct {
  bool active;
  bool queued;  // the last part has no sequence number yet
  uint8_t part;
  uint32_t modelId;
} dump;

static bool isNoModel() { return rtState & SUMMARY_NO_MODEL; }

void rtifOwnedReset(const uint32_t* rtNewer)
{
  memset(&owned, 0, sizeof(owned));
  if (rtNewer) memcpy(&owned.rtNewer, rtNewer, sizeof(owned.rtNewer));
  for (int i = 0; i < OWNED_COUNT; i++)
    owned.reported[i] = readOwned(g_model, i);
}

void rtifOwnedSave(uint16_t* values, uint32_t* rtNewer)
{
  Bits newer = owned.rtNewer;
  for (int i = 0; i < OWNED_COUNT; i++) {
    values[i] = readOwned(g_model, i);
    // The scan has not found it yet
    if (values[i] != owned.reported[i]) newer.set(i, true);
  }
  memcpy(rtNewer, &newer, sizeof(newer));
}

void rtifOwnedLinkDown()
{
  scheduler_suspend();
  memset(&owned.seqValid, 0, sizeof(owned.seqValid));
  memset(&owned.clearPending, 0, sizeof(owned.clearPending));
  scheduler_resume();
  lastAck = 0xFF;
  baselineState = BASELINE_NONE;
  dump = {};
}

// A new value, which the UI does not have as a report yet
static void setReported(int i, uint16_t raw, bool rtNewer)
{
  owned.reported[i] = raw;
  owned.toReport.set(i, true);
  owned.rtNewer.set(i, rtNewer);
  owned.seqValid.set(i, false);
  owned.clearPending.set(i, false);
}

static void scan()
{
  for (int i = 0; i < OWNED_COUNT; i++) {
    scheduler_suspend();
    const uint16_t raw = readOwned(g_model, i);
    if (raw != owned.reported[i]) setReported(i, raw, true);
    scheduler_resume();
  }
}

// The model from the flash is active: a switch that keeps its state gets the
// one of the UI, as at the load of the file
static void startSticky(uint8_t idx, bool on)
{
  const LogicalSwitchData& ls = g_model.logicalSw[idx];
  if (rtFlashLoaded & 1 << TARGET_MODEL && ls.func == LS_FUNC_STICKY &&
      ls.lsPersist)
    setStickySwitch(idx, on);
}

bool rtifOwnedWrite(const Msg& m)
{
  if (rtifCmdsPending()) return false;
  OwnedList list;
  memcpy(&list, m.p, sizeof(list));
  if (list.modelId != rtifActiveModelId || isNoModel()) return true;

  const auto entry = [&](uint8_t i) {
    OwnedValue v;
    memcpy(&v, m.p + sizeof(list) + i * sizeof(v), sizeof(v));
    return v;
  };
  bool failsafe = false;
  for (uint8_t i = 0; i < list.n; i++) {
    const OwnedValue v = entry(i);
    if (!ownedValueOk(v.field, v.idx, v.value)) {
      rtMsgsDropped = rtMsgsDropped + 1;
      return true;
    }
    failsafe |= v.field == OWNED_FAILSAFE;
  }

  scheduler_suspend();
  for (uint8_t i = 0; i < list.n; i++) {
    const OwnedValue v = entry(i);
    const int index = ownedIndex(v);
    if (v.field == OWNED_LS_STATE && v.value != readOwned(g_model, index))
      startSticky(v.idx, v.value);
    writeOwned(g_model, index, v.value);
    setReported(index, v.value, false);
  }
  scheduler_resume();
  if (failsafe)
    for (uint8_t i = 0; i < NUM_MODULES; i++) SEND_FAILSAFE_NOW(i);
  return true;
}

// ---- Transmission

static void sendChanges(Link& link)
{
  if (!link.up() || !link.buildMatch() || !link.room() || isNoModel()) return;
  uint8_t p[sizeof(OwnedList) + MAX_EVENT_VALUES * sizeof(OwnedValue)];
  OwnedList list = {0, 0};
  scheduler_suspend();
  list.modelId = rtifActiveModelId;
  for (int i = 0; i < OWNED_COUNT && list.n < MAX_EVENT_VALUES; i++) {
    if (!owned.toReport.get(i)) continue;
    const OwnedValue v = toOwnedValue(i, owned.reported[i]);
    memcpy(p + sizeof(list) + list.n++ * sizeof(v), &v, sizeof(v));
    owned.toReport.set(i, false);
  }
  scheduler_resume();
  if (!list.n) return;
  memcpy(p, &list, sizeof(list));
  link.send(MSG_EV_OWNED, p, sizeof(list) + list.n * sizeof(OwnedValue));
}

void rtifOwnedDump()
{
  static RateLimit limit = {2};
  if (dump.active || limit.exceeded()) return;
  dump = {true, false, 0, rtifActiveModelId};
}

static void sendDump(Link& link)
{
  if (!dump.active || dump.queued || !link.replyRoom()) return;
  uint8_t p[sizeof(OwnedDump) + MAX_DUMP_VALUES * sizeof(OwnedValue)];
  OwnedDump head = {dump.modelId, dump.part, 1, 0};
  scheduler_suspend();
  const bool sameModel = dump.modelId == rtifActiveModelId;
  if (!isNoModel()) {
    const int first = dump.part * MAX_DUMP_VALUES;
    head.n = min(OWNED_COUNT - first, MAX_DUMP_VALUES);
    head.last = first + head.n == OWNED_COUNT;
    for (uint8_t i = 0; i < head.n; i++) {
      OwnedValue v = toOwnedValue(first + i, owned.reported[first + i]);
      if (owned.rtNewer.get(first + i)) v.field |= OWNED_RT_NEWER;
      memcpy(p + sizeof(head) + i * sizeof(v), &v, sizeof(v));
    }
  }
  scheduler_resume();
  // The UI asks again for the new model
  if (!sameModel) {
    dump.active = false;
    return;
  }
  memcpy(p, &head, sizeof(head));
  if (!link.reply(MSG_OWNED_DUMP, p,
                  sizeof(head) + head.n * sizeof(OwnedValue)))
    return;
  dump.queued = true;
  dump.part++;
  if (head.last) dump.active = false;
}

void rtifOwnedPoll(Link& link)
{
  static uint32_t scanMs;
  const uint32_t now = time_get_ms();
  if (now - scanMs >= SCAN_PERIOD) {
    scanMs = now;
    scan();
  }
  sendDump(link);
  sendChanges(link);
}

// ---- End of rtNewer

void rtifOwnedSent(const Msg& m, uint8_t seq)
{
  size_t pos;
  if (m.type == MSG_OWNED_DUMP) {
    dump.queued = false;
    pos = sizeof(OwnedDump);
  } else if (m.type == MSG_EV_OWNED) {
    pos = sizeof(OwnedList);
  } else {
    return;
  }
  uint32_t modelId;  // the first field of both
  memcpy(&modelId, m.p, sizeof(modelId));
  scheduler_suspend();
  if (modelId == rtifActiveModelId) {
    for (; pos < m.len; pos += sizeof(OwnedValue)) {
      OwnedValue v;
      memcpy(&v, m.p + pos, sizeof(v));
      v.field &= ~OWNED_RT_NEWER;
      const int i = ownedIndex(v);
      owned.reportSeq[i] = seq;
      // Another report follows if the value has changed since then
      owned.seqValid.set(i, (uint16_t)v.value == owned.reported[i]);
    }
  }
  scheduler_resume();
}

void rtifOwnedAcked(uint8_t ack)
{
  const uint8_t count = ack - lastAck;
  if (!count) return;
  bool found = false;
  scheduler_suspend();
  for (int i = 0; i < OWNED_COUNT; i++) {
    const uint8_t n = owned.reportSeq[i] - lastAck;
    if (!owned.seqValid.get(i) || n == 0 || n > count) continue;
    owned.seqValid.set(i, false);
    found = true;
    if (readOwned(g_model, i) == owned.reported[i])
      owned.clearPending.set(i, true);
  }
  scheduler_resume();
  lastAck = ack;
  if (found) baselineState = BASELINE_NEXT;
}

void rtifOwnedHeartbeat(uint32_t uiLoopCounter)
{
  if (baselineState == BASELINE_NEXT) {
    baseline = uiLoopCounter;
    baselineState = BASELINE_SET;
  } else if (baselineState == BASELINE_SET &&
             (int32_t)(uiLoopCounter - baseline) >= 2) {
    // The counter of a restarted UI is smaller
    baselineState = BASELINE_NONE;
    scheduler_suspend();
    for (size_t i = 0; i < DIM(owned.rtNewer.words); i++)
      owned.rtNewer.words[i] &= ~owned.clearPending.words[i];
    memset(&owned.clearPending, 0, sizeof(owned.clearPending));
    scheduler_resume();
  }
}
