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

#include "rt_update.h"

#include <string.h>

#include <algorithm>

#include "button.h"
#include "dialog.h"
#include "myeeprom.h"
#include "os/time.h"
#include "rt_bundle.h"
#include "rt_original.h"
#include "rt_serial_port.h"
#include "rtif/ui/rtif_ui_parts.h"
#include "sdcard.h"
#include "targets/simu/simulib.h"
#include "tasks/mixer_task.h"
#include "translations/translations.h"

using rtif::uiLink;
using rtif::UiLink;

static constexpr int MIN_BATTERY = 30;  // percent
static constexpr uint32_t CONNECT_MS = 15000;
static constexpr uint32_t UNLINKED_MS = 3000;
// Longer than the port needs to call a dead MCU silent
static constexpr uint32_t WAIT_MS = 16000;
static constexpr uint32_t APP_CHECK_MS = 1000;
static constexpr char ORIGINAL_APP[] = "com.Flyshark.RadioMasterAX";

static enum : uint8_t {
  IDLE,
  ASKING,    // a dialog waits for the user
  STOPPING,  // the user stops the original app
  WAITING,   // for the state of the RT
  FLASHING,
  CONNECTING,  // to the new program
} step;
static bool hasOffered;  // since the start of the app
static bool mayBeDead;   // silent at the start, or an installation has failed
static unsigned noAnswers;
static uint32_t connectMs;
static bool isOldLink;  // still up, but it was to the program before
static uint32_t oldSession;
static int shownPercent;

static uint32_t appCheckMs;
static ConfirmDialog* stopDialog;
static void (*afterStop)();

static uint32_t waitMs;
static uint32_t unlinkedMs;
static bool isUnlinkedLong;
static void (*afterWait)();

static RtOriginal original;  // to be installed, without data: the RT firmware
static bool wasOriginal;     // it ran before the installation
static uint8_t reads[2][RtIap::AREA];  // the program before the installation
static unsigned readCount;
static std::string copyPath;  // empty: the installation has replaced our RT

// ---- Dialogs

// Back does not close it: the installation goes on
class UpdateProgress : public ProgressDialog
{
 public:
  explicit UpdateProgress(const char* title) : ProgressDialog(title, [] {}) {}

 protected:
  void onCancel() override {}
};
static UpdateProgress* progress;

static void stop()
{
  rtPortFlashEnd();
  step = IDLE;
}

static void ask(const std::string& text, std::function<void()> yes,
                std::function<void()> no = stop)
{
  step = ASKING;
  new ConfirmDialog(STR_RT_UPDATE, text.c_str(), std::move(yes), std::move(no));
}

static void tell(const std::string& text)
{
  step = IDLE;
  new MessageDialog(STR_RT_UPDATE, text.c_str());
}

static void showProgress(const char* title)
{
  progress = new UpdateProgress(title);
  shownPercent = 0;
}

static void setProgress(int percent)
{
  // It draws the whole screen
  if (percent != shownPercent) progress->updateProgress(percent);
  shownPercent = percent;
}

// By a warning of EdgeTX, for example about the throttle. A window must not be
// closed below another one: Layer::pop() then removes the wrong layer.
static bool isCovered(const Window* window)
{
  return Window::topWindow() != window;
}

static void closeProgress()
{
  progress->closeDialog();
  progress = nullptr;
}

// ---- Before the installation

static void add(std::string& text, const char* line)
{
  if (!text.empty()) text += "\n\n";
  text += line;
}

enum class Rt : uint8_t {
  ABSENT,    // nothing is heard for long, or it is not an RT
  UNKNOWN,   // heard, or the MCU still starts, but its state is not known
  UNLINKED,  // tells its state. Another version, or its link is not up yet
  OTHER_BUILD,
  SAME_BUILD,
};

static Rt findRt(rtif::StateMin& state)
{
  const RtPortStatus port = rtPortStatus();
  if (port.isSilent ||
      (port.mode != RtPortMode::LISTENING && port.mode != RtPortMode::LINK))
    return Rt::ABSENT;
  // In this order: the end of the link also ends the state
  if (!uiLink.stateMin(state)) return Rt::UNKNOWN;
  switch (uiLink.peer()) {
    case UiLink::PEER_UP:
      return Rt::SAME_BUILD;
    case UiLink::PEER_OTHER_BUILD:
      return Rt::OTHER_BUILD;
    default:
      return Rt::UNLINKED;
  }
}

