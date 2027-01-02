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

#include "mixasm.h"

#include <string.h>

#include <algorithm>
#include <map>
#include <sstream>

namespace {

const std::map<std::string, uint8_t> operations = {
    {"mov", MIXPROG_MOV},     {"neg", MIXPROG_NEG},   {"abs", MIXPROG_ABS},
    {"not", MIXPROG_NOT},     {"sqrt", MIXPROG_SQRT}, {"sin", MIXPROG_SIN},
    {"add", MIXPROG_ADD},     {"sub", MIXPROG_SUB},   {"mul", MIXPROG_MUL},
    {"div", MIXPROG_DIV},     {"min", MIXPROG_MIN},   {"max", MIXPROG_MAX},
    {"clamp", MIXPROG_CLAMP}, {"gt", MIXPROG_GT},     {"ge", MIXPROG_GE},
    {"eq", MIXPROG_EQ},       {"and", MIXPROG_AND},   {"or", MIXPROG_OR},
    {"cmov", MIXPROG_CMOV},   {"mla", MIXPROG_MLA},   {"lerp", MIXPROG_LERP},
    {"ramp", MIXPROG_RAMP},   {"slew", MIXPROG_SLEW}, {"curve", MIXPROG_CURVE},
};

bool isLetter(char c) { return (c >= 'a' && c <= 'z') || c == '_'; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }

// No exceptions: they are a burden for WebAssembly. Everything that can fail
// returns false, and fail() sets the error.
class Assembler
{
 public:
  explicit Assembler(MixAsmResult& result) : res(result) {}

  bool line(const std::string& text)
  {
    std::vector<std::string> words;
    if (!split(text, words)) return false;
    if (words.empty()) return true;
    return words[0][0] == '.' ? directive(words) : instruction(words);
  }

  bool finish()
  {
    if (!header.hook) return fail(".hook is missing");
    header.version = MIXPROG_VERSION;
    header.codeCount = code.size();
    header.constCount = constants.size();
    append(&header, sizeof(header));
    append(constants.data(), constants.size() * sizeof(float));
    append(code.data(), code.size() * sizeof(MixProgInsn));

    MixProg prog;
    uint16_t pos;
    const MixProgError error =
        mixProgLoad(res.image.data(), res.image.size(), &prog, &pos);
    if (error) {
      if (error == MIXPROG_ERR_OPERAND || error == MIXPROG_ERR_NOT_SET)
        res.line = codeLines[pos];
      return fail(mixProgErrorText(error));
    }
    return true;
  }

 private:
  MixAsmResult& res;
  MixProgHeader header = {};
  std::map<std::string, uint8_t> operands = {{"dt", MIXPROG_DT},
                                             {"first", MIXPROG_FIRST}};
  std::vector<std::string> states;
  std::vector<float> constants;
  std::vector<MixProgInsn> code;
  std::vector<int> codeLines;

  bool fail(const std::string& text)
  {
    res.error = text;
    return false;
  }

  void append(const void* data, size_t size)
  {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    res.image.insert(res.image.end(), bytes, bytes + size);
  }

  // "word a, b, c". A space separates only the first word, and the name and
  // the value of .const.
  bool split(std::string text, std::vector<std::string>& words)
  {
    text = text.substr(0, text.find(';'));
    std::replace(text.begin(), text.end(), '\t', ' ');
    std::replace(text.begin(), text.end(), '\r', ' ');
    std::string first;
    std::istringstream in(text);
    if (!(in >> first)) return true;
    words.push_back(first);
    std::string rest;
    std::getline(in, rest);
    if (rest.find_first_not_of(' ') == std::string::npos) return true;
    const bool spaces = first == ".const";
    if (spaces) {
      if (rest.find(',') != std::string::npos) return fail("unexpected comma");
      std::istringstream parts(rest);
      while (parts >> first) words.push_back(first);
      return true;
    }
    size_t start = 0;
    while (true) {
      const size_t comma = rest.find(',', start);
      std::istringstream part(rest.substr(
          start, comma == std::string::npos ? comma : comma - start));
      std::string word, more;
      if (!(part >> word) || part >> more) return fail("expected: a, b, ...");
      words.push_back(word);
      if (comma == std::string::npos) return true;
      start = comma + 1;
    }
  }

  static bool isName(const std::string& s)
  {
    if (!isLetter(s[0]) || s.size() > 15) return false;
    for (char c : s)
      if (!isLetter(c) && !isDigit(c)) return false;
    // also "r16", which would look like a register
    return !(s[0] == 'r' && s.size() > 1 && isDigit(s[1]));
  }

  bool checkNewName(const std::string& s)
  {
    const auto& curves = res.curves;
    if (!isName(s)) return fail("not a valid name: " + s);
    if (operands.count(s) ||
        std::find(curves.begin(), curves.end(), s) != curves.end())
      return fail("name is already used: " + s);
    return true;
  }

  bool declare(const std::vector<std::string>& words,
               std::vector<std::string>& names, uint8_t& count, size_t max,
               int firstOperand)
  {
    if (words.size() < 2) return fail("a name is missing");
    for (size_t i = 1; i < words.size(); i++) {
      if (!checkNewName(words[i])) return false;
      if (names.size() == max) return fail("too many: " + words[i]);
      if (firstOperand >= 0) operands[words[i]] = firstOperand + names.size();
      names.push_back(words[i]);
      count++;
    }
    return true;
  }

  // Digits with one optional point and sign, so without "inf" or "1e5"
  static bool isNumber(const std::string& s)
  {
    const size_t start = s[0] == '-' ? 1 : 0;
    return s.find_first_not_of("0123456789.", start) == std::string::npos &&
           s.find_first_of("0123456789", start) != std::string::npos &&
           std::count(s.begin(), s.end(), '.') <= 1;
  }

