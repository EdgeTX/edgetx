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

#include "tests/rtif_ui/ui_sounds.h"

#include "edgetx.h"

// ---- Access to private members of the audio queue

static bool stopAudioTask();
static AudioFragmentFifo& audioFragments();
static ToneContext& audioPriority();
static ToneContext& audioVario();
static WavContext& audioBackground();
static const AudioFragment& fragmentOf(const ToneContext& context);
static const AudioFragment& fragmentOf(const WavContext& context);

template <auto Started, auto Fragments, auto Priority, auto Vario,
          auto Background, auto ToneFragment, auto WavFragment>
struct AudioQueueAccess {
  friend bool stopAudioTask() { return audioQueue.*Started = false; }
  friend AudioFragmentFifo& audioFragments() { return audioQueue.*Fragments; }
  friend ToneContext& audioPriority() { return audioQueue.*Priority; }
  friend ToneContext& audioVario() { return audioQueue.*Vario; }
  friend WavContext& audioBackground() { return audioQueue.*Background; }
  friend const AudioFragment& fragmentOf(const ToneContext& context)
  {
    return context.*ToneFragment;
  }
  friend const AudioFragment& fragmentOf(const WavContext& context)
  {
    return context.*WavFragment;
  }
};
template struct AudioQueueAccess<
    &AudioQueue::_started, &AudioQueue::fragmentsFifo,
    &AudioQueue::priorityContext, &AudioQueue::varioContext,
    &AudioQueue::backgroundContext, &ToneContext::fragment,
    &WavContext::fragment>;

std::vector<std::string> uiSounds()
{
  std::vector<std::string> sounds;
  while (const AudioFragment* fragment = audioFragments().get()) {
    if (fragment->type == FRAGMENT_FILE) sounds.push_back(fragment->file);
    if (fragment->type == FRAGMENT_TONE) sounds.push_back("tone");
  }
  if (!audioPriority().isFree()) sounds.push_back("tone now");
  audioPriority().clear();
  if (!audioVario().isFree()) sounds.push_back("vario");
  audioVario().clear();
  return sounds;
}

bool uiPlaysInBackground(uint8_t id)
{
  return audioBackground().hasPromptId(id);
}

// ---- Log

SoundLog soundLog;

static void take(std::vector<std::string>& list, const char* place,
                 const AudioFragment& f)
{
  std::string text = place;
  if (f.type == FRAGMENT_FILE)
    text += f.file;
  else if (f.type == FRAGMENT_TONE)
    for (int value : {(int)f.tone.freq, (int)f.tone.duration, (int)f.tone.pause,
                      (int)f.tone.freqIncr})
      text += " " + std::to_string(value);
  else
    return;
  list.push_back(text + " id " + std::to_string(f.id) + " volume " +
                 std::to_string(f.fragmentVolume));
}

static void takeAll(std::vector<std::string>& list)
{
  while (const AudioFragment* fragment = audioFragments().get())
    take(list, "", *fragment);
  take(list, "now", fragmentOf(audioPriority()));
  take(list, "vario", fragmentOf(audioVario()));
  take(list, "background ", fragmentOf(audioBackground()));
  audioPriority().clear();
  audioVario().clear();
  audioBackground().clear();
}

void uiSoundsStep()
{
  stopAudioTask();
  if (soundLog.on) takeAll(soundLog.others);
}

// The linker replaces the functions of audio.cpp by these, see CMakeLists.txt.
// A tone that comes with a second one would be lost otherwise.
extern "C" void __real__Z10audioEventj(unsigned int index);
extern "C" void __wrap__Z10audioEventj(unsigned int index)
{
  if (soundLog.on) takeAll(soundLog.others);
  __real__Z10audioEventj(index);
  if (soundLog.on) takeAll(soundLog.events);
}

extern "C" void __real__Z14audioTrimPressi(int value);
extern "C" void __wrap__Z14audioTrimPressi(int value)
{
  if (soundLog.on) takeAll(soundLog.others);
  __real__Z14audioTrimPressi(value);
  if (soundLog.on) takeAll(soundLog.others);
}