static bool isKnown(Rt rt)
{
  return rt == Rt::UNLINKED ? isUnlinkedLong : rt != Rt::UNKNOWN;
}

// What is missing, empty: nothing
static std::string missingConditions(Rt rt, const rtif::StateMin& state)
{
  std::string text;
  int percent = -1;
  if (!rtUpdateHasCharger(percent) || percent < MIN_BATTERY)
    add(text, STR_RT_UPDATE_POWER);
  if (rt != Rt::ABSENT && !state.telemQuiet) add(text, STR_RT_UPDATE_RECEIVER);
  // An RT of the same build goes on with its model, with RF on. That of another
  // build starts without a model.
  if (rt == Rt::SAME_BUILD) {
    bool hasModule = !rtifUiMirrorOpen();
    for (const auto& module : g_model.moduleData)
      hasModule |= module.type != MODULE_TYPE_NONE;
    if (hasModule) add(text, STR_RT_UPDATE_MODULE);
  }
  return text;
}

// Goes on with then() when the user has stopped it
static void askStopApp(void (*then)())
{
  step = STOPPING;
  afterStop = then;
  appCheckMs = time_get_ms();
  stopDialog = new ConfirmDialog(
      STR_RT_UPDATE, STR_RT_UPDATE_STOP_APP,
      [] {
        rtUpdateOpenAppSettings(ORIGINAL_APP);
        askStopApp(afterStop);
      },
      stop);
}

// Goes on with then() when it is known what the RT does
static void waitForRt(void (*then)())
{
  step = WAITING;
  afterWait = then;
  waitMs = unlinkedMs = time_get_ms();
  showProgress(STR_RT_UPDATE_WAIT);
}

static bool hasConditions(void (*again)())
{
  if (rtUpdateIsAppActive(ORIGINAL_APP)) {
    askStopApp(again);
    return false;
  }
  rtif::StateMin state;
  const Rt rt = findRt(state);
  const bool known = isKnown(rt);
  isUnlinkedLong = false;
  if (!known) {
    waitForRt(again);
    return false;
  }
  std::string text = missingConditions(rt, state);
  if (text.empty()) return true;
  add(text, STR_RT_UPDATE_AGAIN);
  ask(text, again);
  return false;
}

// The user knows the warning
static void install()
{
  if (!hasConditions(install)) return;
  // Later the port is no longer in this mode
  if (rtPortStatus().mode == RtPortMode::ORIGINAL) wasOriginal = true;
  readCount = 0;
  step = FLASHING;
  showProgress(STR_RT_UPDATE_RUNNING);
  rtPortFlashEnter(rtBundleParkingPage);
}

// Longer than the screen. It opens at its start, not at the buttons, which have
// the focus.
class WarningDialog : public ConfirmDialog
{
 public:
  explicit WarningDialog(const std::string& text) :
      ConfirmDialog(STR_RT_UPDATE, text.c_str(), install, stop)
  {
    lv_obj_update_layout(form->getLvObj());
    lv_obj_scroll_to_y(form->getLvObj(), 0, LV_ANIM_OFF);
  }
};

static void warn()
{
  if (!hasConditions(warn)) return;
  step = ASKING;
  std::string text = STR_RT_UPDATE_WARNING;
  rtif::StateMin state;
  const bool hasRt = uiLink.stateMin(state);
  mayBeDead = !hasRt && rtPortStatus().mode != RtPortMode::ORIGINAL;
  if (!original.data.empty()) {
    add(text, STR_RT_UPDATE_RESTORE);
    text += "\n" + simuFatfsGetRealPath(original.path);
    if (rtOriginalIsUnverified(original.path))
      add(text, STR_RT_UPDATE_UNVERIFIED);
  } else if (!hasRt) {
    add(text, STR_RT_UPDATE_KEEP_COPY);
    text += "\n" + simuFatfsGetRealPath(FIRMWARES_PATH);
  }
  add(text, STR_RT_UPDATE_CONFIRM);
  new WarningDialog(text);
}

