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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#include "model_programs.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "edgetx.h"
#include "mixer_program.h"
#include "storage/yaml/yaml_datastructs.h"

int getSourceTrimValue(int source, int stickValue);

enum InputKind : uint8_t { INPUT_SOURCE, INPUT_TRIM, INPUT_SWITCH };

struct ModelProgram {
  MixProg prog;
  MixProgInstance inst;
  struct {
    uint8_t kind;
    int16_t ref;
  } inputs[MIXPROG_MAX_INPUTS];
  uint8_t curves[MIXPROG_MAX_CURVES];
  int16_t outputs[MIXPROG_MAX_OUTPUTS];
};

static_assert(MAX_PROGRAM_OUTPUTS == MIXPROG_MAX_OUTPUTS,
              "the sources of the mixer do not match the programs");

static ModelProgram programs[MAX_MODEL_PROGRAMS];
static uint8_t programCount = 0;
static uint32_t cycleTime = 0;   // us, of this cycle of the mixer
static uint32_t commitTime = 0;  // us, of the last pass with commit

// ---- Mixer

// 1 is 100%, telemetry is in the unit of the sensor, times are in seconds
static float sourceToFloat(mixsrc_t source)
{
  const mixsrc_t src = abs(source);
  const float value = getValue(source);
  if (src <= MIXSRC_LAST_CH ||
      (src >= MIXSRC_FIRST_PROGRAM && src <= MIXSRC_LAST_PROGRAM))
    return value / RESX;
#if defined(GVARS)
  if (src <= MIXSRC_LAST_GVAR)
    return value / (g_model.gvars[src - MIXSRC_FIRST_GVAR].prec ? 1000 : 100);
#endif
  if (src == MIXSRC_TX_VOLTAGE) return value / 10;
  if (src == MIXSRC_TX_TIME) return value * 60;
  if (src >= MIXSRC_FIRST_TELEM) {
    const uint8_t prec =
        g_model.telemetrySensors[(src - MIXSRC_FIRST_TELEM) / 3].prec;
    return prec == 2 ? value / 100 : prec == 1 ? value / 10 : value;
  }
  return value;
}

static float evalCurve(void* ctx, uint8_t curve, float x)
{
  const ModelProgram* p = (const ModelProgram*)ctx;
  return applyCustomCurve(limit<int>(-RESX, x * RESX, RESX),
                          p->curves[curve]) /
         (float)RESX;
}

void modelProgramsSetTime(uint32_t us) { cycleTime = us; }

void modelProgramsRun(bool commit)
{
  // signed: correct when the counter overflows, and never a huge step
  const float dt = (int32_t)(cycleTime - commitTime) * 1e-6f;
  if (commit) commitTime = cycleTime;
  for (uint8_t i = 0; i < programCount; i++) {
    ModelProgram* p = &programs[i];
    float values[MIXPROG_MAX_INPUTS];
    for (uint8_t n = 0; n < p->prog.inputCount; n++) {
      const int16_t ref = p->inputs[n].ref;
      switch (p->inputs[n].kind) {
        case INPUT_SOURCE:
          values[n] = sourceToFloat(ref);
          break;
        case INPUT_TRIM:
          values[n] = getSourceTrimValue(ref, 0) / (float)RESX;
          break;
        default:
          values[n] = getSwitch(ref) ? 1 : 0;
          break;
      }
    }
    const MixProgInputs in = {values, dt, evalCurve, p};
    float outputs[MIXPROG_MAX_OUTPUTS];
    mixProgRun(&p->inst, &in, commit, outputs);
    for (uint8_t n = 0; n < p->prog.outputCount; n++)
      p->outputs[n] = mixProgToSource(outputs[n]);
  }
}

bool modelProgramsHasOutput(uint8_t output)
{
  const uint8_t i = output / MIXPROG_MAX_OUTPUTS;
  return i < programCount &&
         output % MIXPROG_MAX_OUTPUTS < programs[i].prog.outputCount;
}

int16_t modelProgramsValue(uint8_t output)
{
  if (!modelProgramsHasOutput(output)) return 0;
  return programs[output / MIXPROG_MAX_OUTPUTS]
      .outputs[output % MIXPROG_MAX_OUTPUTS];
}

// ---- File. Everything from here on runs in the UI, while the mixer is stopped:
// the same rule as for g_model, see preModelLoad(). It must not take the lock
// of the mixer, which does not exist yet when the first model is loaded.

#define MAX_KEY_LEN 7
#define MAX_VALUE_LEN 31

struct Parser {
  char key[MAX_KEY_LEN + 1];
  char value[MAX_VALUE_LEN + 1];
  uint8_t keyLen;
  uint8_t valueLen;
  bool inValue;
  bool comment;
  bool failed;
  bool incomplete;  // the error is in the program and not in a line
  uint16_t line;    // from 1
  // Instance that is being read
  uint8_t count;  // instances, including this one
  uint16_t firstLine;
  uint8_t inputs;
  uint8_t params;
  uint8_t curves;
  uint16_t digits;  // of the image
  float paramValues[MIXPROG_MAX_PARAMS];
  uint8_t image[MIXPROG_MAX_IMAGE];
};

static Parser parser;

