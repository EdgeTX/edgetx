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
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <map>
#include <sstream>

#include "mixlang.h"

// Assembles, checks and runs mixer programs with the code of the firmware

static const char usage[] =
    "mixprog asm <program>    print the image in hex\n"
    "mixprog text <program>   print the program as text for the assembler\n"
    "mixprog check <program>  check a program and show its size\n"
    "mixprog run <program> <inputs.csv> [name=value]...\n"
    "                         run it once for each line, and print the outputs\n"
    "\n"
    "<program> is a text in the language of mixer programs (program ...) or for\n"
    "the assembler (.program ...), or an image in hex.\n"
    "\n"
    "The first line of the CSV file has the names of the columns: all inputs,\n"
    "dt (in seconds, otherwise 0.01), and commit (0: flight mode that is being\n"
    "faded out). A column with the name of an output is compared with it.\n"
    "\n"
    "name=value sets a parameter. Without it, the program must have a value. For a curve, the value is a list of points\n"
    "with the same distance from -1 to 1: expo=-1,-0.2,0,0.2,1\n"
    "\n"
    "In an image, the names are in0, param0, out0 and curve0.\n";

static const float tolerance = 0.001f;

typedef std::map<std::string, std::vector<float>> Values;

static int fail(const std::string& text)
{
  fprintf(stderr, "%s\n", text.c_str());
  return 1;
}

static bool readFile(const char* path, std::string& text)
{
  std::ifstream file(path);
  std::stringstream content;
  if (!file || !(content << file.rdbuf())) return false;
  text = content.str();
  return true;
}

static bool parseHex(const std::string& text, std::vector<uint8_t>& image)
{
  std::string digits;
  for (char c : text) {
    if (strchr(" \t\r\n", c)) continue;
    if (!isxdigit((unsigned char)c)) return false;
    digits += c;
  }
  for (size_t i = 0; i + 1 < digits.size(); i += 2)
    image.push_back(strtoul(digits.substr(i, 2).c_str(), nullptr, 16));
  return !digits.empty() && digits.size() % 2 == 0;
}

static std::vector<std::string> numbered(const char* name, uint8_t count)
{
  std::vector<std::string> names;
  for (int i = 0; i < count; i++) names.push_back(name + std::to_string(i));
  return names;
}

// Error text, or empty
static std::string load(const char* path, MixLangResult& program, MixProg& prog)
{
  std::string text;
  if (!readFile(path, text)) return std::string(path) + ": cannot be read";
  uint16_t pos;
  if (parseHex(text, program.image)) {
    const MixProgError error =
        mixProgLoad(program.image.data(), program.image.size(), &prog, &pos);
    if (error)
      return std::string(path) + ": instruction " + std::to_string(pos) + ": " +
             mixProgErrorText(error);
    program.name = "image";
    program.inputs = numbered("in", prog.inputCount);
    program.params = numbered("param", prog.paramCount);
    program.outputs = numbered("out", prog.outputCount);
    program.curves = numbered("curve", prog.curveCount);
    program.ranges.assign(prog.paramCount, {false, false, 0, 0, 0});
    return "";
  }
  program = mixTranslate(text);
  if (!program.error.empty())
    return std::string(path) + ":" + std::to_string(program.line) + ": " +
           program.error;
  mixProgLoad(program.image.data(), program.image.size(), &prog, &pos);
  return "";
}

static void printImage(const std::vector<uint8_t>& image)
{
  for (size_t i = 0; i < image.size(); i++) {
    const bool end = i + 1 == image.size() || i % 32 == 31;
    printf("%02x%s", image[i], end ? "\n" : i % 4 == 3 ? " " : "");
  }
}

static void printNames(const char* title, const std::vector<std::string>& names)
{
  printf("%-13s", title);
  for (const auto& name : names) printf(" %s", name.c_str());
  printf("\n");
}

static bool parseNumber(const std::string& text, float& value)
{
  char* end;
  value = strtof(text.c_str(), &end);
  return end != text.c_str() && end[strspn(end, " \r")] == 0 && isfinite(value);
}

static bool parseList(const std::string& text, std::vector<float>& values)
{
  std::istringstream in(text);
  std::string word;
  while (std::getline(in, word, ',')) {
    float value;
    if (!parseNumber(word, value)) return false;
    values.push_back(value);
  }
  return !values.empty();
}

static float evalCurve(void* ctx, uint8_t curve, float x)
{
  const auto& points = (*(const std::vector<std::vector<float>>*)ctx)[curve];
  const int last = points.size() - 1;
  const float pos = (fmaxf(-1, fminf(1, x)) + 1) / 2 * last;
  const int i = pos >= last ? last - 1 : (int)pos;
  return points[i] + (points[i + 1] - points[i]) * (pos - i);
}

