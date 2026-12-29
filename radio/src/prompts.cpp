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

#include "prompts.h"

#include <string.h>

#include "edgetx.h"

static_assert(PROMPT_NO_SOUND == AU_NONE, "PROMPT_NO_SOUND must be AU_NONE");

#define MAX_PROMPTS 8  // the id keeps the slot in its 3 low bits

enum PromptSlotState : uint8_t {
  SLOT_FREE = 0,
  SLOT_QUEUED,
  SLOT_SHOWN,
  SLOT_DONE,  // finished; result readable until the slot is reused
};

struct PromptSlot {
  Prompt prompt;
  uint16_t seq;     // posting order (queue) or finishing order (reuse)
  uint8_t state;
  uint8_t gen;      // 1..31, part of the id
  uint8_t result;
  uint8_t doneDue;  // done function still to call
  uint8_t sounded;  // sound already played (not replayed after preemption)
  uint8_t textRev;  // bumped by promptSetMsg()
  char text[PROMPT_TEXT_LEN];
};

static PromptSlot slots[MAX_PROMPTS];

// promptPostFromTask() mailbox: written by any task, consumed by promptsRun().
enum MailboxState : uint8_t {
  MB_FREE = 0,
  MB_FILLING,  // a task is writing the fields
  MB_POSTED,   // fields valid, waiting for the UI task
  MB_SHOWN,    // posted as mbId, free again once that prompt is finished
};
static uint8_t mbState = MB_FREE;
static const char* mbTitle;
static const char* mbMsg;
static const char* mbInfo;
static prompt_id_t mbId = PROMPT_NONE;
static uint16_t nextSeq = 0;
static int8_t shownIdx = -1;
static bool errorLedOn = false;

static prompt_id_t makeId(uint8_t idx)
{
  return (prompt_id_t)((slots[idx].gen << 3) | idx);
}

static PromptSlot* slotFromId(prompt_id_t id)
{
  if (id == PROMPT_NONE) return nullptr;
  uint8_t idx = id & 0x07;
  PromptSlot* s = &slots[idx];
  if (s->state == SLOT_FREE || s->gen != (id >> 3)) return nullptr;
  return s;
}

// Signed difference, so that the sequence counter may wrap.
static bool seqBefore(uint16_t a, uint16_t b) { return (int16_t)(a - b) < 0; }

// Copy msg, cut to fit; nullptr stays an empty text.
static void copyText(char* dst, const char* msg)
{
  if (msg) {
    strncpy(dst, msg, PROMPT_TEXT_LEN - 1);
    dst[PROMPT_TEXT_LEN - 1] = '\0';
  } else {
    dst[0] = '\0';
  }
}

static bool samePrompt(const PromptSlot* s, const Prompt* p, const char* text)
{
  const Prompt* a = &s->prompt;
  return a->kind == p->kind && a->level == p->level && a->title == p->title &&
         (a->msg != nullptr) == (p->msg != nullptr) &&
         strcmp(s->text, text) == 0 && a->info == p->info &&
         a->choices == p->choices && a->done == p->done && a->ctx == p->ctx;
}

static int8_t allocSlot()
{
  int8_t oldestDone = -1;
  for (int8_t i = 0; i < MAX_PROMPTS; i++) {
    if (slots[i].state == SLOT_FREE) return i;
    if (slots[i].state == SLOT_DONE && !slots[i].doneDue &&
        (oldestDone < 0 || seqBefore(slots[i].seq, slots[oldestDone].seq)))
      oldestDone = i;
  }
  return oldestDone;
}

prompt_id_t promptPost(const Prompt* p)
{
  char text[PROMPT_TEXT_LEN];
  copyText(text, p->msg);

  for (uint8_t i = 0; i < MAX_PROMPTS; i++) {
    PromptSlot* s = &slots[i];
    if ((s->state == SLOT_QUEUED || s->state == SLOT_SHOWN) &&
        samePrompt(s, p, text))
      return makeId(i);
  }

  int8_t idx = allocSlot();
  if (idx < 0) {
    TRACE("prompts: table full, dropped '%s'", p->title ? p->title : "");
    return PROMPT_NONE;
  }

  PromptSlot* s = &slots[idx];
  s->prompt = *p;
  memcpy(s->text, text, sizeof(text));
  if (p->msg) s->prompt.msg = s->text;
  s->textRev = 0;
  s->seq = nextSeq++;
  s->state = SLOT_QUEUED;
  s->gen = (s->gen % 31) + 1;
  s->result = PROMPT_PENDING;
  s->doneDue = 0;
  s->sounded = 0;
  return makeId(idx);
}

uint8_t promptResult(prompt_id_t id)
{
  PromptSlot* s = slotFromId(id);
  if (!s) return PROMPT_CANCEL;
  return s->state == SLOT_DONE ? s->result : PROMPT_PENDING;
}

static void finish(PromptSlot* s, uint8_t result)
{
  if (s->state != SLOT_QUEUED && s->state != SLOT_SHOWN) return;
  if (s->state == SLOT_SHOWN) shownIdx = -1;
  s->state = SLOT_DONE;
  s->result = (result == PROMPT_PENDING) ? PROMPT_CANCEL : result;
  s->seq = nextSeq++;
  s->doneDue = (s->prompt.done != nullptr);
}

void promptSetMsg(prompt_id_t id, const char* msg)
{
  PromptSlot* s = slotFromId(id);
  if (!s || (s->state != SLOT_QUEUED && s->state != SLOT_SHOWN)) return;
  char text[PROMPT_TEXT_LEN];
  copyText(text, msg);
  if ((s->prompt.msg != nullptr) == (msg != nullptr) &&
      strcmp(s->text, text) == 0)
    return;
  memcpy(s->text, text, sizeof(text));
  s->prompt.msg = msg ? s->text : nullptr;
  s->textRev++;
}

