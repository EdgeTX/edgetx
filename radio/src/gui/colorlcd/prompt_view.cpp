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

#include "prompt_view.h"

#include <list>

#include "dialog.h"
#include "edgetx.h"
#include "fullscreen_dialog.h"
#include "warning_checks.h"

// The dialog showing the prompt s_id, or nullptr. Cleared before the view
// closes it itself, so that its close handler then reports nothing.
static Window* s_dialog = nullptr;
static FullScreenDialog* s_fullScreen = nullptr;  // s_dialog, if full screen
static prompt_id_t s_id = PROMPT_NONE;
static uint8_t s_textRev = 0;

static void closeDialog()
{
  Window* dlg = s_dialog;
  s_dialog = nullptr;
  s_fullScreen = nullptr;
  s_id = PROMPT_NONE;
  if (dlg) dlg->closeWindow();
}

// Closed by the user (button, key, click), or by a window clean-up: the
// prompt ends with that result. promptAnswer() ignores a prompt that is no
// longer shown, e.g. one already confirmed.
static void onDialogClosing(Window* dlg, prompt_id_t id, uint8_t result)
{
  if (dlg != s_dialog) return;
  s_dialog = nullptr;
  s_fullScreen = nullptr;
  s_id = PROMPT_NONE;
  promptAnswer(id, result);
}

static void openDialog(const Prompt* p, prompt_id_t id)
{
  const char* title = p->title ? p->title : "";
  const char* msg = p->msg ? p->msg : "";

  Window* dlg;
  uint8_t closeResult = PROMPT_OK;
  switch (p->kind) {
    case PROMPT_MESSAGE:
      dlg = new MessageDialog(title, msg, p->info);
      break;

    case PROMPT_CONFIRM:
      s_fullScreen = new FullScreenDialog(
          WARNING_TYPE_CONFIRM, title, msg, "",
          [id]() { promptAnswer(id, PROMPT_OK); });
      dlg = s_fullScreen;
      closeResult = PROMPT_CANCEL;
      break;

    default:  // PROMPT_ALERT
      s_fullScreen = new FullScreenDialog(WARNING_TYPE_ALERT, title, msg,
                                          p->info ? p->info : STR_OK);
      dlg = s_fullScreen;
      break;
  }

  s_dialog = dlg;
  s_id = id;
  s_textRev = promptTextRevision(id);
  dlg->onClosing(
      [dlg, id, closeResult]() { onDialogClosing(dlg, id, closeResult); });
}

// uiConfirm(): a PROMPT_CONFIRM whose done function calls the C++ callbacks.
struct UiConfirm {
  prompt_id_t id;
  std::function<void()> onConfirm;
  std::function<void()> onCancel;
  std::function<bool()> autoResolve;
};

static std::list<UiConfirm*> s_confirms;

static void uiConfirmDone(uint8_t result, void* ctx)
{
  auto c = static_cast<UiConfirm*>(ctx);
  s_confirms.remove(c);
  if (result == PROMPT_OK) {
    if (c->onConfirm) c->onConfirm();
  } else if (c->onCancel) {
    c->onCancel();
  }
  delete c;
}

void uiConfirm(const char* title, const char* msg,
               std::function<void()> onConfirm, std::function<void()> onCancel,
               std::function<bool()> autoResolve)
{
  auto c = new UiConfirm{PROMPT_NONE, std::move(onConfirm), std::move(onCancel),
                         std::move(autoResolve)};
  Prompt p = {};
  p.kind = PROMPT_CONFIRM;
  p.level = PROMPT_LEVEL_WARNING;
  p.sound = PROMPT_NO_SOUND;
  p.title = title;
  p.msg = msg;
  p.done = uiConfirmDone;
  p.ctx = c;
  c->id = promptPost(&p);
  if (c->id == PROMPT_NONE) {
    // table full: treat as cancelled
    uiConfirmDone(PROMPT_CANCEL, c);
    return;
  }
  s_confirms.push_back(c);
}

static void pollAutoResolve()
{
  for (auto c : s_confirms) {
    if (c->autoResolve && promptResult(c->id) == PROMPT_PENDING &&
        c->autoResolve())
      promptClose(c->id, PROMPT_OK);
  }
}

void promptViewSync()
{
  pollAutoResolve();

  prompt_id_t id = PROMPT_NONE;
  const Prompt* p = nullptr;
  // The startup warnings have their own dialogs for now: prompts wait.
  if (warningChecksIdle()) p = promptShown(&id);

  if (id != s_id || (p && !s_dialog)) {
    closeDialog();
    if (p) openDialog(p, id);
    return;
  }

  if (p && s_fullScreen) {
    uint8_t rev = promptTextRevision(id);
    if (rev != s_textRev) {
      s_textRev = rev;
      s_fullScreen->setMessage(p->msg ? p->msg : "");
    }
  }
}
