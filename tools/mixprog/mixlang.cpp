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

#include "mixlang.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <map>

// 1. The parser builds a graph of values. There are no loops, so every
//    expression is calculated once, and "if" only selects between the values
//    of its two branches.
// 2. The generator gives every value a register, or the state or output that it
//    belongs to, and writes the text for the assembler.
//
// No exceptions: fail() keeps the first error and moves to the end of the text,
// where every parser function returns.

namespace {

typedef int Value;  // index of a node
constexpr Value NONE = -1;
constexpr int MAX_DEPTH = 60;
constexpr size_t MAX_NODES = 4000;

enum Type { NUMBER, CONDITION, MAYBE /* "condition and number" */ };

// Leaves have no operation
struct Node {
  uint8_t op;
  Value a, b;  // for curve: b is its number
  Value d;     // old value of d, for operations that read it
  std::string text;  // of a leaf
  float number;
  bool isNumber;
  int line;
};

const char* operationName(uint8_t op)
{
  switch (op) {
    case MIXPROG_NEG:   return "neg";
    case MIXPROG_ABS:   return "abs";
    case MIXPROG_NOT:   return "not";
    case MIXPROG_SQRT:  return "sqrt";
    case MIXPROG_SIN:   return "sin";
    case MIXPROG_ADD:   return "add";
    case MIXPROG_SUB:   return "sub";
    case MIXPROG_MUL:   return "mul";
    case MIXPROG_DIV:   return "div";
    case MIXPROG_MIN:   return "min";
    case MIXPROG_MAX:   return "max";
    case MIXPROG_CLAMP: return "clamp";
    case MIXPROG_GT:    return "gt";
    case MIXPROG_GE:    return "ge";
    case MIXPROG_EQ:    return "eq";
    case MIXPROG_AND:   return "and";
    case MIXPROG_OR:    return "or";
    case MIXPROG_CMOV:  return "cmov";
    case MIXPROG_MLA:   return "mla";
    case MIXPROG_LERP:  return "lerp";
    case MIXPROG_RAMP:  return "ramp";
    case MIXPROG_SLEW:  return "slew";
    case MIXPROG_CURVE: return "curve";
  }
  return "?";
}

bool isBinary(uint8_t op) { return op >= MIXPROG_ADD && op <= MIXPROG_SLEW; }

// The shortest decimal number without an exponent that gives the same value
std::string numberText(float x)
{
  char text[120];
  for (int digits = 0; digits < 60; digits++) {
    snprintf(text, sizeof(text), "%.*f", digits, (double)x);
    if (strtof(text, nullptr) == x) break;
  }
  return text;
}

// With the interpreter itself, so that the result is the same as on the radio
float calculate(uint8_t op, float a, float b, float d)
{
  MixProgImage<3, 3> image = {
      {MIXPROG_VERSION, MIXPROG_HOOK_SOURCE, 3, 3, 0, 1, 0, 0, 0, {0, 0}},
      {a, b, d},
      {{MIXPROG_MOV, MIXPROG_REG, MIXPROG_CONST + 2, 0},
       {op, MIXPROG_REG, MIXPROG_CONST,
        (uint8_t)(isBinary(op) ? MIXPROG_CONST + 1 : 0)},
       {MIXPROG_MOV, MIXPROG_OUTPUT, MIXPROG_REG, 0}}};
  MixProg prog;
  MixProgInstance inst;
  float result = 0;
  if (!mixProgLoad(&image, sizeof(image), &prog, nullptr) &&
      mixProgInit(&inst, &prog, nullptr)) {
    const MixProgInputs in = {nullptr, 0, nullptr, nullptr};
    mixProgRun(&inst, &in, true, &result);
  }
  return result;
}

// ---- Values

class Graph
{
 public:
  std::vector<Node> nodes;
  int line = 0;

  Value number(float x)
  {
    Node n = leaf(numberText(x));
    n.number = x;
    n.isNumber = true;
    return add(n);
  }

  Value named(const std::string& text) { return add(leaf(text)); }

  Value curve(int index, Value x)
  {
    Node n = leaf("");
    n.op = MIXPROG_CURVE;
    n.a = x;
    n.b = index;
    return add(n);
  }

  Value op(uint8_t op, Value a, Value b = NONE, Value d = NONE)
  {
    if (nodes[a].isNumber && (b == NONE || nodes[b].isNumber) &&
        (d == NONE || nodes[d].isNumber))
      return number(calculate(op, nodes[a].number,
                              b == NONE ? 0 : nodes[b].number,
                              d == NONE ? 0 : nodes[d].number));
    Node n = leaf("");
    n.op = op;
    n.a = a;
    n.b = b;
    n.d = d;
    return add(n);
  }

  bool isNumber(Value v, float x) const
  {
    return nodes[v].isNumber && nodes[v].number == x;
  }