uint8_t promptTextRevision(prompt_id_t id)
{
  PromptSlot* s = slotFromId(id);
  return s ? s->textRev : 0;
}

void promptClose(prompt_id_t id, uint8_t result)
{
  PromptSlot* s = slotFromId(id);
  if (s) finish(s, result);
}

void promptAnswer(prompt_id_t id, uint8_t result)
{
  PromptSlot* s = slotFromId(id);
  if (s && s->state == SLOT_SHOWN) finish(s, result);
}

static void callDoneFunctions()
{
  for (uint8_t i = 0; i < MAX_PROMPTS; i++) {
    PromptSlot* s = &slots[i];
    if (s->state != SLOT_DONE || !s->doneDue) continue;
    // Copy first: the done function may post, and reuse this slot.
    PromptDoneFn done = s->prompt.done;
    void* ctx = s->prompt.ctx;
    uint8_t result = s->result;
    s->doneDue = 0;
    done(result, ctx);
  }
}

static int8_t nextQueued()
{
  int8_t best = -1;
  for (int8_t i = 0; i < MAX_PROMPTS; i++) {
    PromptSlot* s = &slots[i];
    if (s->state != SLOT_QUEUED) continue;
    if (best < 0 || s->prompt.level > slots[best].prompt.level ||
        (s->prompt.level == slots[best].prompt.level &&
         seqBefore(s->seq, slots[best].seq)))
      best = i;
  }
  return best;
}

static void updateErrorLed()
{
  bool on = shownIdx >= 0 &&
            (slots[shownIdx].prompt.flags & PROMPT_FLAG_ERROR_LED);
  if (on == errorLedOn) return;
  errorLedOn = on;
  if (on) {
    LED_ERROR_BEGIN();
  } else {
    LED_ERROR_END();
  }
}

static void runMailbox()
{
  uint8_t st = __atomic_load_n(&mbState, __ATOMIC_ACQUIRE);
  if (st == MB_POSTED) {
    Prompt p = {};
    p.kind = PROMPT_MESSAGE;
    p.level = PROMPT_LEVEL_INFO;
    p.sound = PROMPT_NO_SOUND;
    p.title = mbTitle;
    p.msg = mbMsg;
    p.info = mbInfo;
    mbId = promptPost(&p);
    if (mbId != PROMPT_NONE)  // else the table is full: retry next tick
      __atomic_store_n(&mbState, MB_SHOWN, __ATOMIC_RELEASE);
  } else if (st == MB_SHOWN && promptResult(mbId) != PROMPT_PENDING) {
    __atomic_store_n(&mbState, MB_FREE, __ATOMIC_RELEASE);
  }
}

bool promptPostFromTask(const char* title, const char* msg, const char* info)
{
  uint8_t expected = MB_FREE;
  if (!__atomic_compare_exchange_n(&mbState, &expected, MB_FILLING, false,
                                   __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
    // Busy. The same message still waiting or shown counts as taken, so a
    // caller repeating it does not take that as a failure.
    return expected >= MB_POSTED && mbTitle == title && mbMsg == msg &&
           mbInfo == info;
  }
  mbTitle = title;
  mbMsg = msg;
  mbInfo = info;
  __atomic_store_n(&mbState, MB_POSTED, __ATOMIC_RELEASE);
  return true;
}

prompt_id_t promptAlert(const char* title, const char* msg, const char* info,
                        uint8_t sound)
{
  TRACE("ALERT %s: %s", title ? title : "", msg ? msg : "");
  Prompt p = {};
  p.kind = PROMPT_ALERT;
  p.level = PROMPT_LEVEL_WARNING;
  p.sound = sound;
  p.flags = PROMPT_FLAG_ERROR_LED;
  p.title = title;
  p.msg = msg;
  p.info = info;
  return promptPost(&p);
}

void promptsRun()
{
  runMailbox();
  callDoneFunctions();

  int8_t next = nextQueued();
  if (next >= 0) {
    if (shownIdx >= 0 &&
        slots[next].prompt.level > slots[shownIdx].prompt.level) {
      // A more urgent prompt takes the screen; this one waits (it keeps its
      // posting order, so it comes back first among its level).
      slots[shownIdx].state = SLOT_QUEUED;
      shownIdx = -1;
    }
    if (shownIdx < 0) {
      PromptSlot* s = &slots[next];
      s->state = SLOT_SHOWN;
      shownIdx = next;
      if (!s->sounded) {
        s->sounded = 1;
        if (s->prompt.sound != PROMPT_NO_SOUND) audioEvent(s->prompt.sound);
        resetBacklightTimeout();
      }
    }
  }

  updateErrorLed();
}

bool promptsIdle()
{
  for (uint8_t i = 0; i < MAX_PROMPTS; i++) {
    if (slots[i].state == SLOT_QUEUED || slots[i].state == SLOT_SHOWN)
      return false;
  }
  return true;
}

const Prompt* promptShown(prompt_id_t* id)
{
  if (shownIdx < 0) {
    if (id) *id = PROMPT_NONE;
    return nullptr;
  }
  if (id) *id = makeId(shownIdx);
  return &slots[shownIdx].prompt;
}

#if defined(SIMU)
void promptsReset()
{
  for (uint8_t i = 0; i < MAX_PROMPTS; i++) {
    slots[i].state = SLOT_FREE;
    slots[i].doneDue = 0;
  }
  shownIdx = -1;
  mbState = MB_FREE;
  mbId = PROMPT_NONE;
  updateErrorLed();
}
#endif
