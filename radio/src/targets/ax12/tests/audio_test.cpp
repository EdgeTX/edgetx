/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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
// Host test: the sound of the Android app comes back after its stream was lost.
// Built by run.sh with stand-ins for SDL and AAudio.

#include <SDL.h>
#include <aaudio/AAudio.h>
#include <stdio.h>
#include <stdlib.h>

#include "targets/simu/simuaudio.h"

void simuQueueAudio(const uint8_t* data, uint32_t len);

struct AAudioStreamStruct {
};
static AAudioStreamStruct stream;

static uint32_t now;
static aaudio_result_t openResult, startResult, writeResult;
static aaudio_usage_t usage;
static int tries, open, frames;

#define CHECK(x)                                              \
  do {                                                        \
    if (!(x)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); \
      exit(1);                                                \
    }                                                         \
  } while (0)

uint32_t SDL_GetTicks() { return now; }
void SDL_Log(const char*, ...) {}

aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder** builder)
{
  *builder = nullptr;
  return AAUDIO_OK;
}
void AAudioStreamBuilder_setUsage(AAudioStreamBuilder*, aaudio_usage_t value)
{
  usage = value;
}
void AAudioStreamBuilder_setContentType(AAudioStreamBuilder*, int32_t) {}
void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder*, int32_t) {}
void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder*, int32_t) {}
void AAudioStreamBuilder_setFormat(AAudioStreamBuilder*, int32_t) {}
aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder*,
                                               AAudioStream** result)
{
  ++tries;
  if (openResult != AAUDIO_OK) return openResult;
  ++open;
  *result = &stream;
  return AAUDIO_OK;
}
aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder*)
{
  return AAUDIO_OK;
}
aaudio_result_t AAudioStream_requestStart(AAudioStream*) { return startResult; }
aaudio_result_t AAudioStream_write(AAudioStream* s, const void*, int32_t count,
                                   int64_t)
{
  CHECK(s == &stream && open == 1);
  if (writeResult < 0) return writeResult;
  frames += count;
  return count;
}
aaudio_result_t AAudioStream_close(AAudioStream* s)
{
  CHECK(s == &stream);
  --open;
  return AAUDIO_OK;
}
const char* AAudio_convertResultToText(aaudio_result_t) { return ""; }

// One buffer of 10 ms. Returns the number of frames that were played
static int play()
{
  static const uint8_t data[640] = {};
  now += 10;
  frames = 0;
  simuQueueAudio(data, sizeof(data));
  return frames;
}

int main()
{
  now = 5000;
  CHECK(simuAudioInit() && tries == 1 && usage == AAUDIO_USAGE_ALARM);
  for (int i = 0; i < 200; ++i) CHECK(play() == 320);
  CHECK(tries == 1);

  // Lost after a long time: back with the next buffer
  writeResult = AAUDIO_ERROR_DISCONNECTED;
  CHECK(play() == 0 && open == 0 && tries == 1);
  writeResult = 0;
  CHECK(play() == 320 && open == 1 && tries == 2);

  // Opens but does not play: one try per second
  writeResult = AAUDIO_ERROR_DISCONNECTED;
  for (int i = 0; i < 1000; ++i) CHECK(play() == 0 && open == 0);
  CHECK(tries == 11 || tries == 12);

  // Neither opens nor starts
  openResult = AAUDIO_ERROR_DISCONNECTED;
  tries = 0;
  for (int i = 0; i < 1000; ++i) CHECK(play() == 0 && open == 0);
  CHECK(tries == 10);
  openResult = AAUDIO_OK;
  startResult = AAUDIO_ERROR_DISCONNECTED;
  for (int i = 0; i < 1000; ++i) CHECK(play() == 0 && open == 0);
  CHECK(tries == 20);

  // Back at most 1 s after the sound service
  startResult = AAUDIO_OK;
  writeResult = 0;
  int silent = 0;
  while (play() == 0) ++silent;
  CHECK(silent <= 100 && open == 1);

  // No stream at the start of the app: comes later
  simuAudioDeInit();
  CHECK(open == 0);
  openResult = AAUDIO_ERROR_DISCONNECTED;
  CHECK(!simuAudioInit() && play() == 0);
  openResult = AAUDIO_OK;
  now += 1000;
  CHECK(play() == 320);

  puts("audio_test: ok");
  return 0;
}
