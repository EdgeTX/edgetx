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

#include <stdint.h>

// Prompts: every message the radio puts in front of the pilot and waits on
// (alerts, confirmations, choices, the startup warnings, the shutdown
// confirmation) goes through this one queue, whatever the GUI.
//
// - One prompt is shown at a time. The others wait, most urgent level first,
//   then in posting order. A more urgent prompt takes the screen from a less
//   urgent one, which is shown again afterwards.
// - A prompt identical to one already waiting or shown is not posted twice.
// - Nothing blocks: the owner keeps the id and polls promptResult() from its
//   own per-tick code, or passes a done function that promptsRun() calls on
//   the UI task, never from inside a GUI event handler.
// - No dynamic memory: prompts are copied into a fixed table. The message text
//   is copied too (cut to PROMPT_TEXT_LEN - 1 characters), so it may be built
//   in a local buffer. The other strings (title, info, choices) are not copied:
//   they must be string constants.
//
// UI task only, except promptPostFromTask().
//
// The GUI is a view: it draws promptShown() and reports the pilot's answer
// with promptAnswer(). Each GUI family has one presenter for all kinds.

enum PromptKind : uint8_t {
  PROMPT_ALERT = 0,       // full-screen warning; any key acknowledges (PROMPT_OK)
  PROMPT_MESSAGE,         // message box; OK / EXIT closes it (PROMPT_OK)
  PROMPT_CONFIRM,         // OK (PROMPT_OK) or cancel (PROMPT_CANCEL)
  PROMPT_CHOICE,          // one of choices[] must be picked (no cancel):
                          //   PROMPT_CHOICE_FIRST + index
  PROMPT_SWITCH_WARNING,  // alert listing the switches/pots not in position
  PROMPT_CHECKLIST,       // the model notes; PROMPT_OK once read
};

enum PromptLevel : uint8_t {
  PROMPT_LEVEL_INFO = 0,
  PROMPT_LEVEL_WARNING,
  PROMPT_LEVEL_CRITICAL,  // e.g. the shutdown confirmation
};

enum PromptResult : uint8_t {
  PROMPT_PENDING = 0,     // waiting or shown
  PROMPT_OK,              // acknowledged / confirmed
  PROMPT_CANCEL,          // declined; also returned for an unknown id
  PROMPT_RESOLVED,        // closed by its owner: the condition went away
  PROMPT_CHOICE_FIRST,    // PROMPT_CHOICE: + index of the choice
};

// Prompt.flags
#define PROMPT_FLAG_ERROR_LED  0x01  // error LED on while shown

// Prompt.sound: an audio event played when first shown, or this for none
// (same value as AU_NONE).
#define PROMPT_NO_SOUND        0xFF

// Size of the message copy, terminating zero included.
#define PROMPT_TEXT_LEN        48

typedef uint8_t prompt_id_t;
#define PROMPT_NONE            0

typedef void (*PromptDoneFn)(uint8_t result, void* ctx);

struct Prompt {
  uint8_t kind;           // PromptKind
  uint8_t level;          // PromptLevel
  uint8_t sound;          // audio event, or PROMPT_NO_SOUND
  uint8_t flags;          // PROMPT_FLAG_*
  const char* title;      // constant
  const char* msg;        // copied; promptShown() returns the copy
  const char* info;       // constant, e.g. "Press any key to skip"
  const char* const* choices;  // PROMPT_CHOICE, constants
  uint8_t choicesCount;
  PromptDoneFn done;      // optional, called by promptsRun() once finished
  void* ctx;              // passed to done
};

// Queue a prompt (the struct is copied). Returns its id, or PROMPT_NONE if the
// table is full. Posting a prompt identical to one waiting or shown returns
// that prompt's id.
prompt_id_t promptPost(const Prompt* p);

// PROMPT_PENDING until the prompt is finished, then its result. Valid until
// the slot is reused by a later prompt; owners polling every tick are safe.
uint8_t promptResult(prompt_id_t id);

// Finish a prompt with the given result (usually PROMPT_RESOLVED: the owner's
// condition went away). No effect if it is already finished.
void promptClose(prompt_id_t id, uint8_t result);

// Replace the message of a waiting or shown prompt, e.g. a live value. The
// text revision changes only if the text does.
void promptSetMsg(prompt_id_t id, const char* msg);

// Once per UI tick, before the views: calls the done functions of finished
// prompts and selects the prompt to show.
void promptsRun();

// True when no prompt is waiting or shown.
bool promptsIdle();

// View contract -------------------------------------------------------------

// The prompt to show, or nullptr. The id changes when another prompt takes the
// screen; the view then replaces what it shows.
const Prompt* promptShown(prompt_id_t* id);

// Changes each time promptSetMsg() changes the text of that prompt: the view
// redraws the message when it differs from the one it drew.
uint8_t promptTextRevision(prompt_id_t id);

// The pilot answered the shown prompt.
void promptAnswer(prompt_id_t id, uint8_t result);

// Helpers -------------------------------------------------------------------

// A PROMPT_ALERT at warning level with the error LED on. info may be nullptr
// (the view shows its default action, e.g. "Press any key").
prompt_id_t promptAlert(const char* title, const char* msg, const char* info,
                        uint8_t sound);

// From another task: hand a PROMPT_MESSAGE to the UI task, which posts it on
// its next tick. One message at a time: returns false while another one is
// waiting or shown, true if this one was taken or is the one being shown.
// The strings are not copied before the UI task posts the prompt, so they
// must be string constants.
bool promptPostFromTask(const char* title, const char* msg, const char* info);

#if defined(SIMU)
// Tests: drop every prompt without calling done.
void promptsReset();
#endif
