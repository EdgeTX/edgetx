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

// Changes that the RT makes in the images. A list of the changed parts stays
// until the UI has pushed an image of this kind, and each change sends the
// complete list.

#include <string.h>

#include "edgetx.h"
#include "os/task.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rt/rtif_rt_link.h"

using namespace rtif;

#define PATCH_SIZE 192

struct Extent {
  uint8_t target;
  uint16_t offset;
  uint16_t len;
  uint32_t end() const { return offset + len; }
};

// Written by any task, with the scheduler suspended
static Extent extents[16];
static uint8_t extentCount;
volatile uint16_t rtifPatchSeq;

static const uint8_t* imageOf(uint8_t target)
{
  return target == RTIF_TARGET_MODEL ? (const uint8_t*)&g_model
                                     : (const uint8_t*)&g_eeGeneral;
}

static Extent completeImage(uint8_t target)
{
  return {target, 0,
          (uint16_t)(target == RTIF_TARGET_MODEL ? sizeof(g_model)
                                                 : sizeof(g_eeGeneral))};
}

// Every image with a change becomes one part
static void collapse(uint8_t target)
{
  bool changed[2] = {};
  changed[target] = true;
  for (const Extent& e : extents) changed[e.target] = true;
  extentCount = 0;
  for (target = 0; target < 2; target++)
    if (changed[target]) extents[extentCount++] = completeImage(target);
}

static void add(Extent e)
{
  rtifPatchSeq = rtifPatchSeq + 1;
  for (uint8_t i = 0; i < extentCount;) {
    const Extent& old = extents[i];
    if (old.target != e.target || old.offset > e.end() ||
        e.offset > old.end()) {
      i++;
      continue;
    }
    const uint32_t end = max(old.end(), e.end());
    e.offset = min(old.offset, e.offset);
    e.len = end - e.offset;
    extents[i] = extents[--extentCount];
  }
  if (extentCount == DIM(extents))
    collapse(e.target);
  else
    extents[extentCount++] = e;
}

void rtifPatch(RtifTarget target, const void* ptr, uint16_t size)
{
  const uint16_t offset = (const uint8_t*)ptr - imageOf(target);
  scheduler_suspend();
  add({(uint8_t)target, offset, size});
  scheduler_resume();
  rtConfigChanged(target, CONFIG_OTHER);
}

void rtifDeletePatches(uint8_t target)
{
  uint8_t n = 0;
  for (uint8_t i = 0; i < extentCount; i++)
    if (extents[i].target != target) extents[n++] = extents[i];
  extentCount = n;
}

// ---- Transmission, only for the link task

uint16_t rtifPatchSeqSent;  // of the last complete snapshot
static struct {
  bool active;
  Extent extents[DIM(::extents)];
  uint8_t count;
  uint16_t patchSeq;
  uint32_t modelId;
  // What comes next
  uint8_t extent;
  uint16_t pos;
} snapshot;

void rtifStartPatches(bool again)
{
  if (snapshot.active) return;
  scheduler_suspend();
  if (rtifPatchSeq != rtifPatchSeqSent || (again && extentCount)) {
    snapshot = {true, {}, extentCount, rtifPatchSeq, rtifActiveModelId, 0, 0};
    memcpy(snapshot.extents, extents, sizeof(extents));
  }
  scheduler_resume();
}

void rtifEndPatches() { snapshot.active = false; }

// False: no room
bool rtifSendPatches(Link& link)
{
  if (!snapshot.active) return true;
  // Without a part an empty frame carries the number
  const Extent e = snapshot.count ? snapshot.extents[snapshot.extent]
                                  : Extent{TARGET_MODEL, 0, 0};
  const uint8_t n = min<uint16_t>(PATCH_SIZE, e.len - snapshot.pos);
  const bool endOfExtent = snapshot.pos + n == e.len;
  const bool last = endOfExtent && snapshot.extent + 1 >= snapshot.count;
  uint8_t p[sizeof(EvConfigPatch) + PATCH_SIZE];
  const EvConfigPatch head = {e.target, snapshot.modelId,
                              last ? snapshot.patchSeq : rtifPatchSeqSent,
                              (uint16_t)(e.offset + snapshot.pos), n};
  memcpy(p, &head, sizeof(head));
  scheduler_suspend();
  memcpy(p + sizeof(head), imageOf(e.target) + head.offset, n);
  scheduler_resume();
  if (!link.send(MSG_EV_CONFIG_PATCH, p, sizeof(head) + n)) return false;

  snapshot.pos = endOfExtent ? 0 : snapshot.pos + n;
  snapshot.extent += endOfExtent;
  if (!last) return false;
  rtifPatchSeqSent = snapshot.patchSeq;
  snapshot.active = false;
  return true;
}
