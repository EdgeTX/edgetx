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

#include <fstream>
#include <sstream>

#include "mixasm.h"
#include "location.h"
#include "mixer_program/mixer_program.h"

static std::string example(const char* name)
{
  std::ifstream file(std::string(TESTS_PATH "/../../../tools/mixprog/examples/") +
                     name + ".mix");
  std::stringstream text;
  EXPECT_TRUE(file && text << file.rdbuf()) << name;
  return text.str();
}

// The part of all swash types before the geometry: r1 is the elevator, r2 the
// aileron and r3 the collective
#define SWASH_BEGIN(name, consts)                \
  ".program " name "\n"                          \
  ".hook   source\n"                             \
  ".in     ele, ele_trim, ail, ail_trim, col\n"  \
  ".param  ring, w_ele, w_ail, w_col\n"          \
  ".out    cyc1, cyc2, cyc3\n" consts            \
  "    mul   r0, ele, ele\n"                     \
  "    mul   r1, ail, ail\n"                     \
  "    add   r0, r1\n"                           \
  "    sqrt  r0, r0\n"                           \
  "    div   r0, ring, r0\n"                     \
  "    min   r0, 1\n"                            \
  "    mul   r1, ele, r0\n"                      \
  "    add   r1, ele_trim\n"                     \
  "    mul   r1, w_ele\n"                        \
  "    mul   r2, ail, r0\n"                      \
  "    add   r2, ail_trim\n"                     \
  "    mul   r2, w_ail\n"                        \
  "    mul   r3, col, w_col\n"

static const char swash120Text[] =
    SWASH_BEGIN("swash120", ".const  sin60 0.8660254\n")
    R"(
    mul   r2, sin60
    sub   cyc1, r3, r1
    mul   r1, 0.5
    add   r3, r1
    add   cyc2, r3, r2
    sub   cyc3, r3, r2
)";

static const char swash120xText[] =
    SWASH_BEGIN("swash120x", ".const  sin60 0.8660254\n")
    R"(
    mul   r1, sin60
    sub   cyc1, r3, r2
    mul   r2, 0.5
    add   r3, r2
    add   cyc2, r3, r1
    sub   cyc3, r3, r1
)";

static const char swash140Text[] = SWASH_BEGIN("swash140", "") R"(
    sub   cyc1, r3, r1
    add   r3, r1
    add   cyc2, r3, r2
    sub   cyc3, r3, r2
)";

static const char swash90Text[] = SWASH_BEGIN("swash90", "") R"(
    sub   cyc1, r3, r1
    add   cyc2, r3, r2
    sub   cyc3, r3, r2
)";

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
  EXPECT_EQ(as.prog.codeCount, 6);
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
      {HEAD "curve o, x, x\n", 8, "not a curve"},
      {HEAD "\n; comment\nmov o, r0\n", 10, "read before"},
      {HEAD "mov r0, o\n", 8, "read before"},
      {HEAD "add r0, x\n", 8, "read before"},
      {HEAD "cmov r0, x, x\n", 8, "read before"},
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
)");
  ASSERT_TRUE(as.ok()) << as.error();
  const std::vector<uint8_t> expected = {
      1, 1, 20, 0, 1, 2, 2, 2, 2, 2, 0, 0,  // header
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
  };
  EXPECT_EQ(as.result.image, expected);
}

