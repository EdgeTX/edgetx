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

// The language of mixer programs (tools/mixprog/mixlang.cpp)

#include "gtests.h"

#include <math.h>

#include <fstream>
#include <sstream>

#include "location.h"
#include "mixlang.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

static std::string example(const std::string& file)
{
  std::ifstream in(TESTS_PATH "/../../../tools/mixprog/examples/" + file);
  std::stringstream text;
  EXPECT_TRUE(in && text << in.rdbuf()) << file;
  return text.str();
}

static uint32_t seed;
static int rnd(int n)
{
  seed = seed * 1664525 + 1013904223;
  return (seed >> 8) % n;
}

struct Runner {
  MixLangResult result;
  MixProg prog;
  MixProgInstance inst;
  std::vector<float> outputs;

  explicit Runner(const std::string& text, std::vector<float> params = {}) :
      result(mixTranslate(text))
  {
    EXPECT_EQ(result.error, "") << result.line << "\n" << text;
    if (!result.error.empty()) return;
    EXPECT_EQ(mixProgLoad(result.image.data(), result.image.size(), &prog,
                          nullptr),
              MIXPROG_OK);
    params.resize(MIXPROG_MAX_PARAMS);
    EXPECT_TRUE(mixProgInit(&inst, &prog, params.data()));
    outputs.resize(prog.outputCount);
  }

  static float evalCurve(void*, uint8_t curve, float x) { return x + 10 * curve; }

  float run(const std::vector<float>& inputs = {}, float dt = 0.01f)
  {
    if (!result.error.empty()) return NAN;
    const MixProgInputs in = {inputs.data(), dt, evalCurve, nullptr};
    mixProgRun(&inst, &in, true, outputs.data());
    return outputs[0];
  }
};

// The examples in both languages do the same, and the compiler does not need
// more instructions
TEST(MixerLanguage, SameAsAssembler)
{
  const struct {
    const char* name;
    std::vector<float> params;
  } examples[] = {
      {"gear_doors", {0.3f, 0.5f}},
      {"hysteresis", {0.5f, -0.5f}},
      {"slew", {3}},
      {"swash120", {0.8f, 0.9f, -1, 0.7f}},
      {"wing4", {0.4f, 0.5f, 0.25f, 0.3f, -0.8f}},
  };
  seed = 1;
  for (const auto& e : examples) {
    Runner a(example(std::string(e.name) + ".mix"), e.params);
    Runner b(example(std::string(e.name) + ".mixl"), e.params);
    ASSERT_EQ(a.result.error + b.result.error, "");
    EXPECT_EQ(a.result.inputs, b.result.inputs);
    EXPECT_EQ(a.result.params, b.result.params);
    EXPECT_EQ(a.result.outputs, b.result.outputs);
    EXPECT_LE(b.prog.codeCount, a.prog.codeCount) << e.name;
    EXPECT_LE(b.prog.constCount, a.prog.constCount) << e.name;
    const bool isGear = e.params.size() == 2 && a.prog.outputCount == 2;
    std::vector<float> inputs(a.prog.inputCount);
    for (int i = 0; i < 5000; i++) {
      if (!rnd(isGear ? 100 : 10))
        for (float& x : inputs)
          x = isGear ? rnd(2) : (rnd(2049) - 1024) / 1024.0f;
      const float dt = rnd(50) * 0.001f;
      a.run(inputs, dt);
      b.run(inputs, dt);
      for (size_t o = 0; o < a.outputs.size(); o++)
        ASSERT_NEAR(a.outputs[o], b.outputs[o], 2e-5) << e.name << " " << i;
    }
  }
}

static float calc(const std::string& expression, std::vector<float> inputs = {})
{
  inputs.resize(4);
  return Runner("program t input x, y, c: switch, d: switch curve e, f\n"
                "output o = " + expression).run(inputs);
}