  Value logicalNot(Value v)
  {
    if (nodes[v].op == MIXPROG_NOT) return nodes[v].a;
    return op(MIXPROG_NOT, v);
  }

  // All conditions are 0 or 1, which saves an instruction here
  Value select(Value condition, Value yes, Value no)
  {
    if (yes == no) return yes;
    if (nodes[condition].isNumber)
      return nodes[condition].number != 0 ? yes : no;
    if (nodes[condition].op == MIXPROG_NOT)
      return select(nodes[condition].a, no, yes);
    if (isNumber(no, 0))
      return isNumber(yes, 1) ? condition : op(MIXPROG_MUL, yes, condition);
    if (isNumber(no, 1) && isNumber(yes, 0)) return logicalNot(condition);
    return op(MIXPROG_CMOV, condition, yes, no);
  }

 private:
  std::map<std::string, Value> known;

  Node leaf(const std::string& text) const
  {
    return {0, NONE, NONE, NONE, text, 0, false, line};
  }

  // The same calculation is only done once
  Value add(const Node& n)
  {
    const std::string key = std::to_string(n.op) + ' ' + std::to_string(n.a) +
                            ' ' + std::to_string(n.b) + ' ' +
                            std::to_string(n.d) + ' ' + n.text;
    const auto it = known.find(key);
    if (it != known.end()) return it->second;
    nodes.push_back(n);
    return known[key] = nodes.size() - 1;
  }
};

// A state or an output at the end of the program
struct Target {
  std::string name;
  Value value;
  Value old;  // of a state, otherwise NONE
  int line;
};

// ---- Generator

class Generator
{
 public:
  Generator(std::vector<Node>& nodes, const std::vector<Target>& targets) :
      nodes(nodes), targets(targets)
  {
  }

  std::string text;
  std::vector<int> lines;  // of the program, for each instruction
  bool failed = false;     // not enough registers
  int line = 0;

  void run()
  {
    const int count = nodes.size();
    end = count;
    countUses();
    for (int i = 0; i < count; i++)
      if (uses[i] && nodes[i].op == MIXPROG_ADD) useMla(i);
    countUses();

    place.assign(count, NONE);
    wanted.assign(count, NONE);
    content.assign(MIXPROG_MAX_REGISTERS + targets.size(), NONE);
    for (size_t t = 0; t < targets.size(); t++) {
      const Target& target = targets[t];
      const int slot = MIXPROG_MAX_REGISTERS + t;
      if (wanted[target.value] == NONE) wanted[target.value] = slot;
      if (target.old != NONE && uses[target.old]) {
        place[target.old] = slot;
        content[slot] = target.old;
      }
    }
    // A value that becomes d of the next operation should already be there
    for (int i = count - 1; i >= 0; i--) {
      const Value d = nodes[i].d;
      if (uses[i] && d != NONE && wanted[d] == NONE) wanted[d] = wanted[i];
    }
    for (int i = 0; i < count && !failed; i++)
      if (uses[i] && nodes[i].op) calculateNode(i);
    if (!failed) moveToTargets();
  }

 private:
  std::vector<Node>& nodes;
  const std::vector<Target>& targets;
  std::vector<int> uses, lastUse;  // for a target: used at the end
  std::vector<int> place;    // of a value, or NONE
  std::vector<int> wanted;   // best place for a value, or NONE
  std::vector<Value> content;  // of each place: registers, then targets
  int end = 0;

  static std::vector<Value> operands(const Node& n)
  {
    std::vector<Value> list;
    if (!n.op) return list;
    list.push_back(n.a);
    if (isBinary(n.op)) list.push_back(n.b);
    if (n.d != NONE) list.push_back(n.d);
    return list;
  }

  // Only of what is needed for the targets
  void countUses()
  {
    uses.assign(nodes.size(), 0);
    lastUse.assign(nodes.size(), NONE);
    for (const Target& target : targets) {
      uses[target.value]++;
      lastUse[target.value] = end;
    }
    for (int i = nodes.size() - 1; i >= 0; i--) {
      if (!uses[i]) continue;
      for (Value v : operands(nodes[i])) {
        uses[v]++;
        lastUse[v] = std::max(lastUse[v], i);
      }
    }
  }

  // x + a * b, if nobody needs x later. Otherwise, it would need a mov.
  void useMla(Value i)
  {
    Node& n = nodes[i];
    for (bool first : {false, true}) {
      const Value product = first ? n.a : n.b;
      const Value x = first ? n.b : n.a;
      if (nodes[product].op == MIXPROG_MUL && uses[product] == 1 &&
          nodes[x].op && x != product && lastUse[x] == i) {
        n.op = MIXPROG_MLA;
        n.a = nodes[product].a;
        n.b = nodes[product].b;
        n.d = x;
        return;
      }
    }
  }

