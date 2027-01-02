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

#include "gtests.h"

#include <math.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include "mixasm.h"
#include "location.h"
#include "hal/adc_driver.h"
#include "input_mapping.h"
#include "mixer_program/heli_swash.h"
#include "mixer_program/model_programs.h"
#include "storage/yaml/yaml_datastructs.h"
#include "storage/yaml/yaml_parser.h"
#include "storage/yaml/yaml_tree_walker.h"
#include "mixer_program/mixer_program.h"
#if defined(LUA_MODEL_SCRIPTS)
#include "lua/lua_states.h"
#endif

static std::string example(const char* name)
{
  std::ifstream file(std::string(TESTS_PATH "/../../../tools/mixprog/examples/") +
                     name + ".mix");
  std::stringstream text;
  EXPECT_TRUE(file && text << file.rdbuf()) << name;
  return text.str();
}

struct Assembled {
  MixAsmResult result;
  MixProg prog;

  explicit Assembled(const std::string& text) : result(mixAsm(text))
  {
    if (ok())
      EXPECT_EQ(mixProgLoad(result.image.data(), result.image.size(), &prog,
                            nullptr),
                MIXPROG_OK);
  }
  bool ok() const { return result.error.empty(); }
  std::string error() const
  {
    return std::to_string(result.line) + ": " + result.error;
  }
};

static void run(MixProgInstance* inst, const float* values, float dt,
                bool commit, float* outputs)
{
  const MixProgInputs in = {values, dt, nullptr, nullptr};
  mixProgRun(inst, &in, commit, outputs);
}

static float curveTimesCtx(void* ctx, uint8_t curve, float x)
{
  return x * *(const float*)ctx + curve;
}

// Runs one instruction with the inputs x and y. r0 is 7 before.
static float calcOp(const char* insn, float x, float y = 0)
{
  char text[300];
  snprintf(text, sizeof(text),
           ".program t\n.hook source\n.in x, y\n.curve c, e\n.out o\n"
           "mov r0, 7\n%s\nmov o, r0\n",
           insn);
  Assembled as(text);
  EXPECT_TRUE(as.ok()) << insn << " " << as.error();
  if (!as.ok()) return NAN;
  MixProgInstance inst;
  EXPECT_TRUE(mixProgInit(&inst, &as.prog, nullptr));
  const float values[] = {x, y};
  float factor = 2, output = NAN;
  const MixProgInputs in = {values, 0, curveTimesCtx, &factor};
  mixProgRun(&inst, &in, true, &output);
  return output;
}

TEST(MixerProgram, Instructions)
{
  EXPECT_EQ(calcOp("mov r0, x", 3), 3);
  EXPECT_EQ(calcOp("neg r0, x", 3), -3);
  EXPECT_EQ(calcOp("abs r0, x", -3), 3);
  EXPECT_EQ(calcOp("sqrt r0, x", 9), 3);
  EXPECT_EQ(calcOp("not r0, x", 0), 1);
  EXPECT_EQ(calcOp("not r0, x", -2), 0);
  EXPECT_EQ(calcOp("add r0, x, y", 3, 4), 7);
  EXPECT_EQ(calcOp("sub r0, x, y", 3, 4), -1);
  EXPECT_EQ(calcOp("mul r0, x, y", 3, 4), 12);
  EXPECT_EQ(calcOp("div r0, x, y", 3, 4), 0.75f);
  EXPECT_EQ(calcOp("min r0, x, y", 3, 4), 3);
  EXPECT_EQ(calcOp("max r0, x, y", 3, 4), 4);
  EXPECT_EQ(calcOp("clamp r0, x, y", 5, 4), 4);
  EXPECT_EQ(calcOp("clamp r0, x, y", -5, 4), -4);
  EXPECT_EQ(calcOp("clamp r0, x, y", -5, -4), -4);
  EXPECT_EQ(calcOp("clamp r0, x, y", 3, 4), 3);
  EXPECT_EQ(calcOp("gt r0, x, y", 4, 4), 0);
  EXPECT_EQ(calcOp("ge r0, x, y", 4, 4), 1);
  EXPECT_EQ(calcOp("eq r0, x, y", 4, 4), 1);
  EXPECT_EQ(calcOp("and r0, x, y", 1, 0), 0);
  EXPECT_EQ(calcOp("and r0, x, y", 1, -1), 1);
  EXPECT_EQ(calcOp("or r0, x, y", 0, 2), 1);
  EXPECT_EQ(calcOp("or r0, x, y", 0, 0), 0);
  EXPECT_EQ(calcOp("cmov r0, x, y", 1, 4), 4);
  EXPECT_EQ(calcOp("cmov r0, x, y", 0, 4), 7);
  EXPECT_EQ(calcOp("curve r0, x, c", 100), 200);
  EXPECT_EQ(calcOp("curve r0, x, e", 100), 201);
  // two operands
  EXPECT_EQ(calcOp("sub r0, x", 3), 4);
}

// These read and write r0, which is 7
TEST(MixerProgram, InstructionsThatReadTheirDestination)
{
  EXPECT_EQ(calcOp("mla r0, x, y", 3, 4), 19);

  EXPECT_EQ(calcOp("slew r0, x, y", 20, 4), 11);
  EXPECT_EQ(calcOp("slew r0, x, y", -20, 4), 3);
  EXPECT_EQ(calcOp("slew r0, x, y", -20, -4), 3);
  EXPECT_EQ(calcOp("slew r0, x, y", 10, 4), 10);
  EXPECT_EQ(calcOp("slew r0, x, y", 5, 4), 5);
  EXPECT_EQ(calcOp("slew r0, x, y", 20, 0), 7);
  // arrives exactly, where 7 + (0.1 - 7) is not 0.1
  EXPECT_EQ(calcOp("slew r0, x, y", 0.1f, 10), 0.1f);

  EXPECT_EQ(calcOp("ramp r0, x, y", 5, 4), 0.5f);
  EXPECT_EQ(calcOp("ramp r0, x, y", 7, 4), 0);
  EXPECT_EQ(calcOp("ramp r0, x, y", 8, 4), 0);
  EXPECT_EQ(calcOp("ramp r0, x, y", 3, 4), 1);
  EXPECT_EQ(calcOp("ramp r0, x, y", 2, 4), 1);
  // falling: 1 at x - 4, and 0 at x
  EXPECT_EQ(calcOp("ramp r0, x, y", 8, -4), 0.25f);
  EXPECT_EQ(calcOp("ramp r0, x, y", 6, -4), 0);
  EXPECT_EQ(calcOp("ramp r0, x, y", 12, -4), 1);
  // without a duration, a step behind x
  EXPECT_EQ(calcOp("ramp r0, x, y", 6.9f, 0), 1);
  EXPECT_EQ(calcOp("ramp r0, x, y", 7, 0), 0);
  EXPECT_EQ(calcOp("ramp r0, x, y", 7.1f, 0), 0);

  EXPECT_EQ(calcOp("lerp r0, x, y", 3, 4), 10);  // not limited
  EXPECT_EQ(calcOp("mov r0, 0.25\nlerp r0, x, y", -2, 2), -1);
  // exact at both ends, also with values of different size
  for (float a : {-1.0f, 0.1f, 1e-8f, 12345.678f, 1e20f}) {
    for (float b : {1.0f, -0.3f, 3e-7f, 0.0f, -1e20f}) {
      EXPECT_EQ(calcOp("mov r0, 0\nlerp r0, x, y", a, b), a);
      EXPECT_EQ(calcOp("mov r0, 1\nlerp r0, x, y", a, b), b);
    }
  }
}