static bool tellProblem(const RtPortStatus& port)
{
  if (!port.error) return false;
  tell(std::string(STR_RT_UPDATE_PORT) + "\n" + strerror(port.error));
  return true;
}

static bool canStart()
{
  if (step != IDLE) return false;
  const RtPortStatus port = rtPortStatus();
  if (port.mode == RtPortMode::CLOSED) {
    // Without the port nobody knows yet which program runs: offer() comes later
    askStopApp([] { step = IDLE; });
    return false;
  }
  hasOffered = true;
  return !tellProblem(port);
}

static void start(const RtOriginal& program)
{
  original = program;
  noAnswers = 0;
  wasOriginal = false;
  copyPath.clear();
  warn();
}

class ProgramDialog : public BaseDialog
{
 public:
  ProgramDialog(const std::vector<RtOriginal>& originals, bool alsoOurs) :
      BaseDialog(STR_RT_UPDATE, false)
  {
    if (alsoOurs) add(STR_RT_UPDATE_INSTALL, [] { start({}); });
    for (const RtOriginal& copy : originals)
      add(std::string(STR_RT_UPDATE_TO_ORIGINAL) + ": " +
              copy.path.substr(copy.path.rfind('/') + 1),
          [copy] { start(copy); });
    add(STR_CANCEL, stop);
  }

 protected:
  void add(const std::string& text, std::function<void()> action)
  {
    new TextButton(form, {0, 0, LV_PCT(100), 0}, text, [=]() {
      closeWindow();
      action();
      return 0;
    });
  }

  void onCancel() override
  {
    closeWindow();
    stop();
  }
};

static void choose(const std::vector<RtOriginal>& originals, bool alsoOurs)
{
  step = ASKING;
  new ProgramDialog(originals, alsoOurs);
}

void rtUpdateStart()
{
  if (canStart()) start({});
}

bool rtUpdateHasOriginal()
{
  return rtPortStatus().mode != RtPortMode::ORIGINAL &&
         !rtOriginalFind().empty();
}

void rtUpdateRestore()
{
  if (!canStart()) return;
  const std::vector<RtOriginal> originals = rtOriginals();
  if (originals.size() == 1)
    start(originals[0]);
  else if (!originals.empty())
    choose(originals, false);
}

static void offer()
{
  const RtPortStatus port = rtPortStatus();
  if (tellProblem(port))
    hasOffered = true;
  else if (port.mode == RtPortMode::ORIGINAL || port.isSilent ||
           uiLink.peer() == UiLink::PEER_OTHER_BUILD) {
    hasOffered = true;
    ask(port.mode == RtPortMode::ORIGINAL ? STR_RT_UPDATE_ORIGINAL
        : port.isSilent                   ? STR_RT_UPDATE_SILENT
                                          : STR_RT_UPDATE_OFFER,
        [] {
          step = IDLE;
          if (!canStart()) return;
          // Perhaps the way back was interrupted
          std::vector<RtOriginal> originals;
          if (rtPortStatus().isSilent) originals = rtOriginals();
          if (originals.empty())
            start({});
          else
            choose(originals, true);
        });
  }
}

// ---- Installation

static void write()
{
  if (original.data.empty())
    rtPortFlashWrite(rtBundleImage, rtBundleImageEnd - rtBundleImage, false);
  else
    rtPortFlashWrite(original.data.data(), original.data.size(), true);
}

static void failCopy(const char* reason)
{
  closeProgress();
  stop();
  std::string text = STR_RT_UPDATE_COPY_FAILED;
  if (reason) add(text, reason);
  tell(text);
}

static void writeWithoutCopy()
{
  step = FLASHING;
  showProgress(STR_RT_UPDATE_RUNNING);
  write();
}