  std::string placeName(int p) const
  {
    return p < MIXPROG_MAX_REGISTERS
               ? "r" + std::to_string(p)
               : targets[p - MIXPROG_MAX_REGISTERS].name;
  }

  std::string name(Value v) const
  {
    return place[v] == NONE ? nodes[v].text : placeName(place[v]);
  }

  void write(const char* operation, const std::string& parameters)
  {
    std::string padded = operation;
    padded.resize(std::max<size_t>(padded.size(), 5), ' ');
    text += "    " + padded + ' ' + parameters + '\n';
    lines.push_back(line);
  }

  int freePlace(int first)
  {
    if (first != NONE && content[first] == NONE) return first;
    for (int p = 0; p < MIXPROG_MAX_REGISTERS; p++)
      if (content[p] == NONE) return p;
    failed = true;
    return 0;
  }

  // Operands that nobody needs after the instruction i
  void release(Value i)
  {
    for (Value v : operands(nodes[i]))
      if (lastUse[v] == i && place[v] != NONE && content[place[v]] == v)
        content[place[v]] = NONE;
  }

  void calculateNode(Value i)
  {
    const Node& n = nodes[i];
    line = n.line;
    const std::string a = name(n.a);
    const std::string b = n.op == MIXPROG_CURVE ? "curve" + std::to_string(n.b)
                          : isBinary(n.op)      ? name(n.b)
                                                : "";
    int p;
    if (n.d != NONE && place[n.d] != NONE && lastUse[n.d] == i) {
      p = place[n.d];
      release(i);
    } else if (n.d != NONE) {
      // a and b must survive the mov
      p = freePlace(wanted[i]);
      write("mov", placeName(p) + ", " + name(n.d));
      release(i);
    } else {
      release(i);
      p = freePlace(wanted[i]);
    }
    content[p] = i;
    place[i] = p;
    write(operationName(n.op),
          placeName(p) + ", " + a + (b.empty() ? "" : ", " + b));
  }

  // Values that are not at their place yet. They can depend on each other, as
  // for two states that exchange their values.
  void moveToTargets()
  {
    std::vector<int> open;
    std::vector<std::string> from;
    for (size_t t = 0; t < targets.size(); t++) {
      from.push_back(name(targets[t].value));
      if (from[t] != targets[t].name) open.push_back(t);
    }
    while (!open.empty()) {
      bool moved = false;
      for (size_t i = 0; i < open.size() && !moved; i++) {
        const int t = open[i];
        bool needed = false;
        for (int other : open)
          needed |= other != t && from[other] == targets[t].name;
        if (needed) continue;
        line = targets[t].line;
        write("mov", targets[t].name + ", " + from[t]);
        open.erase(open.begin() + i);
        moved = true;
      }
      if (moved) continue;
      // only circles are left: one value has to leave
      const int p = freePlace(NONE);
      if (failed) return;
      const std::string& leaving = targets[open[0]].name;
      line = targets[open[0]].line;
      write("mov", placeName(p) + ", " + leaving);
      content[p] = targets[open[0]].value;
      for (int t : open)
        if (from[t] == leaving) from[t] = placeName(p);
    }
  }
};

// ---- Parser

enum TokenType { END, NAME, NUMBER_TOKEN, SYMBOL };

struct Token {
  TokenType type;
  std::string text;
  float number;
  int line;
};

enum VariableKind { INPUT, PARAM, CURVE, STATE, OUTPUT, LOCAL, BUILT_IN };

struct Variable {
  VariableKind kind;
  Type type;
  Value value;  // NONE: not set. For a curve: its number
  int line;     // of the last change
};

struct Expression {
  Type type;
  Value value;      // for MAYBE: the number
  Value condition;  // for MAYBE
};

class Compiler
{
 public:
  explicit Compiler(MixLangResult& result) : res(result) {}

  void run(const std::string& text)
  {
    if (!readTokens(text)) return;
    graph.line = 1;
    variables["dt"] = {BUILT_IN, NUMBER, graph.named("dt"), 0};
    variables["first"] = {BUILT_IN, CONDITION, graph.named("first"), 0};
    if (!accept("program")) return (void)fail("'program <name>' must be first");
    programName = newName();
    while (token().type != END) statement();
    if (!failed) finish();
  }

 private:
  MixLangResult& res;
  Graph graph;
  std::vector<Token> tokens;
  size_t pos = 0;
  bool failed = false;
  int depth = 0;
  bool inIf = false;
  bool isCondition = false;  // .hook switch
  bool hasHook = false;
  std::string programName;
  std::map<std::string, Variable> variables;
  std::vector<std::string> inputs, params, curves, states, outputs;
  std::vector<int> inputLines, paramLines, curveLines;
  std::map<std::string, Value> oldStates;

