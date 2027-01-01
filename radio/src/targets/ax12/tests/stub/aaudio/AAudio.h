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

// Host stub of the NDK header for audio_test.cpp

#pragma once

#include <stdint.h>

typedef int32_t aaudio_result_t;
typedef int32_t aaudio_usage_t;
typedef struct AAudioStreamBuilderStruct AAudioStreamBuilder;
typedef struct AAudioStreamStruct AAudioStream;

enum {
  AAUDIO_OK = 0,
  AAUDIO_ERROR_DISCONNECTED = -899,
  AAUDIO_USAGE_ALARM = 4,
  AAUDIO_CONTENT_TYPE_SONIFICATION = 4,
  AAUDIO_FORMAT_PCM_I16 = 1,
};

aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder** builder);
void AAudioStreamBuilder_setUsage(AAudioStreamBuilder*, aaudio_usage_t usage);
void AAudioStreamBuilder_setContentType(AAudioStreamBuilder*, int32_t);
void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder*, int32_t);
void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder*, int32_t);
void AAudioStreamBuilder_setFormat(AAudioStreamBuilder*, int32_t);
aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder*,
                                               AAudioStream** stream);
aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder*);
aaudio_result_t AAudioStream_requestStart(AAudioStream*);
aaudio_result_t AAudioStream_write(AAudioStream*, const void*, int32_t frames,
                                   int64_t timeout);
aaudio_result_t AAudioStream_close(AAudioStream*);
const char* AAudio_convertResultToText(aaudio_result_t result);