// In the bootloader. A program that is not ours is written over only after it
// has been copied.
static void ready(const uint8_t* page0)
{
  if (!memcmp(page0, rtBundleParkingPage, RtIap::PAGE)) {
    // The installation before was not complete
    copyPath = rtOriginalFind();
    write();
  } else if (rtBundleIsOurs(page0)) {
    write();
  } else if (!RtIap::isProgram(page0)) {
    if (wasOriginal && copyPath.empty()) {
      // It has run, so it is not damaged, but unknown
      failCopy(nullptr);
      return;
    }
    copyPath = rtOriginalFind();
    closeProgress();
    ask(STR_RT_UPDATE_NO_COPY, writeWithoutCopy);
  } else if (readCount < 2) {
    if (!readCount) {
      closeProgress();
      showProgress(STR_RT_UPDATE_COPYING);
    }
    if (rtPortFlashRead(reads[readCount])) readCount++;
  } else if (memcmp(reads[0], reads[1], RtIap::AREA)) {
    failCopy(STR_RT_UPDATE_COPY_READ);
  } else if (std::any_of(reads[0] + RtIap::AREA - RtIap::PAGE,
                         reads[0] + RtIap::AREA,
                         [](uint8_t x) { return x != 0xFF; })) {
    failCopy(STR_RT_UPDATE_COPY_LENGTH);
  } else {
    copyPath = rtOriginalStore(reads[0], wasOriginal);
    if (copyPath.empty()) {
      failCopy(STR_RT_UPDATE_COPY_STORE);
      return;
    }
    closeProgress();
    showProgress(STR_RT_UPDATE_RUNNING);
    write();
  }
}

static std::string doneText(std::string text)
{
  if (copyPath.empty()) return text;
  add(text, STR_RT_UPDATE_COPY_AT);
  text += "\n" + simuFatfsGetRealPath(copyPath);
  add(text, STR_RT_UPDATE_COPY_SAVE);
  if (rtOriginalIsUnverified(copyPath)) add(text, STR_RT_UPDATE_UNVERIFIED);
  return text;
}

static void connect()
{
  if (original.data.empty()) {
    isOldLink = uiLink.peer() != UiLink::PEER_NONE;
    oldSession = uiLink.session();
    rtPortFlashEnd();
    rtifUiSyncSettle();
    rtifUiDemandChecks();  // the user may have changed the model since then
  }  // else the port only listens: the link must not talk to that program
  connectMs = time_get_ms();
  step = CONNECTING;
  showProgress(STR_RT_UPDATE_WAIT);
}

static void askStickDown()
{
  ask(STR_RT_UPDATE_STICK_DOWN, connect, askStickDown);
}

static void showResult(RtIap::State flash)
{
  closeProgress();
  switch (flash) {
    case RtIap::NO_ANSWER: {
      std::string text = STR_RT_UPDATE_STICK_UP;
      if (++noAnswers >= 2 && mayBeDead) add(text, STR_RT_UPDATE_ONLY_PC);
      add(text, STR_RT_UPDATE_AGAIN);
      ask(text, [] {
        // The program from before still runs: its state counts again
        if (!mayBeDead) rtPortFlashEnd();
        install();
      });
      break;
    }
    case RtIap::WRITTEN:
      askStickDown();
      break;
    case RtIap::PARKED:
    case RtIap::FAILED:
      mayBeDead = true;
      ask(STR_RT_UPDATE_FAILED, install);
      break;
    default:
      break;
  }
}

static void pollFlash()
{
  // The port keeps the bootloader waiting
  if (isCovered(progress)) return;
  const RtPortStatus port = rtPortStatus();
  switch (port.flash) {
    case RtIap::IDLE:
    case RtIap::ENTERING:
      return;
    case RtIap::READING:
      setProgress(((readCount - 1) * 100 + port.percent) / 2);
      return;
    case RtIap::WRITING:
      setProgress(port.percent);
      return;
    case RtIap::READY: {
      uint8_t page[RtIap::PAGE];
      if (!rtPortFlashPage0(page)) return;  // no longer READY
      noAnswers = 0;
      ready(page);
      return;
    }
    default:
      break;
  }
  showResult(port.flash);
}

static void failStart()
{
  mayBeDead = true;
  ask(STR_RT_UPDATE_NO_START, install);
}

static void pollOriginal()
{
  if (isCovered(progress)) return;
  const uint32_t ms = time_get_ms() - connectMs;
  if (rtPortStatus().mode == RtPortMode::ORIGINAL) {
    closeProgress();
    stop();
    tell(STR_RT_UPDATE_RESTORED);
  } else if (ms < CONNECT_MS) {
    setProgress(ms * 100 / CONNECT_MS);
  } else {
    closeProgress();
    failStart();
  }
}

