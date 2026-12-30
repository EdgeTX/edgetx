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

// The sound of the Android app

#include <SDL.h>
#include <aaudio/AAudio.h>
#include <stdint.h>

#include "hal/audio_driver.h"
#include "simuaudio.h"
#include "simulib.h"

// SDL always plays on the media stream, and Android can make that one quieter
// than others.
static constexpr aaudio_usage_t STREAM_USAGE = AAUDIO_USAGE_ALARM;
static constexpr int64_t WRITE_TIMEOUT_NS = 100000000;
static constexpr uint32_t REOPEN_MS = 1000;

static AAudioStream* _stream = nullptr;
static uint32_t _triedMs;

static void closeStream()
{
  if (_stream) AAudioStream_close(_stream);
  _stream = nullptr;
}

static bool openStream()
{
  _triedMs = SDL_GetTicks();
  AAudioStreamBuilder* builder;
  if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return false;
  AAudioStreamBuilder_setUsage(builder, STREAM_USAGE);
  AAudioStreamBuilder_setContentType(builder,
                                     AAUDIO_CONTENT_TYPE_SONIFICATION);
  AAudioStreamBuilder_setSampleRate(builder, AUDIO_SAMPLE_RATE);
  AAudioStreamBuilder_setChannelCount(builder, 1);
  AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
  aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &_stream);
  AAudioStreamBuilder_delete(builder);
  if (result == AAUDIO_OK) result = AAudioStream_requestStart(_stream);
  SDL_Log("audio stream: %s", AAudio_convertResultToText(result));
  if (result == AAUDIO_OK) return true;
  closeStream();
  return false;
}

void simuQueueAudio(const uint8_t* data, uint32_t len)
{
  if (!_stream && (SDL_GetTicks() - _triedMs < REOPEN_MS || !openStream()))
    return;
  // Waits while the buffer is full
  const aaudio_result_t result = AAudioStream_write(
      _stream, data, len / sizeof(int16_t), WRITE_TIMEOUT_NS);
  if (result < 0) {
    // For example after a headphone was plugged in
    SDL_Log("audio stream lost: %s", AAudio_convertResultToText(result));
    closeStream();
  }
}

bool simuAudioInit() { return openStream(); }

void simuAudioDeInit() { closeStream(); }