TEST(MixerProgram, Sine)
{
  for (int i = -1000; i <= 1000; i++) {
    const float x = i * 0.9f;
    EXPECT_NEAR(calcOp("sin r0, x", x), sin((double)x * M_PI / 180), 0.0002)
        << x;
  }
}

TEST(MixerProgram, NoErrorsAtRunTime)
{
  EXPECT_EQ(calcOp("div r0, x, y", 3, 0), 0);
  EXPECT_EQ(calcOp("div r0, x, y", 0, 0), 0);
  EXPECT_EQ(calcOp("sqrt r0, x", -1), 0);
  EXPECT_EQ(calcOp("mul r0, x, y", 1e30f, 1e30f), 0);
  EXPECT_EQ(calcOp("div r0, x, y", 1e30f, 1e-30f), 0);
  EXPECT_EQ(calcOp("sin r0, x", 1e30f), 0);
  EXPECT_EQ(calcOp("mla r0, x, y", 1e30f, 1e30f), 0);
  EXPECT_EQ(calcOp("lerp r0, x, y", 3e38f, -3e38f), 0);
  // the limits also work for a result that is too large
  EXPECT_EQ(calcOp("ramp r0, x, y", -1e30f, 1e-30f), 1);
  EXPECT_EQ(calcOp("ramp r0, x, y", 1e30f, 1e-30f), 0);
  EXPECT_EQ(calcOp("mov r0, x\nslew r0, y, 1", -3e38f, 3e38f), -3e38f);

  EXPECT_EQ(mixProgToSource(1e30f), INT16_MAX);
  EXPECT_EQ(mixProgToSource(-1e30f), -INT16_MAX);
  EXPECT_EQ(mixProgToSource(1), 1024);
  EXPECT_EQ(mixProgToSource(-1.5f / 1024), -2);
  EXPECT_EQ(mixProgToSource(0.4f / 1024), 0);
}

TEST(MixerProgram, Slew)
{
  Assembled as(example("slew"));
  ASSERT_TRUE(as.ok()) << as.error();
  EXPECT_EQ(as.prog.codeCount, 4);
  EXPECT_STREQ(as.result.name.c_str(), "slew");
  EXPECT_STREQ(as.result.inputs[0].c_str(), "src");
  EXPECT_STREQ(as.result.params[0].c_str(), "rate");
  EXPECT_STREQ(as.result.outputs[0].c_str(), "value");

  MixProgInstance inst;
  const float rate = 1000;
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, &rate));
  auto slew = [&](float src, float dt, bool commit = true) {
    float value = NAN;
    run(&inst, &src, dt, commit, &value);
    return value;
  };
  EXPECT_FLOAT_EQ(slew(100, 0.01f), 100);  // no slew at the start
  EXPECT_FLOAT_EQ(slew(200, 0.01f), 110);
  EXPECT_FLOAT_EQ(slew(200, 0.002f), 112);
  EXPECT_FLOAT_EQ(slew(200, 5), 200);  // dt is limited to 0.1 s
  EXPECT_FLOAT_EQ(slew(-1000, 5), 100);
  EXPECT_FLOAT_EQ(slew(-1000, -1), 100);
  EXPECT_FLOAT_EQ(slew(-1000, NAN), 100);

  // another flight mode that is being faded out
  EXPECT_FLOAT_EQ(slew(-1000, 0.01f, false), 90);
  EXPECT_FLOAT_EQ(slew(-1000, 0.01f, false), 90);
  EXPECT_FLOAT_EQ(slew(1000, 0.01f), 110);
}

TEST(MixerProgram, FirstOnlyEndsWithACommit)
{
  Assembled as(example("slew"));
  ASSERT_TRUE(as.ok()) << as.error();
  MixProgInstance inst;
  const float rate = 1000;
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, &rate));
  float src = 500, value;
  run(&inst, &src, 0.01f, false, &value);
  EXPECT_FLOAT_EQ(value, 500);
  src = 100;
  run(&inst, &src, 0.01f, true, &value);
  EXPECT_FLOAT_EQ(value, 100);
}

TEST(MixerProgram, Hysteresis)
{
  Assembled as(example("hysteresis"));
  ASSERT_TRUE(as.ok()) << as.error();
  MixProgInstance inst;
  const float params[] = {500, 300};
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, params));
  const struct {
    float src, result;
  } steps[] = {{0, 0},   {400, 0}, {499, 0}, {500, 1}, {400, 1},
               {301, 1}, {300, 0}, {400, 0}, {600, 1}};
  for (const auto& step : steps) {
    float result;
    run(&inst, &step.src, 0.01f, true, &result);
    EXPECT_EQ(result, step.result) << step.src;
  }
}

TEST(MixerProgram, GearSequence)
{
  Assembled as(example("gear_doors"));
  ASSERT_TRUE(as.ok()) << as.error();
  MixProgInstance inst;
  const float params[] = {1, 2};
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, params));
  float out[2];
  auto move = [&](float down, float seconds) {
    for (int i = 0; i < lroundf(seconds * 100); i++)
      run(&inst, &down, 0.01f, true, out);
  };
  auto expect = [&](float doors, float gear) {
    EXPECT_NEAR(out[0], doors, 0.001);
    EXPECT_NEAR(out[1], gear, 0.001);
  };
  move(0, 0.01f);
  expect(-1, -1);
  move(1, 0.5f);  // doors half open
  expect(0, -1);
  move(1, 0.5f);
  expect(1, -1);
  move(1, 1);  // gear half way
  expect(1, 0);
  move(1, 1);
  expect(1, 1);
  move(1, 1);
  expect(-1, 1);
  move(1, 5);
  expect(-1, 1);

  // turning back while the gear moves
  move(0, 2);
  expect(1, 0);
  move(1, 0.5f);
  expect(1, 0.5f);
  move(0, 2.5f);
  expect(-1, -1);

  // starts in the position of the switch
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, params));
  move(1, 0.01f);
  expect(-1, 1);

  // a part that needs no time moves at once
  const float noGearTime[] = {1, 0};
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, noGearTime));
  move(0, 0.01f);
  expect(-1, -1);
  move(1, 0.98f);
  expect(0.96f, -1);
  move(1, 0.04f);
  expect(0.96f, 1);
  move(1, 1);
  expect(-1, 1);
  move(0, 2);
  expect(-1, -1);

  const float noDoorTime[] = {0, 1};
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, noDoorTime));
  move(0, 0.01f);
  expect(-1, -1);
  move(1, 0.5f);
  expect(1, 0);
  move(1, 0.6f);
  expect(-1, 1);
}