TEST(MixerLanguage, Expressions)
{
  EXPECT_EQ(calc("2 + 3 * 4 - 6 / 2"), 11);
  EXPECT_EQ(calc("-(2 - 3) * .5e1"), 5);
  EXPECT_EQ(calc("8 / 4 / 2 - 1 - 1"), -1);
  EXPECT_EQ(calc("x + y * 2", {1, 2}), 5);
  EXPECT_EQ(calc("math.max(x, y, 3)", {1, 2}), 3);
  EXPECT_EQ(calc("math.min(x, y, 3)", {1, 2}), 1);
  EXPECT_EQ(calc("math.abs(x) + math.sqrt(y)", {-1, 9}), 4);
  EXPECT_NEAR(calc("sindeg(x)", {30}), 0.5, 0.001);
  EXPECT_EQ(calc("clamp(x, -2, 2)", {-5}), -2);
  EXPECT_EQ(calc("clamp(x, 1, 2)", {-5}), 1);
  EXPECT_EQ(calc("clamp(x, y, 2)", {5, 1}), 2);
  EXPECT_EQ(calc("lerp(10, 20, x)", {0.5f}), 15);
  EXPECT_EQ(calc("ramp(x, 10, 4)", {11}), 0.25f);
  EXPECT_EQ(calc("slew(x, y, 2)", {11, 20}), 13);
  EXPECT_EQ(calc("e(x) + f(y)", {1, 2}), 13);
  EXPECT_EQ(calc("c and x or y", {5, 6, 1}), 5);
  EXPECT_EQ(calc("c and x or y", {5, 6, 0}), 6);
  // 0 is true in Lua, so this is not y
  EXPECT_EQ(calc("c and x or y", {0, 6, 1}), 0);
  EXPECT_EQ(calc("c and 1 or d and 2 or 3", {0, 0, 1, 1}), 1);
  EXPECT_EQ(calc("c and 1 or d and 2 or 3", {0, 0, 0, 1}), 2);
  EXPECT_EQ(calc("c and 1 or d and 2 or 3", {0, 0, 0, 0}), 3);
  EXPECT_EQ(calc("(x > y) and 1 or 0", {2, 1}), 1);
  EXPECT_EQ(calc("not (x ~= y) and 1 or 0", {2, 1}), 0);
}

TEST(MixerLanguage, Statements)
{
  // the states exchange their values, and a third one is the value before
  Runner swap(
      "program t input x\n"
      "state a = 1 state b = 2 state last\n"
      "local old = a  a = b  b = old\n"
      "output o = a  output p = b  output q = last  last = x\n");
  for (int i = 1; i < 6; i++) {
    swap.run({(float)i});
    EXPECT_EQ(swap.outputs, (i % 2 ? std::vector<float>{2, 1, i - 1.0f}
                                   : std::vector<float>{1, 2, i - 1.0f}));
  }

  Runner branches(
      "program t input x output o, p = 7\n"
      "--[[ a comment\n on two lines ]]\n"
      "if x > 2 then local y = x * 2; o = y elseif x > 1 then o = 20\n"
      "else o = 30 if x < 0 then p = x end end");
  EXPECT_EQ(branches.run({3}), 6);
  EXPECT_EQ(branches.run({1.5f}), 20);
  EXPECT_EQ(branches.run({-1}), 30);
  EXPECT_EQ(branches.outputs[1], -1);
  branches.run({0});
  EXPECT_EQ(branches.outputs[1], 7);

  const MixLangResult params = mixLang(
      "program t param a = -1.5 (-2 to 3), b = 4, c output o = a + b + c");
  ASSERT_EQ(params.error, "");
  EXPECT_TRUE(params.ranges[0].hasRange);
  EXPECT_EQ(params.ranges[0].value, -1.5f);
  EXPECT_EQ(params.ranges[0].min, -2);
  EXPECT_EQ(params.ranges[0].max, 3);
  EXPECT_TRUE(params.ranges[1].hasValue);
  EXPECT_FALSE(params.ranges[1].hasRange);
  EXPECT_FALSE(params.ranges[2].hasValue);
}

