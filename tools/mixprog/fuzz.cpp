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

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <set>

#include "mixlang.h"

// Coverage-guided fuzzing with libFuzzer, see CMakeLists.txt

#define CHECK(x)       \
  do {                 \
    if (!(x)) abort(); \
  } while (0)

static float evalCurve(void* ctx, uint8_t curve, float x)
{
  CHECK(curve < static_cast<const MixProg*>(ctx)->curveCount);
  return x * 1e20f + curve;
}

// The sanitizers do not see a wrong access inside of the array with all values.
// So this repeats the rules of the format, independently of the loader.
static void checkAccepted(const std::vector<uint8_t>& image)
{
  MixProgHeader h;
  CHECK(image.size() >= sizeof(h));
  memcpy(&h, image.data(), sizeof(h));
  std::vector<MixProgInsn> code(h.codeCount);
  const size_t codeSize = code.size() * sizeof(MixProgInsn);
  CHECK(image.size() == sizeof(h) + h.constCount * 4u + codeSize);
  memcpy(code.data(), image.data() + image.size() - codeSize, codeSize);

  std::set<int> readable, writable;
  for (int i = 0; i < 16; i++) writable.insert(MIXPROG_REG + i);
  for (int i = 0; i < h.outputCount; i++) writable.insert(MIXPROG_OUTPUT + i);
  for (int i = 0; i < h.stateCount; i++) {
    writable.insert(MIXPROG_STATE + i);
    readable.insert(MIXPROG_STATE + i);
  }
  for (int i = 0; i < h.inputCount; i++) readable.insert(MIXPROG_INPUT + i);
  for (int i = 0; i < h.paramCount; i++) readable.insert(MIXPROG_PARAM + i);
  for (int i = 0; i < h.constCount; i++) readable.insert(MIXPROG_CONST + i);
  readable.insert({MIXPROG_DT, MIXPROG_FIRST});

  for (const MixProgInsn& insn : code) {
    CHECK(readable.count(insn.a));
    if (insn.op < 0x40)
      CHECK(insn.b == 0);
    else if (insn.op < 0x80)
      CHECK(readable.count(insn.b));
    else
      CHECK(insn.b < h.curveCount);
    if (insn.op >= 0x4C && insn.op <= 0x50)  // cmov, mla, lerp, ramp, slew
      CHECK(readable.count(insn.d));
    CHECK(writable.count(insn.d));
    readable.insert(insn.d);
  }
  for (int i = 0; i < h.outputCount; i++)
    CHECK(readable.count(MIXPROG_OUTPUT + i));
}

// Runs a program that has been accepted. data: inputs and parameters
static void runProgram(const MixProg& prog, const uint8_t* data, size_t size)
{
  auto next = [&]() {
    float value = 0;
    if (size >= sizeof(value)) {
      memcpy(&value, data, sizeof(value));
      data += sizeof(value);
      size -= sizeof(value);
    }
    return isfinite(value) ? value : 0;
  };
  // Exact sizes, so that the address sanitizer sees every access behind them
  std::vector<float> params(prog.paramCount), values(prog.inputCount),
      outputs(prog.outputCount);
  for (float& x : params) x = next();
  MixProgInstance inst;
  CHECK(mixProgInit(&inst, &prog, params.data()));

  for (int i = 0; i < 4; i++) {
    for (float& x : values) x = next();
    const MixProgInputs in = {values.data(), i * 0.04f, evalCurve,
                              const_cast<MixProg*>(&prog)};
    const MixProgInstance before = inst;
    const bool commit = i != 1;
    mixProgRun(&inst, &in, commit, outputs.data());
    for (float x : outputs) {
      CHECK(isfinite(x));
      mixProgToSource(x);
    }
    for (float x : inst.state) CHECK(isfinite(x));
    CHECK(inst.started == (commit || before.started));
    if (!commit)
      CHECK(!memcmp(before.state, inst.state, sizeof(inst.state)));

    // The same run gives the same result
    MixProgInstance again = before;
    std::vector<float> outputs2(prog.outputCount);
    mixProgRun(&again, &in, commit, outputs2.data());
    CHECK(!memcmp(outputs.data(), outputs2.data(),
                  outputs.size() * sizeof(float)));
    CHECK(!memcmp(again.state, inst.state, sizeof(inst.state)));
  }
}

#if defined(FUZZ_TEXT)

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
#if defined(FUZZ_LANGUAGE)
  const MixLangResult result = mixLang(std::string((const char*)data, size));
  CHECK(result.image.empty() || (result.isSwitch.size() == result.inputs.size() &&
                                 result.ranges.size() == result.params.size()));
#else
  const MixAsmResult result = mixAsm(std::string((const char*)data, size));
#endif
  CHECK(result.error.empty() != result.image.empty());
  if (result.image.empty()) return 0;
  MixProg prog;
  CHECK(!mixProgLoad(result.image.data(), result.image.size(), &prog, nullptr));
  CHECK(result.inputs.size() == prog.inputCount);
  CHECK(result.params.size() == prog.paramCount);
  CHECK(result.outputs.size() == prog.outputCount);
  CHECK(result.curves.size() == prog.curveCount);
  checkAccepted(result.image);
  runProgram(prog, data, size);
  return 0;
}

#else

// The image, followed by the inputs and parameters
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  size_t imageSize = size;
  MixProgHeader h;
  if (size >= sizeof(h)) {
    memcpy(&h, data, sizeof(h));
    const size_t expected = sizeof(h) + h.constCount * sizeof(float) +
                            h.codeCount * sizeof(MixProgInsn);
    if (expected < size) imageSize = expected;
  }
  const std::vector<uint8_t> image(data, data + imageSize);
  MixProg prog;
  uint16_t pos = 0xFFFF;
  const MixProgError error =
      mixProgLoad(image.data(), image.size(), &prog, &pos);
  CHECK(pos < MIXPROG_MAX_CODE);
  if (error) return 0;
  checkAccepted(image);
  runProgram(prog, data + imageSize, size - imageSize);
  return 0;
}

#endif