TEST(MixerProgram, WingMix)
{
  Assembled as(example("wing4"));
  ASSERT_TRUE(as.ok()) << as.error();
  MixProgInstance inst;
  // diff 50%, brake: ailerons up, flaps down
  const float params[] = {0.5f, 0.25f, 0.1f, 0.5f, -1};
  ASSERT_TRUE(mixProgInit(&inst, &as.prog, params));
  const struct {
    float in[3];
    float out[4];
  } tests[] = {
      {{0, 0, 0}, {0, 0, 0, 0}},
      {{1000, 0, 0}, {1000, -500, 100, -100}},
      {{-1000, 0, 0}, {-500, 1000, -100, 100}},
      {{0, -400, 0}, {-100, -100, -400, -400}},
      {{0, 0, 1000}, {500, 500, -1000, -1000}},
      {{1000, -400, 200}, {1000, -500, -500, -700}},
  };
  for (const auto& test : tests) {
    float out[4];
    run(&inst, test.in, 0.01f, true, out);
    for (int i = 0; i < 4; i++) EXPECT_NEAR(out[i], test.out[i], 0.01) << i;
  }
}

TEST(MixerProgram, TwoInstancesOfOneProgram)
{
  Assembled as(example("slew"));
  ASSERT_TRUE(as.ok()) << as.error();
  MixProgInstance a, b;
  const float rateA = 1000, rateB = 100;
  ASSERT_TRUE(mixProgInit(&a, &as.prog, &rateA));
  ASSERT_TRUE(mixProgInit(&b, &as.prog, &rateB));
  float va, vb;
  for (float src : {0.0f, 1000.0f}) {
    run(&a, &src, 0.01f, true, &va);
    run(&b, &src, 0.01f, true, &vb);
  }
  EXPECT_FLOAT_EQ(va, 10);
  EXPECT_FLOAT_EQ(vb, 1);

  const float bad = INFINITY;
  EXPECT_FALSE(mixProgInit(&a, &as.prog, &bad));
}

// ---- Assembler

#define HEAD                                                              \
  ".program t\n.hook source\n.in x\n.param p\n.state s\n.curve c\n.out " \
  "o\n"

TEST(MixerProgram, AssemblerErrors)
{
  const struct {
    const char* text;
    int line;
    const char* error;
  } tests[] = {
      {"", 0, ".hook is missing"},
      {".hook source\n", 1, ".program must be first"},
      {".program t\n.out o\nmov o, 1\n", 3, ".hook is missing"},
      {".program t\n.program u\n", 2, "a second .program"},
      {".program t\n.hook gui\n", 2, "expected: .hook"},
      {HEAD, 0, "no instruction"},
      {HEAD "mov o, x\n.in y\n", 9, "directive after an instruction"},
      {HEAD ".in x\n", 8, "already used"},
      {HEAD ".in c\n", 8, "already used"},
      {HEAD ".in dt\n", 8, "already used"},
      {HEAD ".in r1\n", 8, "not a valid name"},
      {HEAD ".in r16\n", 8, "not a valid name"},
      {HEAD ".in Upper\n", 8, "not a valid name"},
      {HEAD ".in a123456789012345\n", 8, "not a valid name"},
      {HEAD ".in a, b, d, e, f, g, h, i\n", 8, "too many: i"},
      {HEAD ".in\n", 8, "a name is missing"},
      {HEAD ".in a b\n", 8, "expected: a, b"},
      {HEAD ".in a,, b\n", 8, "expected: a, b"},
      {HEAD ".in a,\n", 8, "expected: a, b"},
      {HEAD ".const k, 1\n", 8, "comma"},
      {HEAD ".const k inf\n", 8, "expected: .const"},
      {HEAD ".const k 1e5\n", 8, "expected: .const"},
      {HEAD ".other\n", 8, "unknown directive"},
      {HEAD "jmp x\n", 8, "unknown instruction"},
      {HEAD "mov o, y\n", 8, "unknown: y"},
      {HEAD "mov o, r16\n", 8, "unknown: r16"},
      {HEAD "mov x, 1\n", 8, "read only"},
      {HEAD "mov 1, x\n", 8, "read only"},
      {HEAD "mov r0\n", 8, "expected 2"},
      {HEAD "mov r0, x, x\n", 8, "expected 2"},
      {HEAD "cmov s, x\n", 8, "expected 3"},
      {HEAD "mla s, x\n", 8, "expected 3"},
      {HEAD "lerp s, x\n", 8, "expected 3"},
      {HEAD "ramp s, x\n", 8, "expected 3"},
      {HEAD "slew s, x\n", 8, "expected 3"},
      {HEAD "curve o, x, x\n", 8, "not a curve"},
      {HEAD "\n; comment\nmov o, r0\n", 10, "read before"},
      {HEAD "mov r0, o\n", 8, "read before"},
      {HEAD "add r0, x\n", 8, "read before"},
      {HEAD "cmov r0, x, x\n", 8, "read before"},
      {HEAD "mla r0, x, x\n", 8, "read before"},
      {HEAD "lerp r0, x, x\n", 8, "read before"},
      {HEAD "ramp r0, x, x\n", 8, "read before"},
      {HEAD "slew r0, x, x\n", 8, "read before"},
      {HEAD "mov r0, x\n", 0, "never written"},
      {".program t\n.hook switch\n.out a, b\nmov a, 1\nmov b, 1\n", 0,
       "too many"},
  };
  for (const auto& test : tests) {
    const MixAsmResult result = mixAsm(test.text);
    EXPECT_EQ(result.line, test.line) << test.text;
    EXPECT_NE(result.error.find(test.error), std::string::npos)
        << test.text << result.error;
    EXPECT_TRUE(result.image.empty());
  }
}

TEST(MixerProgram, AssemblerFormat)
{
  Assembled as(
      ".program t ; name\r\n\t.hook\tsource\r\n.in x,y , z\n.out o\n"
      ".const c -.5\n  add r14,x ,c;no space\n  mul o, r14, -0.5");
  ASSERT_TRUE(as.ok()) << as.error();
  EXPECT_EQ(as.prog.inputCount, 3);
  // the number in the instruction does not need another constant
  EXPECT_EQ(as.prog.constCount, 1);
  EXPECT_EQ(as.prog.codeCount, 2);
}

TEST(MixerProgram, AssemblerLimits)
{
  std::string text = HEAD;
  for (int i = 0; i < MIXPROG_MAX_CODE; i++) text += "mov o, x\n";
  EXPECT_TRUE(Assembled(text).ok());
  text += "mov o, x\n";
  EXPECT_FALSE(Assembled(text).ok());

  text = HEAD;
  for (int i = 0; i < MIXPROG_MAX_CONSTS; i++)
    text += "mov o, " + std::to_string(i) + "\n";
  EXPECT_TRUE(Assembled(text).ok());
  text += "mov o, 1000\n";
  EXPECT_FALSE(Assembled(text).ok());
}

// ---- Public format