  bool failAt(int line, const std::string& text)
  {
    if (!failed) {
      res.error = text;
      res.line = line;
    }
    failed = true;
    if (!tokens.empty()) pos = tokens.size() - 1;
    return false;
  }

  bool fail(const std::string& text) { return failAt(token().line, text); }

  // ---- Tokens

  static bool isLetter(char c)
  {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
  }
  static bool isDigit(char c) { return c >= '0' && c <= '9'; }

  bool readTokens(const std::string& text)
  {
    int line = 1;
    size_t i = 0;
    const size_t size = text.size();
    auto at = [&](size_t n) { return n < size ? text[n] : '\0'; };
    while (i < size) {
      const char c = text[i];
      if (c == '\n') line++;
      if (c == '\n' || c == ' ' || c == '\t' || c == '\r') {
        i++;
      } else if (c == '-' && at(i + 1) == '-') {
        const bool block = at(i + 2) == '[' && at(i + 3) == '[';
        const size_t stop = text.find(block ? "]]" : "\n", i);
        if (stop == std::string::npos && block)
          return failAt(line, "the comment does not end");
        const size_t next = stop == std::string::npos ? size : stop + 2 * block;
        line += std::count(text.begin() + i, text.begin() + next, '\n');
        i = next;
      } else if (isLetter(c)) {
        const size_t start = i;
        while (isLetter(at(i)) || isDigit(at(i))) i++;
        tokens.push_back({NAME, text.substr(start, i - start), 0, line});
      } else if (isDigit(c) || (c == '.' && isDigit(at(i + 1)))) {
        const size_t start = i;
        while (isDigit(at(i))) i++;
        if (at(i) == '.') i++;
        while (isDigit(at(i))) i++;
        if (at(i) == 'e' || at(i) == 'E') {
          i++;
          if (at(i) == '-' || at(i) == '+') i++;
          if (!isDigit(at(i))) return failAt(line, "not a number");
          while (isDigit(at(i))) i++;
        }
        const std::string number = text.substr(start, i - start);
        if (isLetter(at(i)) || at(i) == '.')
          return failAt(line, "not a number: " + number + at(i));
        const float value = strtof(number.c_str(), nullptr);
        if (!(value < 1e30f)) return failAt(line, "number is too large");
        tokens.push_back({NUMBER_TOKEN, number, value, line});
      } else if (c == '"' || c == '\'') {
        return failAt(line, "a mixer program has no texts");
      } else if (c == '{' || c == '[') {
        return failAt(line, "a mixer program has no tables");
      } else {
        static const char* const symbols[] = {
            "==", "~=", "<=", ">=", "..", "//", "+", "-", "*", "/", "<", ">",
            "=",  "(",  ")",  ",",  ":",  ";",  ".", "%", "^", "#"};
        const char* found = nullptr;
        for (const char* symbol : symbols)
          if (!found && !text.compare(i, strlen(symbol), symbol))
            found = symbol;
        if (!found)
          return failAt(line, c > ' ' && c < 127
                                  ? std::string("unexpected character: ") + c
                                  : "unexpected character");
        tokens.push_back({SYMBOL, found, 0, line});
        i += strlen(found);
      }
    }
    tokens.push_back({END, "", 0, line});
    return true;
  }

  const Token& token() const { return tokens[pos]; }

  bool is(const char* text) const
  {
    return (token().type == NAME || token().type == SYMBOL) &&
           token().text == text;
  }

  void next()
  {
    if (pos + 1 < tokens.size()) pos++;
  }

  bool accept(const char* text)
  {
    if (!is(text)) return false;
    next();
    return true;
  }

  bool expect(const char* text)
  {
    if (accept(text)) return true;
    return fail(std::string("expected '") + text + "'" + found());
  }

  std::string found() const
  {
    return token().type == END ? " at the end"
                               : " instead of '" + token().text + "'";
  }

  static bool isReserved(const std::string& s)
  {
    static const char* const words[] = {
        "and",   "break",  "do",     "else",   "elseif", "end",    "false",
        "for",   "function", "goto", "if",     "in",     "local",  "nil",
        "not",   "or",     "repeat", "return", "then",   "true",   "until",
        "while", "program", "hook",  "input",  "param",  "state",  "output",
        "curve", "math"};
    for (const char* word : words)
      if (s == word) return true;
    return isFunction(s);
  }

  // ---- Declarations

