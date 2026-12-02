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

#pragma once

#include <cstring>
#include <string>

#include "definitions.h"
#include "edgetx_types.h"
#include "sourceref.h"
#include "names.h"

class TelemetryItem;

#define IS_UFT8_2BYTES(c) ((((uint8_t)c) & 0xE0) == 0xC0)

#define IS_UTF8_3BYTES(c) ((((uint8_t)c) & 0xF0) == 0xE0)

#define IS_UTF8(c) (IS_UFT8_2BYTES(c) || IS_UTF8_3BYTES(c))

#define UTF8_WIDTH(c) (IS_UFT8_2BYTES(c) ? 2 : IS_UTF8_3BYTES(c) ? 3 : 1)

#define SHOW_TIME 0x1
#define SHOW_TIMER 0x0
#define SHOW_TIMER_UPPER_CASE 0x2
#define SHOW_TIMER_HM_FORMAT 0x5

PACK(typedef struct {
  uint8_t showTime : 1;
  uint8_t upperCase : 1;
  uint8_t numDigitGroups : 3;
  uint8_t hmFormat : 1;
  uint8_t reserved : 2;
})
TimerDisplayOptions;

typedef union {
  uint8_t options;
  TimerDisplayOptions displayOptions;
} TimerOptions;

uint8_t zlen(const char *str, uint8_t size);
bool zexist(const char *str, uint8_t size);
char * strcat_zchar(char *dest, const char *name, uint8_t size, const char spaceSym = 0, const char *defaultName=nullptr, uint8_t defaultNameSize=0, uint8_t defaultIdx=0);

#define strcatFlightmodeName(dest, idx) strcat_zchar(dest, nameGet(NAME_FLIGHT_MODE, idx), LEN_FLIGHT_MODE_NAME, 0, STR_FM, strlen(STR_FM), idx+1)

#if !defined(STORAGE_MODELSLIST)

#define strcat_modelname(dest, idx, spaceSym)                                     \
  strcat_zchar(dest, modelHeaders[idx].name, LEN_MODEL_NAME, spaceSym, STR_MODEL, \
               strlen(STR_MODEL), idx + 1)

#define strcat_currentmodelname(dest, spaceSym)      \
  strcat_modelname(dest, g_eeGeneral.currModel, spaceSym)

#else

#define strcat_currentmodelname(dest, spaceSym)                         \
  strcat_zchar(dest, g_model.header.name, LEN_MODEL_NAME, spaceSym)

#endif

#define ZLEN(s) zlen(s, sizeof(s))
#define ZEXIST(s) zexist(s, sizeof(s))

const char* sanitizeForFilename(const char* name, int len);

char hex2char(uint8_t hex);
char char2lower(char c);
int strnlen(const char *src, int max_size);
unsigned int effectiveLen(const char *str, unsigned int size);

char *strAppend(char *dest, const char *source, int len = 0);
char *strAppendUnsigned(char *dest, uint32_t value, uint8_t digits = 0,
                        uint8_t radix = 10);
char *strAppendSigned(char *dest, int32_t value, uint8_t digits = 0,
                      uint8_t radix = 10);
char *strSetCursor(char *dest, int position);
char *strAppendDate(char *str, bool time = false);
char *strAppendFilename(char *dest, const char *filename, const int size);
std::string formatNumberAsString(int32_t val, LcdFlags flags = 0,
                                 uint8_t len = 0, const char *prefix = nullptr,
                                 const char *suffix = nullptr);
void formatNumberAsString(char *buffer, const uint8_t buffer_size, int32_t val,
                          LcdFlags flags = 0, uint8_t len = 0,
                          const char *prefix = nullptr,
                          const char *suffix = nullptr);

#if !defined(BOOT)
char *getStringAtIndex(char *dest, const char *const *s, int idx);
std::string getStringAtIndex(const char *const *s, int idx);
char *strAppendStringWithIndex(char *dest, const char *s, int idx);
#define LEN_TIMER_STRING 10  // "-00:00:00"
char *getTimerString(char *dest, int32_t tme,
                     TimerOptions timerOptions = {.options = 0});
char *getTimerString(int32_t tme, TimerOptions timerOptions = {.options = 0});
char *getFormattedTimerString(char *dest, int32_t tme,
                              TimerOptions timerOptions);
char *getCurveString(char *dest, int idx);
char *getCurveString(int idx);
char *getGVarString(char *dest, int idx);
char *getGVarString(int idx);
char *getLimitNumString(char *dest, size_t len, const ValueOrSource& vos, LcdFlags flags = 0,
                        int16_t offset = 0, bool usePPMUnit = false);