// If this test fails, the format has changed, and the programs of the users do
// not work any more. Do not adapt the bytes.
TEST(MixerProgram, FormatNeverChanges)
{
  const Assembled as(R"(
.program all
.hook source
.in i0, i1
.param p0, p1
.state s0, s1
.curve c0, c1
.out o0, o1
.const half 0.5
mov r15, i1
neg r0, p1
abs s1, half
not o1, dt
sqrt r1, first
sin r1, o1
add o0, r0, r15
sub r1, s0, s1
mul r1, i0, p0
div r1, r1, r1
min r1, r1, r1
max r1, r1, r1
clamp r1, r1, r1
gt r1, r1, r1
ge r1, r1, r1
eq r1, r1, r1
and r1, r1, r1
or r1, r1, r1
cmov r1, r1, r1
curve r1, i0, c1
mla r1, i0, p0
lerp r1, r1, r1
ramp s0, r1, r1
slew o0, r1, r1
)");
  ASSERT_TRUE(as.ok()) << as.error();
  const std::vector<uint8_t> expected = {
      1, 1, 24, 0, 1, 2, 2, 2, 2, 2, 0, 0,  // header
      0x00, 0x00, 0x00, 0x3F,               // 0.5
      0x01, 0x0F, 0x61, 0x00,               // mov
      0x02, 0x00, 0x81, 0x00,               // neg
      0x03, 0x21, 0xC0, 0x00,               // abs
      0x04, 0x41, 0xA0, 0x00,               // not
      0x05, 0x01, 0xA1, 0x00,               // sqrt
      0x06, 0x01, 0x41, 0x00,               // sin
      0x40, 0x40, 0x00, 0x0F,               // add
      0x41, 0x01, 0x20, 0x21,               // sub
      0x42, 0x01, 0x60, 0x80,               // mul
      0x43, 0x01, 0x01, 0x01,               // div
      0x44, 0x01, 0x01, 0x01,               // min
      0x45, 0x01, 0x01, 0x01,               // max
      0x46, 0x01, 0x01, 0x01,               // clamp
      0x47, 0x01, 0x01, 0x01,               // gt
      0x48, 0x01, 0x01, 0x01,               // ge
      0x49, 0x01, 0x01, 0x01,               // eq
      0x4A, 0x01, 0x01, 0x01,               // and
      0x4B, 0x01, 0x01, 0x01,               // or
      0x4C, 0x01, 0x01, 0x01,               // cmov
      0x80, 0x01, 0x60, 0x01,               // curve
      0x4D, 0x01, 0x60, 0x80,               // mla
      0x4E, 0x01, 0x01, 0x01,               // lerp
      0x4F, 0x20, 0x01, 0x01,               // ramp
      0x50, 0x40, 0x01, 0x01,               // slew
  };
  EXPECT_EQ(as.result.image, expected);
}

TEST(MixerProgram, Load)
{
  const Assembled good(example("swash120"));
  ASSERT_TRUE(good.ok()) << good.error();
  typedef std::vector<uint8_t> Bytes;
  const size_t code =
      sizeof(MixProgHeader) + good.prog.constCount * sizeof(float);

  auto load = [&](void (*change)(Bytes&, size_t), uint16_t expectedPos = 0) {
    Bytes image = good.result.image;
    change(image, code);
    MixProg prog;
    uint16_t pos = 0xFFFF;
    const MixProgError error =
        mixProgLoad(image.data(), image.size(), &prog, &pos);
    EXPECT_EQ(pos, expectedPos);
    return error;
  };
#define CHANGE(x) [](Bytes& image, size_t code) { (void)code; x; }
  EXPECT_EQ(load(CHANGE()), MIXPROG_OK);
  EXPECT_EQ(load(CHANGE(image.clear())), MIXPROG_ERR_SIZE);
  EXPECT_EQ(load(CHANGE(image.resize(5))), MIXPROG_ERR_SIZE);
  EXPECT_EQ(load(CHANGE(image.pop_back())), MIXPROG_ERR_SIZE);
  EXPECT_EQ(load(CHANGE(image.push_back(0))), MIXPROG_ERR_SIZE);
  EXPECT_EQ(load(CHANGE(image[0] = 0)), MIXPROG_ERR_VERSION);
  EXPECT_EQ(load(CHANGE(image[0]++)), MIXPROG_ERR_VERSION);
  EXPECT_EQ(load(CHANGE(image[0]++; image.resize(1))), MIXPROG_ERR_VERSION);
  EXPECT_EQ(load(CHANGE(image[1] = 0)), MIXPROG_ERR_HOOK);
  EXPECT_EQ(load(CHANGE(image[1] = 3)), MIXPROG_ERR_HOOK);
  EXPECT_EQ(load(CHANGE(image[1] = MIXPROG_HOOK_SWITCH)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[2] = 0)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[3] = 1)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[4] = 33)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[5] = 9)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[6] = 9)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[6] = 0)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[7] = 9)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[8] = 17)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[9] = 5)), MIXPROG_ERR_COUNT);
  EXPECT_EQ(load(CHANGE(image[10] = 1)), MIXPROG_ERR_RESERVED);
  EXPECT_EQ(load(CHANGE(image[11] = 1)), MIXPROG_ERR_RESERVED);
  EXPECT_EQ(load(CHANGE(image[14] = image[15] = 0xFF)), MIXPROG_ERR_CONST);
  // op, d, a, b of the instruction 3: div r0, ring, r0
  EXPECT_EQ(load(CHANGE(image[code + 12] = 0), 3), MIXPROG_ERR_OP);
  EXPECT_EQ(load(CHANGE(image[code + 12] = MIXPROG_SLEW + 1), 3),
            MIXPROG_ERR_OP);
  EXPECT_EQ(load(CHANGE(image[code + 12] = MIXPROG_CURVE), 3),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 13] = 0x10), 3), MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 13] = MIXPROG_INPUT), 3),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 14] = MIXPROG_INPUT + 5), 3),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 14] = MIXPROG_STATE), 3),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 14] = MIXPROG_FIRST + 1), 3),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 14] = 0xE0), 3), MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 15] = MIXPROG_CONST + 9), 3),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 15] = 9), 3), MIXPROG_ERR_NOT_SET);
  // instruction 1: mla r0, ail, ail also reads r0
  EXPECT_EQ(load(CHANGE(image[code + 5] = 9), 1), MIXPROG_ERR_NOT_SET);
  // instruction 2: sqrt r0, r0 has only one operand
  EXPECT_EQ(load(CHANGE(image[code + 11] = 1), 2), MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[2]--; image.resize(image.size() - 4))),
            MIXPROG_ERR_OUTPUT);
#undef CHANGE
}