  // A name that also appears in the image, or in the text for the assembler
  std::string newName(bool isLocal = false)
  {
    const std::string name = token().text;
    if (token().type != NAME) {
      fail("expected a name" + found());
      return "";
    }
    if (isReserved(name) || variables.count(name)) {
      fail("name is already used: " + name);
      return "";
    }
    if (!isLocal) {
      bool ok = name.size() <= 15 && !(name[0] == 'r' && isDigit(name[1]));
      for (char c : name) ok &= !(c >= 'A' && c <= 'Z');
      // the generator uses these for the curves
      ok &= name.compare(0, 5, "curve") != 0;
      if (!ok) {
        fail("use a name with up to 15 small letters, digits or _, and not "
             "like r1 or curve1: " + name);
        return "";
      }
    }
    next();
    return name;
  }

  bool signedNumber(float& value)
  {
    const bool negative = accept("-");
    if (token().type != NUMBER_TOKEN)
      return fail("expected a number" + found());
    value = negative ? -token().number : token().number;
    next();
    return true;
  }

  void declareInputs()
  {
    do {
      const int line = token().line;
      const std::string name = newName();
      if (failed) return;
      const bool isSwitch = accept(":");
      if (isSwitch && !expect("switch")) return;
      variables[name] = {INPUT, isSwitch ? CONDITION : NUMBER,
                         graph.named(name), line};
      inputs.push_back(name);
      inputLines.push_back(line);
      res.isSwitch.push_back(isSwitch);
    } while (accept(","));
  }

  void declareParams()
  {
    do {
      const int line = token().line;
      const std::string name = newName();
      if (failed) return;
      MixLangParam range = {false, false, 0, 0, 0};
      if (accept("=")) {
        range.hasValue = true;
        if (!signedNumber(range.value)) return;
        if (accept("(")) {
          range.hasRange = true;
          if (!signedNumber(range.min) || !expect("to") ||
              !signedNumber(range.max) || !expect(")"))
            return;
          if (!(range.min <= range.value && range.value <= range.max))
            return (void)failAt(line, "the value is not in the range: " + name);
        }
      }
      variables[name] = {PARAM, NUMBER, graph.named(name), line};
      params.push_back(name);
      paramLines.push_back(line);
      res.ranges.push_back(range);
    } while (accept(","));
  }

  void declareCurves()
  {
    do {
      const int line = token().line;
      const std::string name = newName();
      if (failed) return;
      variables[name] = {CURVE, NUMBER, (Value)curves.size(), line};
      curves.push_back(name);
      curveLines.push_back(line);
    } while (accept(","));
  }

  void declareState()
  {
    const int line = token().line;
    const std::string name = newName();
    if (failed) return;
    const Value old = graph.named(name);
    Variable state = {STATE, NUMBER, old, line};
    if (accept("=")) {
      const Expression start = expression();
      if (failed) return;
      state.type = start.type;
      state.value = isStartOfState(start.value)
                        ? old
                        : graph.select(variables["first"].value, start.value, old);
    }
    states.push_back(name);
    oldStates[name] = old;
    variables[name] = state;
  }

  // A new instance has the state 0
  bool isStartOfState(Value v) const { return graph.isNumber(v, 0); }

  void declareOutputs()
  {
    do {
      const std::string name = newName();
      if (failed) return;
      outputs.push_back(name);
      variables[name] = {OUTPUT, isCondition ? CONDITION : NUMBER, NONE,
                         token().line};
      if (accept("=")) {
        assign(name, expression());
        return;
      }
    } while (accept(","));
  }

  void declareLocal()
  {
    if (is("function")) return (void)fail("a mixer program has no functions");
    const int line = token().line;
    // as in Lua, the new name is not known in the expression yet
    const std::string name = newName(true);
    if (failed || !expect("=")) return;
    const Expression value = expression();
    if (failed) return;
    variables[name] = {LOCAL, value.type, value.value, line};
  }

  // ---- Statements

  void statement()
  {
    graph.line = token().line;
    if (graph.nodes.size() > MAX_NODES)
      return (void)fail("the program is too large");
    if (accept(";")) return;

    static const char* const loops[] = {"while", "for", "repeat", "goto",
                                        "break"};
    for (const char* word : loops)
      if (is(word)) return (void)fail("a mixer program has no loops");
    if (is("function") || is("return"))
      return (void)fail("a mixer program has no functions");

    if (accept("local")) return declareLocal();
    if (accept("if")) return ifStatement();

    static const char* const declarations[] = {
        "program", "hook", "input", "param", "curve", "state", "output"};
    for (const char* word : declarations) {
      if (!is(word)) continue;
      if (inIf)
        return (void)fail(std::string("'") + word + "' cannot be inside of 'if'");
      next();
      switch (word[0]) {
        case 'h': return declareHook();
        case 'i': return declareInputs();
        case 'c': return declareCurves();
        case 's': return declareState();
        case 'o': return declareOutputs();
        default:
          if (word[1] == 'a') return declareParams();
          return (void)fail("a second 'program'");
      }
    }

    if (token().type != NAME || isReserved(token().text))
      return (void)fail("expected a statement" + found());
    const std::string name = token().text;
    const auto it = variables.find(name);
    if (it == variables.end())
      return (void)fail("unknown name: " + name +
                        " (a new one needs 'local', 'state' or 'output')");
    if (it->second.kind != STATE && it->second.kind != OUTPUT &&
        it->second.kind != LOCAL)
      return (void)fail("cannot be changed: " + name);
    next();
    if (is(",")) return (void)fail("only one value can be set at a time");
    if (expect("=")) assign(name, expression());
  }