TEST(MixerLanguage, Errors)
{
#define START "program t\ninput x, c: switch\noutput o\n"
  const struct {
    const char* text;
    int line;
    const char* error;
  } tests[] = {
      {"", 1, "must be first"},
      {"input x", 1, "must be first"},
      {"program t", 1, "'output' is missing"},
      {"program t output o", 1, "not set"},
      {"program Big", 1, "small letters"},
      {"program t input r1", 1, "small letters"},
      {"program t input dt", 1, "already used"},
      {"program t input min", 1, "already used"},
      {"program t input a,b,d,e,f,g,h,i,j\noutput o = a", 1, "too many: j"},
      {"program t output o = 1 hook switch", 1, "before 'output'"},
      {"program t param p = 5 (1 to 2)", 1, "not in the range"},
      {START "o = 1\n\nwhile x do end", 6, "no loops"},
      {START "for i = 1, 2 do end", 4, "no loops"},
      {START "function f() end", 4, "no functions"},
      {START "local function f() end", 4, "no functions"},
      {START "local t = {}", 4, "no tables"},
      {START "local t = 'a'", 4, "no texts"},
      {START "o = y", 4, "unknown name: y"},
      {START "y = 1", 4, "unknown name: y"},
      {START "x = 1", 4, "cannot be changed"},
      {START "o = o + 1", 4, "no value yet"},
      {START "if c then o = 1 end", 4, "not set in all cases"},
      {START "if c then local y = 1 end o = y", 4, "unknown name"},
      {START "if c then state s end", 4, "inside of 'if'"},
      {START "if c then o = 1", 4, "expected 'end' at the end"},
      {START "if x then o = 1 end", 4, "every number is true"},
      {START "o = c", 4, "o is a number"},
      {START "o = c and x", 4, "also needs 'or"},
      {START "o = x or 1", 4, "always true"},
      {START "o = x and 1 or 0", 4, "before 'and'"},
      {START "o = c and 1 or c", 4, "expected a number after 'or'"},
      {START "o = c + 1", 4, "not a condition"},
      {START "o = x < 1 < 2", 4, "not a condition"},
      {START "o = x ^ 2", 4, "not available"},
      {START "o = x % 2", 4, "not available"},
      {START "o = math.sin(x)", 4, "sindeg"},
      {START "o = math.floor(x)", 4, "math.floor"},
      {START "o = min(x)", 4, "min needs 2 or more"},
      {START "o = ramp(x)", 4, "ramp needs 3"},
      {START "o = clamp(x, 2, 1)", 4, "lowest"},
      {START "o = 1.2.3", 4, "not a number"},
      {START "o = 1 --[[", 4, "does not end"},
      {START "o = 1 o = ", 4, "expected a value at the end"},
      {"program t hook switch\noutput o = 1", 2, "o is a condition"},
      {"program t hook switch\noutput o, p = true o = true", 2, "too many"},
  };
  for (const auto& test : tests) {
    const MixLangResult result = mixLang(test.text);
    EXPECT_EQ(result.line, test.line) << test.text;
    EXPECT_NE(result.error.find(test.error), std::string::npos)
        << test.text << "\n" << result.error;
    EXPECT_TRUE(result.image.empty());
  }

  std::string text = START "o = x\n";
  for (int i = 0; i < 70; i++) text += "o = o * x + 1\n";
  const MixLangResult large = mixLang(text);
  EXPECT_NE(large.error.find("too many instructions"), std::string::npos);
  EXPECT_GT(large.line, 30);
}

// ---- Comparison with Lua

// Random programs, whose text is the same for Lua except for the declarations.
// All numbers have few digits, so that no result depends on rounding.
class RandomProgram
{
 public:
  std::string mixer, lua;

  RandomProgram()
  {
    mixer = "program t\ninput x, y, c: switch, d: switch\n";
    lua =
        "local s, t, f = 0.0, 0.0, false\n"
        "local function abs(a) return a < 0 and -a or a end\n"
        "local function min(a, b) return a < b and a or b end\n"
        "local function max(a, b) return a > b and a or b end\n"
        "local function clamp(a, l, h) return min(max(a, l), h) end\n"
        "local function lerp(a, b, t) return a * (1 - t) + b * t end\n"
        "local function ramp(a, b, c)\n"
        "  if c == 0 then return a > b and 1.0 or 0.0 end\n"
        "  return clamp((a - b) / c, 0.0, 1.0)\n"
        "end\n"
        "local function slew(a, b, c) return a + clamp(b - a, -c, c) end\n"
        "return function(x, y, c, d, first)\nlocal o, p\n";
    numbers = {"x", "y"};
    conditions = {"c", "d", "first"};
    state("s", false);
    state("t", false);
    state("f", true);
    for (const char* name : {"o", "p"}) {
      const std::string value = number(2);
      mixer += std::string("output ") + name + " = " + value + "\n";
      lua += std::string(name) + " = " + value + "\n";
      numbers.push_back(name);
      targets.push_back(name);
    }
    std::string body;
    for (int i = 2 + rnd(6); i; i--) body += statement(2);
    mixer += body;
    lua += body + "return o, p\nend\n";
  }

 private:
  std::vector<std::string> numbers, conditions, targets;
  int locals = 0;

  void state(const std::string& name, bool isCondition)
  {
    const std::string value = isCondition ? condition(1) : number(1);
    mixer += "state " + name + " = " + value + "\n";
    lua += "if first then " + name + " = " + value + " end\n";
    (isCondition ? conditions : numbers).push_back(name);
    if (!isCondition) targets.push_back(name);
  }

  static std::string literal()
  {
    const int n = rnd(9) - 4;
    return n < 0 ? "(" + std::to_string(n) + ".0)" : std::to_string(n) + ".0";
  }

  template <class T> static T pick(const std::vector<T>& list)
  {
    return list[rnd(list.size())];
  }