char *getValueOrSrcVarString(char *dest, size_t len, const ValueOrSource& vos, LcdFlags flags = 0,
                             const char *suffix = nullptr, int16_t offset = 0, bool usePPMUnit = false);
const char *getSwitchWarnSymbol(uint8_t pos);
const char *getSwitchPositionSymbol(uint8_t pos);
char *getSwitchPositionName(char *dest, const SwitchRef& ref);
char *getSwitchPositionName(const SwitchRef& ref);
char *getSwitchName(char *dest, uint8_t idx, bool defaultOnly = false);
uint32_t getSwitchIndex(const char* name, bool all);
uint32_t getSourceIndex(const char* name, bool all);

const char *getAnalogLabel(uint8_t type, uint8_t idx, bool defaultOnly = false);
const char *getAnalogShortLabel(uint8_t idx);
const char *getMainControlLabel(uint8_t idx, bool defaultOnly = false);
const char *getTrimLabel(uint8_t idx, bool defaultOnly = false);
const char *getTrimSourceLabel(uint16_t src_raw, int8_t trim_src);
const char *getTrimSourceLabel(const SourceRef& ref, int8_t trim_src);
const char *getPotLabel(uint8_t idx, bool defaultOnly = false);
char *getCustomSwitchesGroupName(char *dest, uint8_t idx);

// Primary SourceRef overloads
template <size_t L>
char *getSourceString(char (&dest)[L], const SourceRef& ref, bool defaultOnly = false);
char *getSourceString(const SourceRef& ref, bool defaultOnly = false);

// Output (receiver channel) 'idx': its name, or CHn. A channel used as a
// source is a mixer channel (MXn, getSourceString()): label each with the
// value it shows.
const char *getOutputString(uint8_t idx);
// Throttle trace source: a channel there is an output (the trace reads
// channelOutputs, after limits), so it is labelled CHn, not MXn
const char *getThrottleSourceString(const SourceRef& ref);


template <size_t L>
char *getSourceCustomValueString(char (&dest)[L], const SourceRef& source, int32_t val,
                                 LcdFlags flags);
char *getSourceCustomValueString(const SourceRef& source, int32_t val, LcdFlags flags);

char *getFlightModeString(char *dest, int8_t idx);

#endif

template <size_t N>
std::string stringFromNtString(const char (&a)[N])
{
  return std::string(a, strnlen(a, N));
}
template <size_t L>
void copyToUnTerminated(char (&dest)[L], const char *const src)
{
  strncpy(dest, src, L);
}
template <size_t L>
void copyToUnTerminated(char (&dest)[L], const std::string &src)
{
  strncpy(dest, src.c_str(), L);
}
template <typename S>
void clearStruct(S &s)
{
  memset((void *)&s, 0, sizeof(S));
}

#if defined(_WIN32) || defined(_WIN64)
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#endif

template <size_t N>
using offset_t = std::integral_constant<size_t, N>;

template <size_t L1, size_t L2>
int strncasecmp(char (&s1)[L1], const char (&s2)[L2])
{
  static constexpr size_t len = (L1 < L2) ? L1 : L2;
  return strncasecmp(s1, s2, len);
}

template <size_t L1>
int strncasecmp(char (&s1)[L1], const char *const s2)
{
  return strncasecmp(s1, s2, L1);
}

std::string getValueWithUnit(int val, uint8_t unit, LcdFlags flags);
std::string getGVarValue(uint8_t gvar, gvar_t value, LcdFlags flags);
std::string getGPSCoord(int32_t value, const char *direction,
                        bool seconds = true);
std::string getGPSSensorValue(int32_t longitude, int32_t latitude,
                              LcdFlags flags);
std::string getGPSSensorValue(TelemetryItem &telemetryItem, LcdFlags flags);
std::string getTelemDate(TelemetryItem &telemetryItem);
std::string getTelemTime(TelemetryItem &telemetryItem);

int countDigits(int number);

// Replace all occurrences of 'from' with 'to' in 'str', in place.
void strReplaceAll(std::string &str, const std::string &from,
                    const std::string &to);

// Timezone handling
extern int8_t minTimezone();
extern int8_t maxTimezone();
extern std::string timezoneDisplay(int tz);
extern int timezoneIndex(int8_t tzHour, int8_t tzMinute);
extern int8_t timezoneHour(int tz);
extern int8_t timezoneMinute(int tz);
extern int timezoneOffsetSeconds(int8_t tzHour, int8_t tzMinute);

#define SECONDSPERMIN 60
#define SECONDSPERHOUR (60 * SECONDSPERMIN)
#define SECONDSPERDAY (24 * SECONDSPERHOUR)
#define SECONDSPERYEAR (365 * SECONDSPERDAY)