  void declareHook()
  {
    if (hasHook) return (void)fail("a second 'hook'");
    if (!outputs.empty()) return (void)fail("'hook' must be before 'output'");
    hasHook = true;
    if (accept("switch"))
      isCondition = true;
    else if (!accept("source"))
      fail("expected: hook source, or hook switch");
  }

  void assign(const std::string& name, const Expression& e)
  {
    if (failed) return;
    Variable& variable = variables[name];
    if (e.type != variable.type) {
      const int line = tokens[pos ? pos - 1 : 0].line;
      return (void)failAt(line, variable.type == NUMBER
                                    ? name + " is a number, and not a condition. "
                                             "Use: condition and 1 or 0"
                                    : name + " is a condition, and not a number");
    }
    variable.value = e.value;
    variable.line = graph.line;
  }

  void ifStatement()
  {
    if (++depth > MAX_DEPTH) return (void)fail("too many levels");
    const Value condition = needCondition(expression());
    if (!expect("then")) return;
    const bool outer = inIf;
    inIf = true;

    const std::map<std::string, Variable> before = variables;
    block();
    std::map<std::string, Variable> yes = variables;
    variables = before;
    if (accept("elseif")) {
      ifStatement();  // also reads the "end"
    } else {
      if (accept("else")) block();
      expect("end");
    }
    inIf = outer;
    depth--;
    if (failed) return;

    // Locals of the branches end here
    std::map<std::string, Variable> no = variables;
    variables = before;
    for (auto& entry : variables) {
      const Variable& a = yes[entry.first];
      const Variable& b = no[entry.first];
      if (a.value == b.value) {
        entry.second = a;
        continue;
      }
      entry.second.line = std::max(a.line, b.line);
      graph.line = entry.second.line;
      if (a.value == NONE || b.value == NONE)
        entry.second.value = NONE;  // not set in all cases
      else
        entry.second.value = graph.select(condition, a.value, b.value);
    }
  }

  void block()
  {
    while (token().type != END && !is("end") && !is("else") && !is("elseif"))
      statement();
  }

  // ---- Expressions, with the operators and priorities of Lua

  Value needNumber(const Expression& e)
  {
    if (!failed && e.type != NUMBER)
      fail("expected a number, and not a condition");
    return e.value;
  }

  Value needCondition(const Expression& e)
  {
    if (!failed && e.type != CONDITION)
      fail("expected a condition. In Lua, every number is true, also 0. Use: "
           "x ~= 0");
    return e.value;
  }

  Expression expression()
  {
    Expression e = orExpression();
    if (!failed && e.type == MAYBE)
      fail("'condition and number' also needs 'or number'");
    return e;
  }

  Expression orExpression()
  {
    Expression left = {NUMBER, 0, NONE};
    if (++depth > MAX_DEPTH) fail("too many levels");
    left = andExpression();
    while (!failed && accept("or")) {
      if (left.type == NUMBER) {
        fail("in Lua, a number is always true. Use: condition and x or y");
        break;
      }
      const Expression right = andExpression();
      if (failed) break;
      if (left.type == CONDITION) {
        if (right.type != CONDITION) {
          fail("expected a condition after 'or'");
          break;
        }
        left.value = graph.op(MIXPROG_OR, left.value, right.value);
      } else if (right.type == CONDITION) {
        fail("expected a number after 'or'");
      } else {
        left.value = graph.select(left.condition, left.value, right.value);
        left.type = right.type;
        if (right.type == MAYBE)
          left.condition =
              graph.op(MIXPROG_OR, left.condition, right.condition);
      }
    }
    depth--;
    return left;
  }

  Expression andExpression()
  {
    Expression left = comparison();
    while (!failed && accept("and")) {
      if (left.type != CONDITION) {
        fail("expected a condition before 'and'");
        break;
      }
      const Expression right = comparison();
      if (failed) break;
      if (right.type == CONDITION)
        left.value = graph.op(MIXPROG_AND, left.value, right.value);
      else
        left = {MAYBE, right.value, left.value};
    }
    return left;
  }