  std::string number(int depth)
  {
    if (!depth || !rnd(5)) return rnd(4) ? pick(numbers) : literal();
    const std::string a = number(depth - 1), b = number(depth - 1);
    switch (rnd(13)) {
      case 0:
      case 1:  return a + " + " + b;
      case 2:  return a + " - " + b;
      case 3:  return "(" + a + " - " + b + ") * " + literal();
      case 4:  return a + " + " + pick(numbers) + " * " + literal();
      case 5:  return "-(" + a + ")";
      case 6:  return "min(" + a + ", " + b + ")";
      case 7:  return "max(" + a + ", abs(" + b + "))";
      case 8:  return "lerp(" + a + ", " + b + ", " +
                      pick<std::string>({"0.0", "0.5", "1.0", "2.0"}) + ")";
      case 9:  return "ramp(" + a + ", " + b + ", " +
                      pick<std::string>({"0.0", "1.0", "2.0", "(-4.0)"}) + ")";
      case 10: return "slew(" + a + ", " + b + ", 2.0)";
      case 11: return "(" + condition(depth - 1) + " and " + a + " or " +
                      condition(depth - 1) + " and " + b + " or " + literal() +
                      ")";
      default: return "(" + condition(depth - 1) + " and " + a + " or " + b + ")";
    }
  }

  std::string condition(int depth)
  {
    static const std::vector<std::string> compare = {" < ",  " > ",  " <= ",
                                                     " >= ", " == ", " ~= "};
    if (!depth) return pick(conditions);
    switch (rnd(6)) {
      case 0:  return "not " + pick(conditions);
      case 1:  return "(" + condition(depth - 1) + " or " +
                      condition(depth - 1) + ")";
      case 2:  return "(" + condition(depth - 1) + " and not (" +
                      condition(depth - 1) + "))";
      default: return "(" + number(depth - 1) + pick(compare) +
                      number(depth - 1) + ")";
    }
  }

  std::string block(int depth)
  {
    const auto oldNumbers = numbers;
    std::string text;
    for (int i = 1 + rnd(2); i; i--) text += statement(depth - 1);
    numbers = oldNumbers;
    return text;
  }

  std::string statement(int depth)
  {
    const int kind = rnd(depth ? 6 : 4);
    if (kind == 0) return "f = " + condition(2) + "\n";
    if (kind == 1) {
      const std::string name = "v" + std::to_string(locals++);
      const std::string text =
          "local " + name + " = clamp(" + number(2) + ", -50.0, 50.0)\n";
      numbers.push_back(name);
      return text;
    }
    if (kind < 4)
      return pick(targets) + " = clamp(" + number(2) + ", -50.0, 50.0)\n";
    std::string text = "if " + condition(2) + " then\n" + block(depth);
    if (!rnd(3)) text += "elseif " + condition(1) + " then\n" + block(depth);
    if (rnd(2)) text += "else\n" + block(depth);
    return text + "end\n";
  }
};

TEST(MixerLanguage, SameAsLua)
{
  lua_State* L = luaL_newstate();
  ASSERT_NE(L, nullptr);
  seed = 1;
  int compiled = 0, longest = 0;
  for (int i = 0; i < 3000; i++) {
    const RandomProgram program;
    const MixLangResult result = mixLang(program.mixer);
    if (!result.error.empty()) {
      // only the limits
      ASSERT_EQ(result.error.find("too many"), 0u)
          << result.line << ": " << result.error << "\n" << program.mixer;
      continue;
    }
    compiled++;
    Runner runner(program.mixer);
    longest = std::max<int>(longest, runner.prog.codeCount);
    ASSERT_EQ(luaL_loadstring(L, program.lua.c_str()), LUA_OK)
        << lua_tostring(L, -1) << "\n" << program.lua;
    ASSERT_EQ(lua_pcall(L, 0, 1, 0), LUA_OK) << lua_tostring(L, -1);
    for (int cycle = 0; cycle < 6; cycle++) {
      const float x = rnd(9) - 4, y = rnd(9) - 4;
      const bool c = rnd(2), d = rnd(2);
      lua_pushvalue(L, -1);
      lua_pushnumber(L, x);
      lua_pushnumber(L, y);
      lua_pushboolean(L, c);
      lua_pushboolean(L, d);
      lua_pushboolean(L, cycle == 0);
      ASSERT_EQ(lua_pcall(L, 5, 2, 0), LUA_OK)
          << lua_tostring(L, -1) << "\n" << program.lua;
      runner.run({x, y, (float)c, (float)d});
      for (int o = 0; o < 2; o++)
        ASSERT_NEAR(runner.outputs[o], lua_tonumber(L, o - 2), 1e-3)
            << "program " << i << ", cycle " << cycle << ", output " << o
            << "\n" << program.mixer << runner.result.assembly;
      lua_pop(L, 2);
    }
    lua_pop(L, 1);
  }
  lua_close(L);
  EXPECT_GT(compiled, 1500);
  EXPECT_GT(longest, 50);
}
