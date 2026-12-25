/*
 * Copyright (C) EdgeTX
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

#include "gtests.h"

// Only the address sanitizer can tell how much memory is in use
#if defined(__has_feature)
  #if __has_feature(address_sanitizer)
    #define COUNTS_MEMORY
  #endif
#endif
#if defined(__SANITIZE_ADDRESS__)
  #define COUNTS_MEMORY
#endif

#if defined(COLORLCD) && defined(LUA) && defined(COUNTS_MEMORY)

#include <filesystem>
#include <fstream>

#include "location.h"
#include "lua/lua_api.h"
#include "lua/lua_states.h"
#include "widget.h"

extern "C" size_t __sanitizer_get_current_allocated_bytes();

// The radio unloads the Lua widgets when USB storage starts, and loads them
// again when it ends
TEST(LuaWidgetFactory, unloadFreesTheWidget)
{
  namespace fs = std::filesystem;
  const auto root = fs::temp_directory_path() / "edgetx-gtest-lua-widget";
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "WIDGETS" / "Test", ec);
  ASSERT_FALSE(ec);
  std::ofstream(root / "WIDGETS" / "Test" / "main.lua") << R"(
    return {
      name = "Test",
      options = { { "Size", VALUE, 1, 0, 9 }, { "On", BOOL, 1 } },
      create = function(zone, options) return {} end,
      translate = function(name) return "Translated " .. name end,
    })";
  simuFatfsSetPaths(root.string().c_str(), nullptr);

  auto loadAndUnload = []() {
    luaInitThemesAndWidgets();
    EXPECT_NE(WidgetFactory::getWidgetFactory("Test"), nullptr);
    luaUnregisterWidgets();
    luaClose(&lsWidgets);
  };

  loadAndUnload();
  const size_t used = __sanitizer_get_current_allocated_bytes();
  loadAndUnload();
  EXPECT_EQ(__sanitizer_get_current_allocated_bytes(), used);

  simuFatfsSetPaths(TESTS_PATH, nullptr);
  fs::remove_all(root, ec);
}

#endif