static void pollConnection()
{
  if (isOldLink) {
    isOldLink = uiLink.session() == oldSession;
    // What the old program has confirmed does not count
    rtifUiSyncSettle();
  }
  if (isCovered(progress)) return;
  const bool isUp = !isOldLink && uiLink.peer() == UiLink::PEER_UP;
  const uint32_t ms = time_get_ms() - connectMs;
  if (isUp && rtifUiSyncSettled()) {
    closeProgress();
    tell(doneText(STR_RT_UPDATE_DONE));
  } else if (ms < CONNECT_MS) {
    setProgress(ms * 100 / CONNECT_MS);
  } else {
    closeProgress();
    if (isUp)
      tell(doneText(STR_RT_UPDATE_NOT_SET));
    else
      failStart();
  }
}

// The original app starts with the radio, too: only one of them may do it
static void setStartWithRadio(bool on)
{
  static enum : uint8_t { UNKNOWN, OFF, ON } state;
  const auto wanted = on ? ON : OFF;
  if (wanted != state) rtUpdateStartWithRadio(on);
  state = wanted;
}

// The original app would take bytes from the link: the port stays closed until
// it is stopped
static void openPort()
{
  static bool hasAsked;
  static bool isChecked;
  if (isChecked && time_get_ms() - appCheckMs < APP_CHECK_MS) return;
  isChecked = true;
  appCheckMs = time_get_ms();
  if (!rtUpdateIsAppActive(ORIGINAL_APP)) {
    rtPortStart();
    return;
  }
  setStartWithRadio(false);
  if (!hasAsked && mixerTaskStarted()) {
    hasAsked = true;
    askStopApp([] { step = IDLE; });
  }
}

static void pollStop()
{
  if (time_get_ms() - appCheckMs < APP_CHECK_MS) return;
  appCheckMs = time_get_ms();
  if (rtUpdateIsAppActive(ORIGINAL_APP) || isCovered(stopDialog)) return;
  stopDialog->closeWindow();
  afterStop();
}

static void pollWait()
{
  const uint32_t nowMs = time_get_ms();
  rtif::StateMin state;
  const Rt rt = findRt(state);
  if (rt != Rt::UNLINKED) unlinkedMs = nowMs;
  isUnlinkedLong = nowMs - unlinkedMs >= UNLINKED_MS;
  if (isCovered(progress)) return;
  const bool known = isKnown(rt);
  if (!known && nowMs - waitMs < WAIT_MS) {
    setProgress((nowMs - waitMs) * 100 / WAIT_MS);
    return;
  }
  closeProgress();
  if (known) {
    afterWait();
    return;
  }
  std::string text = STR_RT_UPDATE_NO_STATE;
  add(text, STR_RT_UPDATE_AGAIN);
  ask(text, afterWait);
}

void rtUpdatePoll()
{
  const RtPortMode mode = rtPortStatus().mode;
  if (mode == RtPortMode::ORIGINAL)
    setStartWithRadio(false);
  else if (mode == RtPortMode::LINK && uiLink.peer() == UiLink::PEER_UP)
    setStartWithRadio(true);
  switch (step) {
    case IDLE:
      if (mode == RtPortMode::CLOSED) {
        openPort();
        break;
      }
      // The warnings of the start come first
      if (!hasOffered && mixerTaskStarted()) offer();
      break;
    case ASKING:
      break;
    case STOPPING:
      pollStop();
      break;
    case WAITING:
      pollWait();
      break;
    case FLASHING:
      pollFlash();
      break;
    case CONNECTING:
      if (original.data.empty())
        pollConnection();
      else
        pollOriginal();
      break;
  }
}

// ---- For the simulator on a PC

#if !defined(__ANDROID__)
__attribute__((weak)) bool rtUpdateHasCharger(int& percent)
{
  percent = 100;
  return true;
}
__attribute__((weak)) bool rtUpdateIsAppActive(const char*) { return false; }
__attribute__((weak)) void rtUpdateOpenAppSettings(const char*) {}
__attribute__((weak)) void rtUpdateStartWithRadio(bool) {}
#endif
