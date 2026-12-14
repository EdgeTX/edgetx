/* Copyright (C) EdgeTX. License GPLv2. */

#pragma once

#include <string>

struct CustomFunctionData;

// shortcut: labels must fit a 255-byte YAML scalar, widen custom-reader lengths to lift this limit.
constexpr unsigned MAX_FUNCTION_TOOL_NAME = 249;

const std::string& getFunctionToolName(const CustomFunctionData* function);
void setFunctionToolName(const CustomFunctionData* function, const std::string& name);
void clearFunctionToolNames(const CustomFunctionData* functions);
void copyFunctionToolName(const CustomFunctionData* destination,
                         const CustomFunctionData* source);
void runFunctionShortcut(const CustomFunctionData* function);
bool functionShortcutsAllowed();
void resetFunctionShortcutTriggers();