static bool isProgramComplete()
{
  ModelProgram* p = &programs[parser.count - 1];
  if (parser.digits % 2 ||
      mixProgLoad(parser.image, parser.digits / 2, &p->prog, nullptr))
    return false;
  return p->prog.hook == MIXPROG_HOOK_SOURCE &&
         p->prog.inputCount == parser.inputs &&
         p->prog.paramCount == parser.params &&
         p->prog.curveCount == parser.curves &&
         mixProgInit(&p->inst, &p->prog, parser.paramValues);
}

// Checks the instance when all of its lines have been read
static bool finishProgram()
{
  parser.incomplete = parser.count && !isProgramComplete();
  return !parser.incomplete;
}

static bool addInput(uint8_t kind, int32_t ref)
{
  if (parser.inputs == MIXPROG_MAX_INPUTS || !ref) return false;
  ModelProgram* p = &programs[parser.count - 1];
  p->inputs[parser.inputs].kind = kind;
  p->inputs[parser.inputs++].ref = ref;
  return true;
}

static bool parseLine()
{
  const char* value = parser.value;
  const uint8_t len = parser.valueLen;
  if (!strcmp(parser.key, "program")) {
    if (!finishProgram() || parser.count == MAX_MODEL_PROGRAMS) return false;
    memset(&programs[parser.count++], 0, sizeof(programs[0]));
    parser.inputs = parser.params = parser.curves = 0;
    parser.digits = 0;
    parser.firstLine = parser.line;
    return true;
  }
  if (!parser.count) return false;
  if (!strcmp(parser.key, "image")) return true;
  if (!len) return false;
  if (!strcmp(parser.key, "source"))
    return addInput(INPUT_SOURCE, yamlParseSource(value, len));
  if (!strcmp(parser.key, "trim"))
    return addInput(INPUT_TRIM, yamlParseSource(value, len));
  if (!strcmp(parser.key, "switch"))
    return addInput(INPUT_SWITCH, yamlParseSwitch(value, len));
  if (!strcmp(parser.key, "param")) {
    char* end;
    if (parser.params == MIXPROG_MAX_PARAMS) return false;
    parser.paramValues[parser.params++] = strtof(value, &end);
    return !*end;
  }
  if (!strcmp(parser.key, "curve")) {
    const int curve = atoi(value);
    if (parser.curves == MIXPROG_MAX_CURVES || curve < 1 || curve > MAX_CURVES)
      return false;
    programs[parser.count - 1].curves[parser.curves++] = curve - 1;
    return true;
  }
  return false;
}

static bool parseImageDigit(char c)
{
  if (!isxdigit((uint8_t)c) || parser.digits / 2 >= sizeof(parser.image))
    return false;
  const uint8_t digit = c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
  uint8_t* byte = &parser.image[parser.digits / 2];
  *byte = parser.digits++ % 2 ? *byte | digit : digit << 4;
  return true;
}

static bool parseChar(char c)
{
  if (c == '\n') {
    const bool ok = parser.comment || (!parser.keyLen && !parser.inValue) ||
                    (parser.inValue && parseLine());
    if (ok) {
      parser.line++;
      memset(&parser, 0, offsetof(Parser, failed));
    }
    return ok;
  }
  if (c == '\r' || c == ' ' || parser.comment) return true;
  if (!parser.inValue) {
    if (c == '#' && !parser.keyLen) {
      parser.comment = true;
    } else if (c == ':') {
      parser.inValue = true;
      if (!strcmp(parser.key, "image") && parser.digits) return false;
    } else {
      if (parser.keyLen == MAX_KEY_LEN) return false;
      parser.key[parser.keyLen++] = c;
    }
    return true;
  }
  if (!strcmp(parser.key, "image")) return parseImageDigit(c);
  if (parser.valueLen == MAX_VALUE_LEN) return false;
  parser.value[parser.valueLen++] = c;
  return true;
}

void modelProgramsClear()
{
  programCount = 0;
}

static void parseBegin()
{
  modelProgramsClear();
  memset(&parser, 0, sizeof(parser));
  parser.line = 1;
}

static void parseText(const char* text, uint32_t len)
{
  for (; len && !parser.failed; len--) parser.failed = !parseChar(*text++);
}

static uint16_t parseEnd()
{
  parseText("\n", 1);  // the last line does not have to end
  if (parser.failed || !finishProgram())
    return parser.incomplete ? parser.firstLine : parser.line;
  programCount = parser.count;
  return 0;
}

uint16_t modelProgramsParse(const char* text, uint32_t len)
{
  parseBegin();
  parseText(text, len);
  return parseEnd();
}

void modelProgramsLoad(const char* modelFilename)
{
  modelProgramsClear();

  char path[FF_MAX_LFN + 1];
  const char* end = strrchr(modelFilename, '.');
  const size_t len = end ? end - modelFilename : strlen(modelFilename);
  if (len + sizeof(MODELS_PATH) + sizeof("/.prg") > sizeof(path)) return;
  strcpy(path, MODELS_PATH "/");
  strncat(path, modelFilename, len);
  strcat(path, ".prg");

  FIL file;
  if (f_open(&file, path, FA_OPEN_EXISTING | FA_READ) != FR_OK) return;
  parseBegin();
  char buffer[64];
  UINT count;
  FRESULT result;
  while ((result = f_read(&file, buffer, sizeof(buffer), &count)) == FR_OK &&
         count)
    parseText(buffer, count);
  f_close(&file);
  if (result != FR_OK) parser.failed = true;
  const uint16_t line = parseEnd();
  if (line)
    TRACE("%s: error in line %d", path, line);
  else
    TRACE("%s: %d programs", path, programCount);
}