  Expression comparison()
  {
    Expression left = sum();
    static const char* const operators[] = {"<", ">", "<=", ">=", "==", "~="};
    for (int i = 0; i < 6 && !failed; i++) {
      if (!accept(operators[i])) continue;
      const Value a = needNumber(left);
      const Value b = needNumber(sum());
      if (failed) break;
      Value v = NONE;
      switch (i) {
        case 0:  v = graph.op(MIXPROG_GT, b, a); break;
        case 1:  v = graph.op(MIXPROG_GT, a, b); break;
        case 2:  v = graph.op(MIXPROG_GE, b, a); break;
        case 3:  v = graph.op(MIXPROG_GE, a, b); break;
        case 4:  v = graph.op(MIXPROG_EQ, a, b); break;
        default: v = graph.logicalNot(graph.op(MIXPROG_EQ, a, b)); break;
      }
      left = {CONDITION, v, NONE};
      i = -1;  // "a < b < c" is an error, as in Lua
    }
    return left;
  }

  Expression sum()
  {
    Expression left = product();
    while (!failed && (is("+") || is("-"))) {
      const bool minus = is("-");
      next();
      const Value a = needNumber(left);
      const Value b = needNumber(product());
      if (failed) break;
      left.value = graph.op(minus ? MIXPROG_SUB : MIXPROG_ADD, a, b);
    }
    if (is("..")) fail("a mixer program has no texts");
    return left;
  }

  Expression product()
  {
    Expression left = unary();
    while (!failed && (is("*") || is("/"))) {
      const bool divide = is("/");
      next();
      const Value a = needNumber(left);
      const Value b = needNumber(unary());
      if (failed) break;
      left.value = graph.op(divide ? MIXPROG_DIV : MIXPROG_MUL, a, b);
    }
    if (is("^")) fail("'^' is not available. Use: x * x, or sqrt(x)");
    if (is("%") || is("//")) fail("'" + token().text + "' is not available");
    return left;
  }

  Expression unary()
  {
    if (++depth > MAX_DEPTH) fail("too many levels");
    Expression e;
    if (accept("-")) {
      const Value v = needNumber(unary());
      e = {NUMBER, failed ? 0 : graph.op(MIXPROG_NEG, v), NONE};
    } else if (accept("not")) {
      const Value v = needCondition(unary());
      e = {CONDITION, failed ? 0 : graph.logicalNot(v), NONE};
    } else {
      e = primary();
    }
    depth--;
    return e;
  }

  Expression primary()
  {
    const Expression error = {NUMBER, 0, NONE};
    if (failed) return error;
    if (token().type == NUMBER_TOKEN) {
      const float x = token().number;
      next();
      return {NUMBER, graph.number(x), NONE};
    }
    if (accept("(")) {
      const Expression e = expression();
      expect(")");
      return e;
    }
    if (accept("true")) return {CONDITION, graph.number(1), NONE};
    if (accept("false")) return {CONDITION, graph.number(0), NONE};
    if (token().type != NAME) {
      fail("expected a value" + found());
      return error;
    }

    std::string name = token().text;
    const bool isMath = name == "math";
    if (isMath) {
      next();
      if (!expect(".")) return error;
      name = token().text;
      if (name == "sin") {
        fail("use sindeg(x), with x in degrees");
        return error;
      }
      if (name != "abs" && name != "sqrt" && name != "min" && name != "max") {
        fail("not available: math." + name);
        return error;
      }
    }
    if (isFunction(name)) {
      next();
      return {NUMBER, call(name), NONE};
    }
    if (isReserved(name)) {
      fail("expected a value" + found());
      return error;
    }
    const auto it = variables.find(name);
    if (it == variables.end()) {
      fail("unknown name: " + name);
      return error;
    }
    const Variable& variable = it->second;
    if (variable.kind == CURVE) {
      next();
      const std::vector<Value> x = arguments(name, 1, 1);
      return {NUMBER, failed ? 0 : graph.curve(variable.value, x[0]), NONE};
    }
    if (variable.value == NONE) {
      fail("has no value yet: " + name);
      return error;
    }
    next();
    return {variable.type, variable.value, NONE};
  }

  // ---- Functions

  static bool isFunction(const std::string& s)
  {
    static const char* const names[] = {"abs",  "sqrt",  "sindeg", "min",
                                        "max",  "clamp", "lerp",   "ramp",
                                        "slew"};
    for (const char* name : names)
      if (s == name) return true;
    return false;
  }

  std::vector<Value> arguments(const std::string& name, size_t min, size_t max)
  {
    std::vector<Value> values;
    if (!expect("(")) return values;
    if (!is(")")) {
      do {
        values.push_back(needNumber(expression()));
      } while (!failed && accept(","));
    }
    if (!failed && (values.size() < min || values.size() > max))
      fail(name + " needs " + std::to_string(min) +
           (max > min ? " or more" : "") + (min == 1 ? " value" : " values"));
    expect(")");
    return values;
  }