TEST(MixerProgram, Load)
{
  const Assembled good(swash120Text);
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
  // op, d, a, b of the instruction 2: add r0, r0, r1
  EXPECT_EQ(load(CHANGE(image[code + 8] = 0), 2), MIXPROG_ERR_OP);
  EXPECT_EQ(load(CHANGE(image[code + 8] = 0x4D), 2), MIXPROG_ERR_OP);
  EXPECT_EQ(load(CHANGE(image[code + 8] = MIXPROG_CURVE), 2),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 9] = 0x10), 2), MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 9] = MIXPROG_INPUT), 2),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 10] = MIXPROG_INPUT + 5), 2),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 10] = MIXPROG_STATE), 2),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 10] = MIXPROG_FIRST + 1), 2),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 10] = 0xE0), 2), MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 11] = MIXPROG_CONST + 9), 2),
            MIXPROG_ERR_OPERAND);
  EXPECT_EQ(load(CHANGE(image[code + 11] = 9), 2), MIXPROG_ERR_NOT_SET);
  // instruction 3: sqrt r0, r0 has only one operand
  EXPECT_EQ(load(CHANGE(image[code + 15] = 1), 3), MIXPROG_ERR_OPERAND);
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
               {5, 1, 0.5f}, {6, 1, 0.25f}, {7, 1, -1}, {8, 1, 0.5f}};
  constexpr uint8_t count = DIM(steps);
  constexpr uint8_t snippetSize = 6;
  static const MixProgInsn snippet[snippetSize] = {
      {MIXPROG_SUB, MIXPROG_REG + 1, MIXPROG_STATE, MIXPROG_CONST},
      {MIXPROG_DIV, MIXPROG_REG + 1, MIXPROG_REG + 1, MIXPROG_CONST + 1},
      {MIXPROG_MAX, MIXPROG_REG + 1, MIXPROG_REG + 1, MIXPROG_CONST + 24},
      {MIXPROG_MIN, MIXPROG_REG + 1, MIXPROG_REG + 1, MIXPROG_CONST + 25},
      {MIXPROG_MUL, MIXPROG_REG + 1, MIXPROG_REG + 1, MIXPROG_CONST + 2},
      {MIXPROG_ADD, MIXPROG_OUTPUT, MIXPROG_OUTPUT, MIXPROG_REG + 1}};

  MixProgImage<26, 2 + count * snippetSize> image = {};
  image.header.version = MIXPROG_VERSION;
  image.header.hook = MIXPROG_HOOK_SOURCE;
  image.header.codeCount = DIM(image.instructions);
  image.header.constCount = 26;
  image.header.stateCount = 1;
  image.header.outputCount = 1;
  image.constants[24] = 0;
  image.constants[25] = 1;
  image.instructions[0] = {MIXPROG_ADD, MIXPROG_STATE, MIXPROG_STATE,
                           MIXPROG_DT};
  image.instructions[1] = {MIXPROG_MOV, MIXPROG_OUTPUT, MIXPROG_CONST + 24, 0};
  for (uint8_t i = 0; i < count; i++) {
    image.constants[3 * i] = steps[i].start;
    image.constants[3 * i + 1] = steps[i].duration;
    image.constants[3 * i + 2] = steps[i].delta;
    MixProgInsn* insn = &image.instructions[2 + i * snippetSize];
    memcpy(insn, snippet, sizeof(snippet));
    insn[0].b += 3 * i;
    insn[1].b += 3 * i;
    insn[4].b += 3 * i;
  }
  MixProg prog;
  ASSERT_EQ(mixProgLoad(&image, sizeof(image), &prog, nullptr), MIXPROG_OK);
  MixProgInstance inst;
  ASSERT_TRUE(mixProgInit(&inst, &prog, nullptr));
  float output = NAN;
  for (int i = 1; i <= 1000; i++) {
    run(&inst, nullptr, 0.01f, true, &output);
    float expected = 0;
    for (const auto& step : steps)
      expected += limit(0.0f, (i * 0.01f - step.start) / step.duration, 1.0f) *
                  step.delta;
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
      0x07};
  // Mostly an operand that the program has
  auto operand = [&](const MixProgHeader& h) -> uint8_t {
    const uint8_t counts[] = {2, h.stateCount, h.outputCount, h.inputCount,
                              h.paramCount, 2, h.constCount};
    const uint8_t kind = rnd(DIM(counts));
    if (!rnd(50) || !counts[kind]) return rnd(256);
    return kind * 0x20 + rnd(counts[kind]);
  };
  int accepted = 0;
  for (int i = 0; i < 300000; i++) {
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

#if defined(HELI) && !defined(SURFACE_RADIO)
extern int getSourceTrimValue(int source, int stickValue);

enum { ELE_STICK = 1, THR_STICK, AIL_STICK };

class MixerProgramSwash : public EdgeTxTest {};

TEST_F(MixerProgramSwash, AllTypes)
{
  const struct {
    uint8_t type;
    const char* text;
  } types[] = {{SWASH_TYPE_120, swash120Text},
               {SWASH_TYPE_120X, swash120xText},
               {SWASH_TYPE_140, swash140Text},
               {SWASH_TYPE_90, swash90Text}};
  g_model.swashR.collectiveSource = MIXSRC_FIRST_STICK + THR_STICK;
  g_model.swashR.elevatorSource = MIXSRC_FIRST_STICK + ELE_STICK;
  g_model.swashR.aileronSource = MIXSRC_FIRST_STICK + AIL_STICK;

  uint32_t seed = 1;
  auto rnd = [&](int from, int to) {
    seed = seed * 1664525 + 1013904223;
    return from + (int)((seed >> 8) % (to - from + 1));
  };
  for (const auto& type : types) {
    const Assembled as(type.text);
    ASSERT_TRUE(as.ok()) << as.error();
    double maxProgram = 0, maxMixer = 0;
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
      swashExact(type.type, in, exact);

      const float params[] = {in.ring ? in.ring / 100.0f : 1e6f,
                              in.eleWeight / 100.0f, in.ailWeight / 100.0f,
                              in.colWeight / 100.0f};
      MixProgInstance inst;
      ASSERT_TRUE(mixProgInit(&inst, &as.prog, params));
      const float inputs[] = {in.ele / 1024.0f, in.eleTrim / 1024.0f,
                              in.ail / 1024.0f, in.ailTrim / 1024.0f,
                              in.col / 1024.0f};
      float cyc[3];
      run(&inst, inputs, 0.01f, true, cyc);

      // The code in the mixer
      g_model.swashR.type = type.type;
      g_model.swashR.value = in.ring;
      g_model.swashR.elevatorWeight = in.eleWeight;
      g_model.swashR.aileronWeight = in.ailWeight;
      g_model.swashR.collectiveWeight = in.colWeight;
      anaSetFiltered(inputMappingConvertMode(THR_STICK), in.col);
      anaSetFiltered(inputMappingConvertMode(ELE_STICK), in.ele);
      anaSetFiltered(inputMappingConvertMode(AIL_STICK), in.ail);
      evalFlightModeMixes(e_perout_mode_normal, 0);

      for (int c = 0; c < 3; c++) {
        maxProgram = max(maxProgram, fabs((double)cyc[c] * 1024 - exact[c]));
        const double mixer = getValue(MIXSRC_FIRST_HELI + c);
        maxMixer = max(maxMixer, fabs(mixer - exact[c]));
      }
    }
    printf("swash type %d: largest error of the program %.5f, of the mixer "
           "%.2f of 1024 (%d instructions)\n",
           type.type, maxProgram, maxMixer, as.prog.codeCount);
    EXPECT_TRUE(hasTrim);
    EXPECT_LT(maxProgram, 0.01);
    // Same directions and factors. The mixer cuts off after each step.
    EXPECT_LT(maxMixer, 6);
  }
}
#endif
