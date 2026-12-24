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

#include "messaging.h"
#include "quick_menu.h"

class HeaderIcon;
class PageGroupContent;

//-----------------------------------------------------------------------------

enum PageDefAction {
  PAGE_CREATE,
  PAGE_ACTION
};

struct PageDef {
  EdgeTxIcon icon;
  STR_TYP qmTitle;
  STR_TYP title;
  PageDefAction pageAction;
  QMPage qmPage;
  std::function<PageGroupContent*(Window* parent)> create;
  std::function<bool()> enabled;
  std::function<void()> action;
};

//-----------------------------------------------------------------------------

class PageGroupContent : public Window
{
 public:
  PageGroupContent(Window* parent, PaddingSize padding = PAD_SMALL) : Window(parent, rect_t{})
  {
    padAll(padding);
  }

  virtual void build() = 0;
  virtual const char* getTitle() { return nullptr; }

 protected:
};

//-----------------------------------------------------------------------------

class PageGroupHeaderBase : public Window
{
 public:
  PageGroupHeaderBase(Window* parent, coord_t height, EdgeTxIcon icon, const char* parentTitle);

  void setTitle(const char* title);
  void setIcon(EdgeTxIcon newIcon);

 protected:
  lv_obj_t* titleLabel = nullptr;
  lv_obj_t* parentLabel = nullptr;
  HeaderIcon* hdrIcon = nullptr;
};

//-----------------------------------------------------------------------------

class PageGroupBase : public NavWindow
{
 public:
  PageGroupBase(coord_t bodyY, EdgeTxIcon icon);

  void setCurrentPage(unsigned index);

  void onCancel() override;

  void addPage(const PageDef* page);

  bool hasSubMenu(QMPage n);

  coord_t getScrollY();
  void setScrollY(coord_t y);

  EdgeTxIcon getIcon() const { return icon; }

  const PageDef* getCurrentPage() const { return pages[currentIndex]; }

  void chgPage(int dir);
  void nextPage() { chgPage(1); }
  void prevPage() { chgPage(-1); }

 protected:
  uint8_t currentIndex = 255;
  PageGroupHeaderBase* header = nullptr;
  PageGroupContent* body = nullptr;
  coord_t bodyY;
  EdgeTxIcon icon;
  Messaging quickMenuMsg;
  std::vector<const PageDef*> pages;

#if defined(HARDWARE_KEYS)
  void doKeyShortcut(event_t event) override;
  void onPressPGUP() override;
  void onPressPGDN() override;
  void onLongPressPGUP() override;
  void onLongPressPGDN() override;
  void onLongPressRTN() override;
#endif
};

//-----------------------------------------------------------------------------

class PageGroup : public PageGroupBase
{
 public:
  explicit PageGroup(EdgeTxIcon icon, const char* title, const PageDef pages[]);

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return "PageGroup"; }
#endif

  static LAYOUT_VAL_SCALED(PAGE_GROUP_TOP_BAR_H, 45)
  static constexpr coord_t PAGE_GROUP_BACK_BTN_W = PAGE_GROUP_TOP_BAR_H;
  static constexpr coord_t PAGE_GROUP_BACK_BTN_XO = PAGE_GROUP_TOP_BAR_H;
  static constexpr coord_t PAGE_GROUP_BODY_Y = PAGE_GROUP_TOP_BAR_H;

 protected:
};

//-----------------------------------------------------------------------------

class TabsGroup : public PageGroupBase
{
 public:
  explicit TabsGroup(EdgeTxIcon icon, const char* parentTitle);

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return "TabsGroup"; }
#endif

  static LAYOUT_ORIENTATION_SCALED(TABS_GROUP_TOP_BAR_H, 45, 48)
  static LAYOUT_ORIENTATION(TABS_GROUP_ALT_TITLE_H, 0, EdgeTxStyles::STD_FONT_HEIGHT)
  static constexpr coord_t TABS_GROUP_BODY_Y = TABS_GROUP_TOP_BAR_H + TABS_GROUP_ALT_TITLE_H;

 protected:
};
