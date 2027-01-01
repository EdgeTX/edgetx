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

#include "android_host.h"

#include <android/log.h>
#include <dlfcn.h>
#include <imgui.h>
#include <jni.h>
#include <signal.h>
#include <unistd.h>
#include <unwind.h>

#include <exception>
#include <filesystem>
#include <string>

#include "android_storage.h"
#include "simulib.h"

#if defined(RT_UPDATE)
#include "rt_update.h"
#endif

static SDL_Renderer* renderer;

// ---- Crash

// Log a backtrace to logcat on fatal signals (vendor crash handlers may
// skip third-party apps, leaving no tombstone).
static _Unwind_Reason_Code unwindCallback(struct _Unwind_Context* ctx, void* arg)
{
  int* depth = (int*)arg;
  uintptr_t pc = _Unwind_GetIP(ctx);
  if (pc && (*depth)++ < 40) {
    Dl_info info = {};
    dladdr((void*)pc, &info);
    __android_log_print(ANDROID_LOG_FATAL, "EdgeTX", "#%02d pc %p %s+0x%lx (%s)",
                        *depth, (void*)pc, info.dli_sname ? info.dli_sname : "?",
                        (unsigned long)(pc - (uintptr_t)(info.dli_saddr ? info.dli_saddr : info.dli_fbase)),
                        info.dli_fname ? info.dli_fname : "?");
  }
  return _URC_NO_REASON;
}

static void crashHandler(int sig, siginfo_t* si, void*)
{
  static volatile sig_atomic_t in_handler = 0;
  if (in_handler++) _exit(128 + sig);
  __android_log_print(ANDROID_LOG_FATAL, "EdgeTX", "signal %d at %p", sig, si->si_addr);
  int depth = 0;
  _Unwind_Backtrace(unwindCallback, &depth);
  _exit(128 + sig);
}

static void terminateHandler()
{
  const char* what = "unknown";
  try {
    if (auto e = std::current_exception()) std::rethrow_exception(e);
  } catch (const std::exception& e) {
    what = e.what();
    __android_log_print(ANDROID_LOG_FATAL, "EdgeTX", "uncaught exception: %s", what);
  } catch (...) {
    __android_log_print(ANDROID_LOG_FATAL, "EdgeTX", "uncaught exception: %s", what);
  }
  int depth = 0;
  _Unwind_Backtrace(unwindCallback, &depth);
  _exit(134);
}

static void installCrashHandler()
{
  struct sigaction sa = {};
  sa.sa_sigaction = crashHandler;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
  for (int sig : {SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE}) sigaction(sig, &sa, nullptr);
  std::set_terminate(terminateHandler);
}

// ---- Start and events

void androidHostSetup()
{
  installCrashHandler();
  // SDL does not keep the screen on, Android's timeout applies
  SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
  // The UI, its link and its sound go on with a dark screen
  SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
  SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE_PAUSEAUDIO, "0");
  SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
}

// Logged at start and on each window size change; the last line is the
// size in use, expected to match the panel (LCD_W x LCD_H): no scaling
static void logRendererOutputSize()
{
  int out_w, out_h;
  if (SDL_GetRendererOutputSize(renderer, &out_w, &out_h) == 0)
    SDL_Log("Renderer output size: %dx%d", out_w, out_h);
  else
    SDL_LogError(SDL_LOG_CATEGORY_RENDER,
                 "SDL_GetRendererOutputSize failed: %s", SDL_GetError());
}

// The navigation bar is FLAG_SLIPPERY: if it hides under the finger that
// holds Back, Android passes the finger on as a new touch, before the key-up.
// Without its button down, the rest of that touch has no effect.
static bool isTouchFromBackKey(const SDL_Event& event)
{
  static bool back_held = false;
  if ((event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) &&
      event.key.keysym.sym == SDLK_AC_BACK)
    back_held = (event.type == SDL_KEYDOWN);

  return back_held && event.type == SDL_MOUSEBUTTONDOWN;
}