// A program in the firmware is a constant, without an assembler
TEST(MixerProgram, BuiltInImage)
{
  static constexpr MixProgImage<1, 5> image = {
      {MIXPROG_VERSION, MIXPROG_HOOK_SWITCH, 5, 1, 1, 1, 1, 0, 0, {0, 0}},
      {0.5f},
      {{MIXPROG_GE, MIXPROG_REG + 0, MIXPROG_INPUT + 0, MIXPROG_CONST + 0},
       {MIXPROG_GT, MIXPROG_REG + 1, MIXPROG_INPUT + 0, MIXPROG_CONST + 0},
       {MIXPROG_AND, MIXPROG_REG + 1, MIXPROG_REG + 1, MIXPROG_STATE + 0},
       {MIXPROG_OR, MIXPROG_STATE + 0, MIXPROG_REG + 0, MIXPROG_REG + 1},
       {MIXPROG_MOV, MIXPROG_OUTPUT + 0, MIXPROG_STATE + 0, 0}}};
  const Assembled as(R"(
.program t
.hook switch
.in src
.state active
.out result
ge r0, src, 0.5
gt r1, src, 0.5
and r1, active
or active, r0, r1
mov result, active
)");
  ASSERT_TRUE(as.ok()) << as.error();
  ASSERT_EQ(as.result.image.size(), sizeof(image));
  EXPECT_EQ(memcmp(as.result.image.data(), &image, sizeof(image)), 0);
}

// A page with a free number of steps repeats some instructions with other
// constants. Here: one output that moves by "delta" from "start" on.
TEST(MixerProgram, StepsFromSnippets)
{
  const struct {
    float start, duration, delta;
  } steps[] = {{0, 1, 0.5f}, {2, 0.5f, 0.5f},  {3, 1, -1}, {4, 1, 0.25f},
               {5, 1, 0.5f}, {6, 1, 0.25f}, {7, 1, -1}, {8, 0, 0.5f},
               {8.5f, 1, 0.25f}, {9, 0.5f, -0.5f}};
  constexpr uint8_t count = DIM(steps);
  constexpr uint8_t snippetSize = 3;
  static const MixProgInsn snippet[snippetSize] = {
      {MIXPROG_MOV, MIXPROG_REG, MIXPROG_STATE, 0},
      {MIXPROG_RAMP, MIXPROG_REG, MIXPROG_CONST, MIXPROG_CONST + 1},
      {MIXPROG_MLA, MIXPROG_OUTPUT, MIXPROG_REG, MIXPROG_CONST + 2}};

  constexpr uint8_t zero = 3 * count;  // the constant behind the steps
  MixProgImage<zero + 1, 2 + count * snippetSize> image = {};
  image.header.version = MIXPROG_VERSION;
  image.header.hook = MIXPROG_HOOK_SOURCE;
  image.header.codeCount = DIM(image.instructions);
  image.header.constCount = zero + 1;
  image.header.stateCount = 1;
  image.header.outputCount = 1;
  image.constants[zero] = 0;
  image.instructions[0] = {MIXPROG_ADD, MIXPROG_STATE, MIXPROG_STATE,
                           MIXPROG_DT};
  image.instructions[1] = {MIXPROG_MOV, MIXPROG_OUTPUT, MIXPROG_CONST + zero, 0};
  for (uint8_t i = 0; i < count; i++) {
    image.constants[3 * i] = steps[i].start;
    image.constants[3 * i + 1] = steps[i].duration;
    image.constants[3 * i + 2] = steps[i].delta;
    MixProgInsn* insn = &image.instructions[2 + i * snippetSize];
    memcpy(insn, snippet, sizeof(snippet));
    insn[1].a += 3 * i;
    insn[1].b += 3 * i;
    insn[2].b += 3 * i;
  }
  MixProg prog;
  ASSERT_EQ(mixProgLoad(&image, sizeof(image), &prog, nullptr), MIXPROG_OK);
  MixProgInstance inst;
  ASSERT_TRUE(mixProgInit(&inst, &prog, nullptr));
  float output = NAN;
  for (int i = 1; i <= 1000; i++) {
    run(&inst, nullptr, 0.01f, true, &output);
    if (i == 800) continue;  // the step at 8 s, before or after it
    float expected = 0;
    for (const auto& step : steps) {
      const float time = i * 0.01f - step.start;
      const float pos = step.duration ? time / step.duration : time > 0;
      expected += limit(0.0f, pos, 1.0f) * step.delta;
    }
    ASSERT_NEAR(output, expected, 0.001) << i;
  }
}

// Whatever is accepted must run without an access outside of the arrays and
// give finite outputs
TEST(MixerProgram, RandomImages)
{
  uint32_t seed = 1;
  auto rnd = [&](uint32_t n) {
    seed = seed * 1664525 + 1013904223;
    return (seed >> 8) % n;
  };
  auto rndFloat = [&]() {
    const float values[] = {0, 1, -1, 0.5f, 1024, -1024, 1e20f, -1e38f, 1e-30f};
    return values[rnd(DIM(values))];
  };
  const uint8_t ops[] = {
      MIXPROG_MOV, MIXPROG_NEG,   MIXPROG_ABS, MIXPROG_NOT,  MIXPROG_SQRT,
      MIXPROG_SIN, MIXPROG_ADD,   MIXPROG_SUB, MIXPROG_MUL,  MIXPROG_DIV,
      MIXPROG_MIN, MIXPROG_MAX,   MIXPROG_CLAMP, MIXPROG_GT, MIXPROG_GE,
      MIXPROG_EQ,  MIXPROG_AND,   MIXPROG_OR,  MIXPROG_CMOV, MIXPROG_CURVE,
      MIXPROG_MLA, MIXPROG_LERP,  MIXPROG_RAMP, MIXPROG_SLEW, 0x07};
  // Mostly an operand that the program has
  auto operand = [&](const MixProgHeader& h) -> uint8_t {
    const uint8_t counts[] = {2, h.stateCount, h.outputCount, h.inputCount,
                              h.paramCount, 2, h.constCount};
    const uint8_t kind = rnd(DIM(counts));
    if (!rnd(50) || !counts[kind]) return rnd(256);
    return kind * 0x20 + rnd(counts[kind]);
  };
  int accepted = 0;
  for (int i = 0; i < 400000; i++) {
    MixProgImage<4, 6> image = {};
    image.header = {MIXPROG_VERSION, MIXPROG_HOOK_SOURCE, 6, 4,
                    (uint8_t)rnd(9), 1, (uint8_t)rnd(9), (uint8_t)rnd(17),
                    (uint8_t)rnd(5), {0, 0}};
    for (float& x : image.constants) x = rndFloat();
    for (MixProgInsn& insn : image.instructions) {
      insn.op = ops[rnd(DIM(ops))];
      insn.d = operand(image.header) & (rnd(50) ? 0x5F : 0xFF);
      insn.a = operand(image.header);
      if (insn.op >= MIXPROG_ADD) insn.b = operand(image.header);
      if (insn.op == MIXPROG_CURVE) insn.b = rnd(5);
    }
    image.instructions[5] = {MIXPROG_MOV, MIXPROG_OUTPUT,
                             image.instructions[4].d, 0};
    MixProg prog;
    if (mixProgLoad(&image, sizeof(image), &prog, nullptr)) continue;
    accepted++;

    float values[MIXPROG_MAX_INPUTS], params[MIXPROG_MAX_PARAMS];
    for (float& x : values) x = rndFloat();
    for (float& x : params) x = rndFloat();
    MixProgInstance inst;
    ASSERT_TRUE(mixProgInit(&inst, &prog, params));
    for (int n = 0; n < 3; n++) {
      float factor = 1e10f, outputs[2] = {NAN, 1234};
      const MixProgInputs in = {values, 0.01f, curveTimesCtx, &factor};
      mixProgRun(&inst, &in, true, outputs);
      ASSERT_TRUE(isfinite(outputs[0]));
      ASSERT_EQ(outputs[1], 1234);
      for (float x : inst.state) ASSERT_TRUE(isfinite(x));
    }
  }
  EXPECT_GT(accepted, 5000);
}