  Value call(const std::string& name)
  {
    const bool isMin = name == "min", isMax = name == "max";
    const bool isUnary = name == "abs" || name == "sqrt" || name == "sindeg";
    const size_t count = isUnary ? 1 : isMin || isMax ? 2 : 3;
    const std::vector<Value> v =
        arguments(name, count, isMin || isMax ? 100 : count);
    if (failed) return 0;
    if (name == "abs") return graph.op(MIXPROG_ABS, v[0]);
    if (name == "sqrt") return graph.op(MIXPROG_SQRT, v[0]);
    if (name == "sindeg") return graph.op(MIXPROG_SIN, v[0]);
    if (isMin || isMax) {
      Value result = v[0];
      for (size_t i = 1; i < v.size(); i++)
        result = graph.op(isMin ? MIXPROG_MIN : MIXPROG_MAX, result, v[i]);
      return result;
    }
    if (name == "clamp") {
      const Node& low = graph.nodes[v[1]];
      const Node& high = graph.nodes[v[2]];
      if (low.isNumber && high.isNumber) {
        if (low.number > high.number) {
          fail("clamp(x, lowest, highest): the lowest is larger");
          return 0;
        }
        if (low.number == -high.number) return graph.op(MIXPROG_CLAMP, v[0], v[2]);
      }
      return graph.op(MIXPROG_MIN, graph.op(MIXPROG_MAX, v[0], v[1]), v[2]);
    }
    if (name == "lerp") return graph.op(MIXPROG_LERP, v[0], v[1], v[2]);
    if (name == "ramp") return graph.op(MIXPROG_RAMP, v[1], v[2], v[0]);
    return graph.op(MIXPROG_SLEW, v[1], v[2], v[0]);
  }

  // ---- Text for the assembler

  void finish()
  {
    const int last = token().line;
    if (outputs.empty()) return (void)failAt(last, "'output' is missing");
    std::vector<Target> targets;
    for (const std::string& name : states) {
      const Variable& v = variables[name];
      targets.push_back({name, v.value, oldStates[name], v.line});
    }
    for (const std::string& name : outputs) {
      const Variable& v = variables[name];
      if (v.value == NONE)
        return (void)failAt(v.line, "output is not set in all cases: " + name);
      targets.push_back({name, v.value, NONE, v.line});
    }

    Generator generator(graph.nodes, targets);
    generator.run();
    if (generator.failed)
      return (void)failAt(generator.line,
                          "too many values are needed at the same time");

    std::string text = ".program " + programName + "\n.hook " +
                       (isCondition ? "switch" : "source") + "\n";
    std::vector<int> lines = {1, 1};
    auto declare = [&](const char* directive,
                       const std::vector<std::string>& names,
                       const std::vector<int>& nameLines) {
      if (names.empty()) return;
      for (size_t i = 0; i < names.size(); i++) {
        text += std::string(directive) + " " + names[i] + "\n";
        lines.push_back(nameLines[i]);
      }
    };
    auto targetLines = [&](const std::vector<std::string>& names) {
      std::vector<int> result;
      for (const std::string& name : names)
        result.push_back(variables[name].line);
      return result;
    };
    declare(".in", inputs, inputLines);
    declare(".param", params, paramLines);
    std::vector<std::string> curveNames;
    for (size_t i = 0; i < curves.size(); i++)
      curveNames.push_back("curve" + std::to_string(i));
    declare(".curve", curveNames, curveLines);
    declare(".state", states, targetLines(states));
    declare(".out", outputs, targetLines(outputs));
    text += "\n" + generator.text;
    lines.push_back(last);
    lines.insert(lines.end(), generator.lines.begin(), generator.lines.end());

    static_cast<MixAsmResult&>(res) = mixAsm(text);
    res.assembly = text;
    res.curves = curves;
    if (!res.error.empty())
      res.line = res.line ? lines[std::min<size_t>(res.line, lines.size()) - 1]
                          : last;
  }
};

}  // namespace

MixLangResult mixLang(const std::string& text)
{
  MixLangResult result;
  Compiler(result).run(text);
  if (!result.error.empty()) {
    result.image.clear();
    result.assembly.clear();
  }
  return result;
}

MixLangResult mixTranslate(const std::string& text)
{
  // The assembler starts with a directive or with a comment after ";"
  const size_t start = text.find_first_not_of(" \t\r\n");
  if (start == std::string::npos || (text[start] != '.' && text[start] != ';'))
    return mixLang(text);
  MixLangResult result;
  static_cast<MixAsmResult&>(result) = mixAsm(text);
  result.assembly = text;
  result.isSwitch.assign(result.inputs.size(), false);
  result.ranges.assign(result.params.size(), {false, false, 0, 0, 0});
  return result;
}
