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

#include "pagegroup.h"

typedef void (*ToolExec)(const std::string& path);

struct ToolEntry {
  std::string label;
  std::string path;
  ToolExec exec;
};

extern void loadLuaTools();
extern void getLuaToolNames(std::vector<std::string>& nameList);
extern const ToolEntry* getLuaTool(int n);
extern int getLuaToolId(const std::string nm);
extern void runLuaTool(const std::string nm);

class RadioToolsPage : public PageGroupItem
{
 public:
  RadioToolsPage(const PageDef& pageDefageDef);

  void build(Window* window) override;

 protected:
  void rebuild(Window* window);
  Window* window = nullptr;
  uint8_t linesCount = 0;
};

struct BuiltinTool {
  STR_TYP name;
  std::function<bool()> available;
  ToolExec run;

  BuiltinTool(STR_TYP(name), std::function<bool()> available, ToolExec run);
};