// ---- Heli swash mixing

struct SwashInputs {
  int ele, ail, col;                // -1024 to 1024
  int ring;                         // %, 0: off
  int eleWeight, ailWeight, colWeight;  // %
  int eleTrim, ailTrim;             // raw, after the ring
};

// The geometry, without rounding
static void swashExact(uint8_t type, const SwashInputs& in, double* cyc)
{
  double ele = in.ele, ail = in.ail;
  const double length = sqrt(ele * ele + ail * ail);
  const double ring = in.ring * 10.24;
  if (in.ring && length > ring) {
    ele *= ring / length;
    ail *= ring / length;
  }
  ele = (ele + in.eleTrim) * in.eleWeight / 100.0;
  ail = (ail + in.ailTrim) * in.ailWeight / 100.0;
  const double col = in.col * in.colWeight / 100.0;
  const double sin60 = sin(M_PI / 3);
  switch (type) {
    case SWASH_TYPE_120:
      cyc[0] = col - ele;
      cyc[1] = col + ele / 2 + ail * sin60;
      cyc[2] = col + ele / 2 - ail * sin60;
      break;
    case SWASH_TYPE_120X:
      cyc[0] = col - ail;
      cyc[1] = col + ail / 2 + ele * sin60;
      cyc[2] = col + ail / 2 - ele * sin60;
      break;
    case SWASH_TYPE_140:
      cyc[0] = col - ele;
      cyc[1] = col + ele + ail;
      cyc[2] = col + ele - ail;
      break;
    case SWASH_TYPE_90:
      cyc[0] = col - ele;
      cyc[1] = col + ail;
      cyc[2] = col - ail;
      break;
  }
}

#if !defined(SURFACE_RADIO)
enum { ELE_STICK = 1, THR_STICK, AIL_STICK };

static void setStick(uint8_t stick, int value)
{
  anaSetFiltered(inputMappingConvertMode(stick), value);
}
#endif

#if defined(HELI) && !defined(SURFACE_RADIO)
extern int getSourceTrimValue(int source, int stickValue);

class HeliSwash : public EdgeTxTest
{
 protected:
  void SetUp() override
  {
    EdgeTxTest::SetUp();
    g_model.swashR.collectiveSource = MIXSRC_FIRST_STICK + THR_STICK;
    g_model.swashR.elevatorSource = MIXSRC_FIRST_STICK + ELE_STICK;
    g_model.swashR.aileronSource = MIXSRC_FIRST_STICK + AIL_STICK;
    g_model.swashR.collectiveWeight = 100;
    g_model.swashR.elevatorWeight = 100;
    g_model.swashR.aileronWeight = 100;
  }
};

// The programs in the mixer against the exact geometry
TEST_F(HeliSwash, AllTypes)
{
  uint32_t seed = 1;
  auto rnd = [&](int from, int to) {
    seed = seed * 1664525 + 1013904223;
    return from + (int)((seed >> 8) % (to - from + 1));
  };
  for (uint8_t type : {SWASH_TYPE_120, SWASH_TYPE_120X, SWASH_TYPE_140,
                       SWASH_TYPE_90}) {
    double maxError = 0;
    bool hasTrim = false;
    for (int i = 0; i < 20000; i++) {
      setTrimValue(0, ELE_STICK, rnd(-125, 125));
      setTrimValue(0, AIL_STICK, rnd(-125, 125));
      evalTrims();  // for getSourceTrimValue()
      const SwashInputs in = {
          rnd(-1024, 1024), rnd(-1024, 1024), rnd(-1024, 1024),
          rnd(0, 1) ? rnd(1, 100) : 0,
          rnd(-100, 100), rnd(-100, 100), rnd(-100, 100),
          getSourceTrimValue(g_model.swashR.elevatorSource, 0),
          getSourceTrimValue(g_model.swashR.aileronSource, 0)};
      hasTrim |= in.eleTrim && in.ailTrim;
      double exact[3];
      swashExact(type, in, exact);

      g_model.swashR.type = type;
      g_model.swashR.value = in.ring;
      g_model.swashR.elevatorWeight = in.eleWeight;
      g_model.swashR.aileronWeight = in.ailWeight;
      g_model.swashR.collectiveWeight = in.colWeight;
      setStick(THR_STICK, in.col);
      setStick(ELE_STICK, in.ele);
      setStick(AIL_STICK, in.ail);
      evalFlightModeMixes(e_perout_mode_normal, 0);
      for (int c = 0; c < 3; c++)
        maxError = max(
            maxError, fabs(getValue(MIXSRC_FIRST_HELI + c) - exact[c]));
    }
    EXPECT_TRUE(hasTrim);
    // only the rounding of the result to an integer
    EXPECT_LT(maxError, 0.501) << (int)type;
  }
}

TEST_F(HeliSwash, FollowsTheSettings)
{
  setStick(THR_STICK, 0);
  setStick(ELE_STICK, 1024);
  setStick(AIL_STICK, 0);
  auto cyc1 = [&]() {
    evalFlightModeMixes(e_perout_mode_normal, 0);
    return (int)getValue(MIXSRC_FIRST_HELI);
  };
  g_model.swashR.type = SWASH_TYPE_90;
  EXPECT_EQ(cyc1(), -1024);
  g_model.swashR.elevatorWeight = -50;
  EXPECT_EQ(cyc1(), 512);
  g_model.swashR.value = 50;
  EXPECT_EQ(cyc1(), 256);
  g_model.swashR.type = SWASH_TYPE_120X;  // the first servo has no elevator
  EXPECT_EQ(cyc1(), 0);
  g_model.swashR.type = SWASH_TYPE_140;
  EXPECT_EQ(cyc1(), 256);
  g_model.swashR.type = SWASH_TYPE_NONE;
  EXPECT_EQ(cyc1(), 0);
  g_model.swashR.type = 200;  // damaged
  EXPECT_EQ(cyc1(), 0);
  g_model.swashR.type = SWASH_TYPE_140;
  EXPECT_EQ(cyc1(), 256);
  g_model.modelHeliDisabled = OVERRIDE_OFF;
  EXPECT_EQ(cyc1(), 0);
}
#endif

// ---- Programs of a model

static std::string readTestModel(const char* name)
{
  std::ifstream file(std::string(TESTS_PATH "/mixer_models/") + name);
  std::stringstream text;
  EXPECT_TRUE(file && text << file.rdbuf()) << name;
  return text.str();
}

class ModelPrograms : public EdgeTxTest
{
 protected:
  void TearDown() override
  {
    modelProgramsClear();
    EdgeTxTest::TearDown();
  }