  bool constant(const std::string& s, uint8_t& code)
  {
    const float value = strtof(s.c_str(), nullptr);
    if (value > 1e30f || value < -1e30f) return fail("number is too large");
    const size_t i =
        std::find(constants.begin(), constants.end(), value) - constants.begin();
    if (i == constants.size()) {
      if (i == MIXPROG_MAX_CONSTS) return fail("too many constants");
      constants.push_back(value);
    }
    code = MIXPROG_CONST + i;
    return true;
  }

  bool operand(const std::string& s, uint8_t& code)
  {
    if (isNumber(s)) return constant(s, code);
    const auto it = operands.find(s);
    if (it != operands.end()) {
      code = it->second;
      return true;
    }
    for (int i = 0; i < MIXPROG_MAX_REGISTERS; i++) {
      if (s == "r" + std::to_string(i)) {
        code = MIXPROG_REG + i;
        return true;
      }
    }
    return fail("unknown: " + s);
  }

  bool directive(const std::vector<std::string>& words)
  {
    const std::string& name = words[0];
    if (!code.empty()) return fail("directive after an instruction");
    if (name == ".program") {
      if (!res.name.empty()) return fail("a second .program");
      if (words.size() != 2) return fail("expected: .program name");
      if (!isName(words[1])) return fail("not a valid name: " + words[1]);
      res.name = words[1];
      return true;
    }
    if (res.name.empty()) return fail(".program must be first");

    if (name == ".hook") {
      if (header.hook) return fail("a second .hook");
      if (words.size() == 2 && words[1] == "source")
        header.hook = MIXPROG_HOOK_SOURCE;
      else if (words.size() == 2 && words[1] == "switch")
        header.hook = MIXPROG_HOOK_SWITCH;
      else
        return fail("expected: .hook source, or .hook switch");
      return true;
    } else if (name == ".in") {
      return declare(words, res.inputs, header.inputCount, MIXPROG_MAX_INPUTS,
                     MIXPROG_INPUT);
    } else if (name == ".param") {
      return declare(words, res.params, header.paramCount, MIXPROG_MAX_PARAMS,
                     MIXPROG_PARAM);
    } else if (name == ".state") {
      return declare(words, states, header.stateCount, MIXPROG_MAX_STATE,
                     MIXPROG_STATE);
    } else if (name == ".out") {
      return declare(words, res.outputs, header.outputCount, MIXPROG_MAX_OUTPUTS,
                     MIXPROG_OUTPUT);
    } else if (name == ".curve") {
      return declare(words, res.curves, header.curveCount, MIXPROG_MAX_CURVES, -1);
    } else if (name == ".const") {
      if (words.size() != 3 || !isNumber(words[2]))
        return fail("expected: .const name number");
      uint8_t code;
      if (!checkNewName(words[1]) || !constant(words[2], code)) return false;
      operands[words[1]] = code;
      return true;
    }
    return fail("unknown directive: " + name);
  }

  bool instruction(const std::vector<std::string>& words)
  {
    if (!header.hook) return fail(".hook is missing");
    const auto it = operations.find(words[0]);
    if (it == operations.end())
      return fail("unknown instruction: " + words[0]);
    if (code.size() == MIXPROG_MAX_CODE) return fail("too many instructions");

    const size_t n = words.size();
    MixProgInsn insn = {it->second, 0, 0, 0};
    if (insn.op < MIXPROG_ADD) {
      if (n != 3) return fail("expected 2 operands");
      if (!operand(words[2], insn.a)) return false;
    } else {
      // "add r0, r1" is "add r0, r0, r1". For an instruction that also reads
      // d, this would only be a mistake.
      const bool readsD = insn.op >= MIXPROG_CMOV && insn.op <= MIXPROG_SLEW;
      if (n != 4 && (n != 3 || readsD))
        return fail("expected 3 operands");
      if (!operand(words[n - 2], insn.a)) return false;
      if (insn.op == MIXPROG_CURVE) {
        const auto& curves = res.curves;
        const auto curve = std::find(curves.begin(), curves.end(), words[n - 1]);
        if (curve == curves.end())
          return fail("not a curve: " + words[n - 1]);
        insn.b = curve - curves.begin();
      } else if (!operand(words[n - 1], insn.b)) {
        return false;
      }
    }
    if (!operand(words[1], insn.d)) return false;
    code.push_back(insn);
    codeLines.push_back(res.line);
    return true;
  }
};

}  // namespace

const char* mixProgErrorText(MixProgError error)
{
  switch (error) {
    case MIXPROG_OK:           return "";
    case MIXPROG_ERR_SIZE:     return "size does not match the header";
    case MIXPROG_ERR_VERSION:  return "unknown version of the format";
    case MIXPROG_ERR_HOOK:     return "unknown hook";
    case MIXPROG_ERR_COUNT:    return "too many, no instruction, or no output";
    case MIXPROG_ERR_RESERVED: return "reserved bytes are not 0";
    case MIXPROG_ERR_CONST:    return "constant is not a finite number";
    case MIXPROG_ERR_OP:       return "unknown instruction";
    case MIXPROG_ERR_OPERAND:  return "operand does not exist or is read only";
    case MIXPROG_ERR_NOT_SET:  return "read before it is written";
    case MIXPROG_ERR_OUTPUT:   return "an output is never written";
  }
  return "unknown error";
}

MixAsmResult mixAsm(const std::string& text)
{
  MixAsmResult result;
  Assembler assembler(result);
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    result.line++;
    if (!assembler.line(line)) return result;
  }
  result.line = 0;
  if (!assembler.finish()) result.image.clear();
  return result;
}