static int run(const char* path, const MixLangResult& program,
               const MixProg& prog, const char* csvPath, Values settings)
{
  std::vector<float> params;
  std::vector<std::vector<float>> curves;
  for (size_t i = 0; i < program.params.size(); i++) {
    const std::string& name = program.params[i];
    const MixLangParam& range = program.ranges[i];
    if (range.hasValue && !settings.count(name))
      settings[name] = {range.value};
    if (settings[name].size() != 1)
      return fail("parameter needs one value: " + name);
    const float value = settings[name][0];
    if (range.hasRange && (value < range.min || value > range.max))
      return fail("not in the range of the parameter: " + name);
    params.push_back(settings[name][0]);
    settings.erase(name);
  }
  for (const auto& name : program.curves) {
    if (settings[name].size() < 2)
      return fail("curve needs at least 2 points: " + name);
    curves.push_back(settings[name]);
    settings.erase(name);
  }
  if (!settings.empty())
    return fail(std::string(path) + " does not have: " + settings.begin()->first);

  std::string text, line;
  if (!readFile(csvPath, text))
    return fail(std::string(csvPath) + ": cannot be read");
  std::istringstream csv(text);
  std::vector<std::string> columns;
  std::getline(csv, line);
  std::istringstream head(line);
  std::string word;
  while (std::getline(head, word, ',')) {
    std::istringstream(word) >> word;
    columns.push_back(word);
  }
  auto column = [&](const std::string& name) {
    for (size_t i = 0; i < columns.size(); i++)
      if (columns[i] == name) return (int)i;
    return -1;
  };
  for (const auto& name : program.inputs)
    if (column(name) < 0)
      return fail(std::string(csvPath) + ": column is missing: " + name);
  size_t known = 0;
  for (const auto& name : columns) {
    known += name == "dt" || name == "commit";
    for (const auto& input : program.inputs) known += name == input;
    for (const auto& output : program.outputs) known += name == output;
  }
  if (known != columns.size())
    return fail(std::string(csvPath) + ": unknown column, or a column twice");

  MixProgInstance inst;
  mixProgInit(&inst, &prog, params.data());
  for (size_t i = 0; i < program.outputs.size(); i++)
    printf("%s%s", i ? "," : "", program.outputs[i].c_str());
  printf("\n");

  int errors = 0;
  for (int nr = 2; std::getline(csv, line); nr++) {
    if (line.find_first_not_of(" \r") == std::string::npos) continue;
    std::vector<float> row;
    if (!parseList(line, row) || row.size() != columns.size())
      return fail(std::string(csvPath) + ":" + std::to_string(nr) +
                  ": wrong number of values, or not a number");
    std::vector<float> inputs;
    for (const auto& name : program.inputs)
      inputs.push_back(row[column(name)]);
    const int dt = column("dt"), commit = column("commit");
    const MixProgInputs in = {inputs.data(), dt < 0 ? 0.01f : row[dt],
                              evalCurve, &curves};
    float outputs[MIXPROG_MAX_OUTPUTS];
    mixProgRun(&inst, &in, commit < 0 || row[commit] != 0, outputs);

    for (size_t i = 0; i < program.outputs.size(); i++)
      printf("%s%.6g", i ? "," : "", (double)outputs[i]);
    printf("\n");
    for (size_t i = 0; i < program.outputs.size(); i++) {
      const int c = column(program.outputs[i]);
      if (c >= 0 && fabsf(row[c] - outputs[i]) > tolerance) {
        fprintf(stderr, "%s:%d: %s is %.6g, expected %.6g\n", csvPath, nr,
                program.outputs[i].c_str(), (double)outputs[i], (double)row[c]);
        errors++;
      }
    }
  }
  if (errors) return fail(std::to_string(errors) + " wrong values");
  return 0;
}

int main(int argc, char** argv)
{
  const std::string command = argc > 2 ? argv[1] : "";
  const bool isRun = command == "run" && argc > 3;
  if (!isRun && !((command == "asm" || command == "text" || command == "check") && argc == 3)) {
    fputs(usage, stderr);
    return 2;
  }

  MixLangResult program;
  MixProg prog;
  const std::string error = load(argv[2], program, prog);
  if (!error.empty()) return fail(error);

  if (command == "asm") {
    printImage(program.image);
    return 0;
  }
  if (command == "text") {
    if (program.assembly.empty()) return fail("an image has no text");
    fputs(program.assembly.c_str(), stdout);
    return 0;
  }
  if (command == "check") {
    printf("%-13s %s, for the hook %s\n", "program", program.name.c_str(),
           prog.hook == MIXPROG_HOOK_SWITCH ? "switch" : "source");
    printf("%-13s %d of %d\n", "instructions", prog.codeCount,
           MIXPROG_MAX_CODE);
    printf("%-13s %d of %d\n", "constants", prog.constCount,
           MIXPROG_MAX_CONSTS);
    printf("%-13s %d of %d\n", "state", prog.stateCount, MIXPROG_MAX_STATE);
    printf("%-13s %d bytes\n", "image", (int)program.image.size());
    printNames("inputs", program.inputs);
    printNames("parameters", program.params);
    printNames("curves", program.curves);
    printNames("outputs", program.outputs);
    return 0;
  }

  Values settings;
  for (int i = 4; i < argc; i++) {
    const std::string arg = argv[i];
    const size_t equal = arg.find('=');
    if (equal == std::string::npos ||
        !parseList(arg.substr(equal + 1), settings[arg.substr(0, equal)]))
      return fail("expected name=value: " + arg);
  }
  return run(argv[2], program, prog, argv[3], settings);
}