  static uint16_t parse(const std::string& text)
  {
    return modelProgramsParse(text.c_str(), text.size());
  }

  // A model with its programs from mixer_models/
  static void load(const std::string& name)
  {
    const std::string text = readTestModel((name + ".yml").c_str());
    memset(&g_model, 0, sizeof(g_model));
    g_model.clearUserData();
    YamlTreeWalker tree;
    tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
    YamlParser parser;
    parser.init(YamlTreeWalker::get_parser_calls(), &tree);
    parser.parse(text.c_str(), text.size());
    ASSERT_EQ(parse(readTestModel((name + ".prg").c_str())), 0);
    flightReset(false);
    logicalSwitchesInit(false);
    while (!evalMixes(1)) {}
  }

  // One cycle of the mixer that starts us after the one before
  static void cycle(uint32_t us)
  {
    timeUs += us;
    modelProgramsSetTime(timeUs);
    static uint32_t rest = 0;
    rest += us;
    g_tmr10ms += rest / 10000;
    evalMixes(rest / 10000);
    rest %= 10000;
  }

  static uint32_t timeUs;
};

uint32_t ModelPrograms::timeUs = 0;

static const char slewProgram[] =
    "program: slew\n"
    "image: 0101040000010101010000004c20a160420080a0"
    "5020600001402000\n";

TEST_F(ModelPrograms, File)
{
  // an image can be in the file as mixprog prints it, but in one line
  const std::string slew = slewProgram;
  EXPECT_EQ(parse(""), 0);
  EXPECT_FALSE(modelProgramsHasOutput(0));
  EXPECT_EQ(parse(slew + "source: I0\nparam: 1"), 0);
  EXPECT_TRUE(modelProgramsHasOutput(0));
  EXPECT_FALSE(modelProgramsHasOutput(1));
  EXPECT_FALSE(modelProgramsHasOutput(MAX_PROGRAM_OUTPUTS));
  EXPECT_EQ(parse("# comment\r\n\r\n" + slew + "trim: !I0\r\nparam: -.5\r\n" +
                  slew + "switch: SA2\nparam: 1\n"),
            0);
  EXPECT_TRUE(modelProgramsHasOutput(MAX_PROGRAM_OUTPUTS));

  const struct {
    std::string text;
    int line;
  } errors[] = {
      {"param: 1\n", 1},
      {"program: x\n", 1},
      {"\nprogram: x\nimage: 01\n", 2},
      {"program: x\nimage: 0g\n", 2},
      {"program: x\nimage: 01\nimage: 01\n", 3},
      {"program: x\nother: 1\n", 2},
      {"program: x\nlongerkey: 1\n", 2},
      {"program: x\nno value\n", 2},
      {slew, 1},
      {slew + "source: I0\n" + slew, 1},
      {slew + "source: I0\nparam: 1\nparam: 2\n", 1},
      {slew + "source: I0\nparam: 1x\n", 4},
      {slew + "source: I0\nparam:\n", 4},
      {slew + "source: nothing\nparam: 1\n", 3},
      {slew + "source: I0\nparam: 1\ncurve: 1\n", 1},
      {slew + "source: I0\nparam: 1\ncurve: 0\n", 5},
      {"program: x\nimage: " + std::string(1000, '0') + "\n", 2},
      {"program: " + std::string(100, 'x') + "\n", 1},
  };
  for (const auto& test : errors) {
    EXPECT_EQ(parse(test.text), test.line) << test.text;
    EXPECT_FALSE(modelProgramsHasOutput(0));
  }

  std::string five;
  for (int i = 0; i < 5; i++) five += slew + "source: I0\nparam: 1\n";
  EXPECT_EQ(parse(five), 17);
}

TEST_F(ModelPrograms, SourceInYaml)
{
  EXPECT_EQ(yamlParseSource("prg(0,0)", 8), MIXSRC_FIRST_PROGRAM);
  EXPECT_EQ(yamlParseSource("prg(3,7)", 8), MIXSRC_LAST_PROGRAM);
  EXPECT_EQ(yamlParseSource("!prg(1,2)", 9), -(MIXSRC_FIRST_PROGRAM + 10));
  for (const char* wrong : {"prg(4,0)", "prg(0,8)", "prg(1)", "prg("})
    EXPECT_EQ(yamlParseSource(wrong, strlen(wrong)), 0) << wrong;

  // as the radio writes it
  g_model.mixData[0].srcRaw = MIXSRC_FIRST_PROGRAM + 10;
  g_model.mixData[0].weight = 100;
  std::string text;
  YamlTreeWalker tree;
  tree.reset(get_modeldata_nodes(), (uint8_t*)&g_model);
  ASSERT_TRUE(tree.generate(
      [](void* opaque, const char* str, size_t len) {
        ((std::string*)opaque)->append(str, len);
        return true;
      },
      &text));
  EXPECT_NE(text.find("srcRaw: \"prg(1,2)\""), std::string::npos);
}

TEST_F(ModelPrograms, Units)
{
  // passes its input on
  const Assembled as(".program t\n.hook source\n.in x\n.out o\nmov o, x\n");
  ASSERT_TRUE(as.ok());
  std::string text = "program: t\nimage: ";
  char hex[3];
  for (uint8_t byte : as.result.image) {
    snprintf(hex, sizeof(hex), "%02x", byte);
    text += hex;
  }
  auto value = [&](const char* input) {
    EXPECT_EQ(parse(text + "\n" + input), 0) << input;
    evalFlightModeMixes(e_perout_mode_normal, 1);
    return (int)getValue(MIXSRC_FIRST_PROGRAM);
  };
  EXPECT_EQ(value("source: MAX"), 1024);
  EXPECT_EQ(value("source: !MAX"), -1024);
#if defined(GVARS)
  g_model.flightModeData[0].gvars[1] = 25;  // percent
  EXPECT_EQ(value("source: gv(1)"), 256);
  g_model.gvars[1].prec = 1;
  EXPECT_EQ(value("source: gv(1)"), 26);  // 2.5%
#endif
  g_model.telemetrySensors[0].prec = 1;
  telemetryItems[0].value = 123;  // 12.3
  EXPECT_EQ(value("source: tele(0)"), 12595);
  telemetryItems[0].value = 0;
  EXPECT_EQ(value("switch: ON"), 1024);
  EXPECT_EQ(value("switch: !ON"), 0);
  EXPECT_EQ(getSourceString(MIXSRC_FIRST_PROGRAM + 9), std::string("PRG2.2"));
}