bool androidHostFilter(const SDL_Event& event)
{
  if (isTouchFromBackKey(event)) return true;

  if (event.type == SDL_WINDOWEVENT &&
      event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
    logRendererOutputSize();

  // GL context lost on resume: textures are dead, exit cleanly
  if (event.type == SDL_RENDER_DEVICE_RESET) {
    SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GL context lost, exiting");
    SDL_Event quit = {};
    quit.type = SDL_QUIT;
    SDL_PushEvent(&quit);
    return true;
  }
  return false;
}

// ---- Java

[[maybe_unused]] static jvalue toJava(JNIEnv* env, const char* text)
{
  jvalue value;
  value.l = env->NewStringUTF(text);
  return value;
}

[[maybe_unused]] static jvalue toJava(JNIEnv*, bool on)
{
  jvalue value;
  value.z = on;
  return value;
}

// Calls a method of the activity that returns a boolean
template <class... Args>
static bool callActivity(const char* method, const char* signature,
                         Args... args)
{
  JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
  if (env->PushLocalFrame(8)) return false;
  jobject activity = (jobject)SDL_AndroidGetActivity();
  jmethodID id =
      env->GetMethodID(env->GetObjectClass(activity), method, signature);
  const jvalue values[] = {toJava(env, args)..., jvalue()};
  const bool result = env->CallBooleanMethodA(activity, id, values);
  env->PopLocalFrame(nullptr);
  return result;
}

// ---- Storage

static std::string pageText;
static bool isAgain, isQuit;

static void drawStoragePage()
{
  ImGui::SetWindowFontScale(2.5f);
  const float width = ImGui::GetWindowWidth();
  const float margin = width / 12;
  ImGui::SetCursorPos(ImVec2(margin, margin));
  ImGui::PushTextWrapPos(width - margin);
  ImGui::TextUnformatted(pageText.c_str());
  ImGui::PopTextWrapPos();

  const ImVec2 size(width / 4, width / 16);
  ImGui::SetCursorPos(
      ImVec2(margin, ImGui::GetWindowHeight() - size.y - margin / 2));
  isAgain |= ImGui::Button("Again", size);
  ImGui::SameLine(width - margin - size.x);
  isQuit |= ImGui::Button("Quit", size);
}

class AndroidStorageHost : public StorageHost
{
 public:
  explicit AndroidStorageHost(bool (*showPage)(void (*draw)())) :
      showPage(showPage)
  {
  }

  std::string filesPath() override
  {
    const char* path = SDL_AndroidGetExternalStoragePath();
    return path ? path : "";
  }
  bool isMounted() override
  {
    return SDL_AndroidGetExternalStorageState() &
           SDL_ANDROID_EXTERNAL_STORAGE_WRITE;
  }
  bool hasPermission() override
  {
    return callActivity("hasStoragePermission", "()Z");
  }
  void askPermission() override
  {
    callActivity("askStoragePermission", "()Z");
  }

  Answer ask(const std::string& text) override
  {
    if (text != pageText) SDL_Log("EdgeTX storage: %s", text.c_str());
    pageText = text;
    isAgain = isQuit = false;
    const Uint32 start = SDL_GetTicks();
    while (showPage(drawStoragePage)) {
      if (isQuit) return QUIT;
      if (isAgain) return AGAIN;
      if (SDL_GetTicks() - start >= 1000) return NONE;
      SDL_Delay(16);
    }
    return QUIT;
  }

 private:
  bool (*showPage)(void (*draw)());
};

bool androidHostOpenStorage(SDL_Renderer* windowRenderer,
                            bool (*showPage)(void (*draw)()))
{
  renderer = windowRenderer;
  logRendererOutputSize();
  AndroidStorageHost host(showPage);
  std::string folder;
  if (!openAndroidStorage(host, SDL_GetAndroidSDKVersion(), folder))
    return false;
  SDL_Log("EdgeTX storage: %s", folder.c_str());
  std::filesystem::current_path(folder);
  simuFatfsSetPaths(folder.c_str(), nullptr);
  return true;
}

// ---- Installation of the RT firmware

#if defined(RT_UPDATE)
bool rtUpdateHasCharger(int& percent)
{
  const SDL_PowerState state = SDL_GetPowerInfo(nullptr, &percent);
  return state == SDL_POWERSTATE_CHARGING || state == SDL_POWERSTATE_CHARGED;
}

bool rtUpdateIsAppActive(const char* package)
{
  return callActivity("isAppActive", "(Ljava/lang/String;)Z", package);
}

void rtUpdateOpenAppSettings(const char* package)
{
  callActivity("openAppSettings", "(Ljava/lang/String;)Z", package);
}

void rtUpdateStartWithRadio(bool on)
{
  callActivity("startWithRadio", "(Z)Z", on);
}
#endif