#if !defined(SURFACE_RADIO)
// Four servos, and a landing gear with doors: SA2 is gear down, SB2 is the
// flight mode Landing with 1 s fades
TEST_F(ModelPrograms, PlaneWithGear)
{
  const std::string programs = readTestModel("plane_gear.prg");
  std::string image;
  char hex[3];
  for (uint8_t byte : Assembled(example("gear_doors")).result.image) {
    snprintf(hex, sizeof(hex), "%02x", byte);
    image += hex;
  }
  EXPECT_NE(programs.find("image: " + image + "\n"), std::string::npos)
      << "plane_gear.prg does not have the image of gear_doors.mix";

  auto run = [](int ticks) {
    for (int i = 0; i < ticks; i++) cycle(10000);
  };
  auto expectGear = [](int doors, int gear) {
    EXPECT_NEAR(channelOutputs[4], doors, 2);
    EXPECT_NEAR(channelOutputs[5], gear, 2);
  };

  simuSetSwitch(0, -1);
  simuSetSwitch(1, -1);
  load("plane_gear");
  EXPECT_EQ(g_model.mixData[5].srcRaw, MIXSRC_FIRST_PROGRAM + 1);
  expectGear(-1024, -1024);

  // the four servos
  const uint8_t sticks[] = {AIL_STICK, ELE_STICK, THR_STICK, 0};
  for (int ch = 0; ch < 4; ch++) {
    setStick(sticks[ch], 300 + 100 * ch);
    run(1);
    EXPECT_NEAR(channelOutputs[ch], 300 + 100 * ch, 2) << ch;
    setStick(sticks[ch], 0);
  }

  simuSetSwitch(0, 1);  // gear down
  run(50);
  expectGear(0, -1024);
  run(50);
  expectGear(1024, -1024);
  run(100);
  expectGear(1024, 0);
  run(200);
  expectGear(-1024, 1024);
  run(100);
  expectGear(-1024, 1024);

  // the same speed while two flight modes are evaluated in each pass
  simuSetSwitch(0, -1);
  run(100);
  expectGear(1024, 1024);
  simuSetSwitch(1, 1);
  run(50);
  EXPECT_EQ(mixerCurrentFlightMode, 1);
  expectGear(1024, 512);
  run(50);
  expectGear(1024, 0);
  run(200);
  expectGear(-1024, -1024);

  // no movement when the model is loaded with the gear down
  simuSetSwitch(0, 1);
  load("plane_gear");
  expectGear(-1024, 1024);
  run(10);
  expectGear(-1024, 1024);

  simuSetSwitch(0, 0);
  simuSetSwitch(1, 0);
}

// The period of the mixer depends on the module, and changes with its feedback
TEST_F(ModelPrograms, MixerPeriod)
{
  const std::vector<std::vector<uint32_t>> periods = {
      {850},  {1250},  {4000}, {7000}, {11000},
      {20000}, {50000}, {3987, 4012, 4001, 3990}, {4000, 4000, 22000, 850}};
  for (const auto& list : periods) {
    simuSetSwitch(0, -1);
    simuSetSwitch(1, -1);
    timeUs = 0xffffffff - 700000;  // overflows while the doors move
    modelProgramsSetTime(timeUs);
    load("plane_gear");
    cycle(list[0]);
    simuSetSwitch(0, 1);

    // all passes move by the time that has passed, with no extra steps
    uint32_t elapsed = 0;
    for (size_t i = 0; elapsed < 1500000; i++) {
      const uint32_t us = list[i % list.size()];
      cycle(us);
      elapsed += us;
      const double t = elapsed * 1e-6;
      ASSERT_NEAR(channelOutputs[4], min(t * 2048 - 1024, 1024.0), 1.5)
          << list[0] << " " << t;
      ASSERT_NEAR(channelOutputs[5], max((t - 1) * 1024 - 1024, -1024.0), 1.5)
          << list[0] << " " << t;
    }

    // twice the speed with two evaluated flight modes would be visible here
    simuSetSwitch(1, 1);
    for (size_t i = 0; elapsed < 2500000; i++) {
      const uint32_t us = list[i % list.size()];
      cycle(us);
      elapsed += us;
      ASSERT_NEAR(channelOutputs[5], (elapsed * 1e-6 - 1) * 1024 - 1024, 1.5)
          << list[0];
    }
  }
  simuSetSwitch(0, 0);
  simuSetSwitch(1, 0);
}

#if defined(LUA_MODEL_SCRIPTS)
// The Lua scripts for the comparison on a radio do the same as the programs:
// programs are on the channels 1 to 10, scripts on 17 to 26
TEST_F(ModelPrograms, SameAsLua)
{
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "edgetx-gtest-mixer-lua";
  fs::remove_all(dir);
  fs::create_directories(dir / "SCRIPTS/MIXES");
  for (const char* name : {"gear", "slew", "wing4", "swash"}) {
    const std::string file = std::string(name) + ".lua";
    fs::copy_file(fs::path(TESTS_PATH "/../../../tools/mixprog/examples/lua") / file,
                  dir / "SCRIPTS/MIXES" / file);
  }
  simuFatfsSetPaths(dir.string().c_str(), nullptr);

  simuSetSwitch(0, -1);
  for (int i = 0; i < 4; i++) setStick(i, 0);
  load("lua_compare");
  EXPECT_EQ(g_model.scriptsData[0].inputs[0].source, MIXSRC_FIRST_SWITCH);
  EXPECT_EQ(g_model.scriptsData[3].inputs[4].source, MIXSRC_FIRST_INPUT + 2);

  const uint8_t oldState = luaState;
  if (!lsScripts) {
    luaInitMainState();
    luaInit();
  }
  LUA_LOAD_MODEL_SCRIPTS();
  // 10 ms: the scripts run once for each cycle
  auto run = [](int cycles) {
    for (int i = 0; i < cycles; i++) {
      luaTask(false);
      cycle(10000);
    }
  };
  auto expectSame = [](int tolerance, const char* where) {
    for (int ch = 0; ch < 10; ch++)
      EXPECT_NEAR(channelOutputs[ch], channelOutputs[16 + ch], tolerance)
          << where << ", channel " << ch + 1;
  };
  run(20);
  ASSERT_EQ(luaState, INTERPRETER_RUNNING);
  ASSERT_EQ(scriptInputsOutputs[3].outputsCount, 3);
  expectSame(2, "start");

  simuSetSwitch(0, 1);
  for (int i = 0; i < 9; i++) {
    run(50);
    expectSame(45, "sequence");  // Lua is up to 2 cycles late
  }
  const int sticks[][4] = {{1024, 0, 0, 0},      {0, 1024, 0, 0},
                           {0, 0, 1024, 0},      {0, 0, 0, 1024},
                           {-700, 600, 200, 100}, {900, -900, -1024, -300}};
  for (const auto& values : sticks) {
    for (int i = 0; i < 4; i++) setStick(i, values[i]);
    setTrimValue(0, 1, values[0] / 10);
    setTrimValue(0, 3, values[1] / 10);
    run(250);
    expectSame(2, "sticks");
    EXPECT_GE(std::count_if(channelOutputs + 16, channelOutputs + 26,
                            [](int16_t value) { return value != 0; }),
              5);
  }

  for (int i = 0; i < 4; i++) setStick(i, 0);
  simuSetSwitch(0, 0);
  memset(g_model.scriptsData, 0, sizeof(g_model.scriptsData));
  luaClose();
  luaState = oldState;
  simuFatfsSetPaths(TESTS_PATH, nullptr);
  fs::remove_all(dir);
}
#endif
#endif
