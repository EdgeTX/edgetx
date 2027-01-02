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

#include "pagegroup.h"

#include "mainwindow.h"
#include "model_select.h"
#include "radio_tools.h"
#include "theme_manager.h"
#include "view_main.h"

#if defined(DEBUG)
static uint32_t dsms, dems, end_ms, start_ms;
static bool timepg = false;

static void on_draw_begin(lv_event_t* e)
{
  if (timepg) {
    dsms = time_get_ms();
  }
}
static void on_draw_end(lv_event_t* e)
{
  timepg = false;
  dems = time_get_ms();
  TRACE("tab time: build %ld layout %ld draw %ld total %ld",
        end_ms - start_ms, dsms - end_ms, dems - dsms, dems - start_ms);
}
#endif

//-----------------------------------------------------------------------------

PageGroupHeaderBase::PageGroupHeaderBase(Window* parent, coord_t height, EdgeTxIcon icon, const char* parentTitle) :
    Window(parent, {0, 0, LCD_W, height})
{
  etx_solid_bg(lvobj, COLOR_THEME_SECONDARY1_INDEX);

  hdrIcon = new HeaderIcon(this, icon);

  new HeaderBackIcon(this);

  parentLabel = etx_label_create(lvobj);
  etx_txt_color(parentLabel, COLOR_THEME_PRIMARY2_INDEX);
  lv_obj_set_pos(parentLabel, PageHeader::PAGE_TITLE_LEFT, PageHeader::PAGE_TITLE_TOP);
  lv_obj_set_size(parentLabel, LCD_W - PageHeader::PAGE_TITLE_LEFT - PageGroup::PAGE_GROUP_BACK_BTN_W * 2 - PAD_LARGE * 2, EdgeTxStyles::STD_FONT_HEIGHT);
  lv_label_set_text(parentLabel, parentTitle);

  titleLabel = etx_label_create(lvobj);
  etx_txt_color(titleLabel, COLOR_THEME_PRIMARY2_INDEX);

  lv_obj_set_pos(titleLabel, PageHeader::PAGE_TITLE_LEFT, PageHeader::PAGE_TITLE_TOP + EdgeTxStyles::STD_FONT_HEIGHT);
  lv_obj_set_size(titleLabel, LCD_W - PageHeader::PAGE_TITLE_LEFT - PageGroup::PAGE_GROUP_BACK_BTN_W * 2 - PAD_LARGE * 2, EdgeTxStyles::STD_FONT_HEIGHT);

  setTitle("");
}

void PageGroupHeaderBase::setTitle(const char* title)
{
  if (titleLabel)
    lv_label_set_text(titleLabel, title);
}

void PageGroupHeaderBase::setIcon(EdgeTxIcon newIcon)
{
  if (hdrIcon)
    hdrIcon->setIcon(newIcon);
}

//-----------------------------------------------------------------------------

class PageGroupHeader : public PageGroupHeaderBase
{
 public:
  PageGroupHeader(PageGroup* menu, EdgeTxIcon icon, const char* parentTitle) :
      PageGroupHeaderBase(menu, PageGroup::PAGE_GROUP_BODY_Y, icon, parentTitle)
  {
  }

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return "PageGroupHeader"; }
#endif

 protected:
};

//-----------------------------------------------------------------------------

PageGroupBase::PageGroupBase(coord_t bodyY, EdgeTxIcon icon) :
    NavWindow(MainWindow::instance(), {0, 0, LCD_W, LCD_H}),
    bodyY(bodyY), icon(icon)
{
  etx_solid_bg(lvobj);

  pushLayer(true);

#if defined(DEBUG)
  lv_obj_add_event_cb(lvobj, on_draw_begin, LV_EVENT_COVER_CHECK, nullptr);
  lv_obj_add_event_cb(lvobj, on_draw_end, LV_EVENT_DRAW_POST_END, nullptr);
#endif

  quickMenuMsg.subscribe(Messaging::QUICK_MENU_ITEM_SELECT,
      [=](uint32_t param) {
        if (param)
          onCancel();
      });
}

void PageGroupBase::onCancel()
{
  closeWindow();
}

void PageGroupBase::addPage(const PageDef* page)
{
  pages.emplace_back(page);
}

void PageGroupBase::setCurrentPage(unsigned index)
{
  if (deleted()) return;
  if (currentIndex == index) return;

  currentIndex = index;

  const PageDef* pageDef = pages[index];

  if (isPageGroup())
    QuickMenu::setCurrentPage(pageDef->qmPage, icon);

#if defined(DEBUG)
  start_ms = time_get_ms();
  timepg = true;
#endif

  lv_obj_enable_style_refresh(false);

  // Delete old content
  if (body)
    body->closeWindow();

  // Create, size and build new content
  body = pageDef->create(this);
  body->setRect({0, bodyY, LCD_W, LCD_H - bodyY});
  body->setWindowFlag(NO_FOCUS);
  lv_obj_set_style_max_height(body->getLvObj(), LCD_H - bodyY, LV_PART_MAIN);
  etx_scrollbar(body->getLvObj());
  body->build();

  const char* s = body->getTitle();
  if (!s) s = STR_VAL(pageDef->title);
  header->setTitle(s);
  header->setIcon(pageDef->icon);

  lv_obj_enable_style_refresh(true);
  lv_obj_refresh_style(body->getLvObj(), LV_PART_ANY, LV_STYLE_PROP_ANY);

#if defined(DEBUG)
  end_ms = time_get_ms();
#endif
}

#if defined(HARDWARE_KEYS)
void PageGroupBase::doKeyShortcut(event_t event)
{
  QMPage pg = g_eeGeneral.getKeyShortcut(event);
  if (pg == QM_APP) {
    onCancel();
    runLuaTool(g_eeGeneral.getKeyToolName(event));
  } else if (pg == QM_OPEN_QUICK_MENU) {
    QuickMenu::openQuickMenu();
  } else {
    if (QuickMenu::subMenuIcon(pg) == icon) {
      setCurrentPage(QuickMenu::pageIndex(pg));
    } else {
      onCancel();
      QuickMenu::openPage(pg);
    }
  }
}

void PageGroupBase::onPressPGUP() { prevPage(); }
void PageGroupBase::onPressPGDN() { nextPage(); }
void PageGroupBase::onLongPressPGUP() { prevPage(); }
void PageGroupBase::onLongPressPGDN() { nextPage(); }
void PageGroupBase::onLongPressRTN() { onCancel(); }
#endif

bool PageGroupBase::hasSubMenu(QMPage qmPage)
{
  for (uint8_t i = 0; i < pages.size(); i += 1) {
    if (pages[i]->qmPage == qmPage)
      return true;
  }
  return false;
}

coord_t PageGroupBase::getScrollY()
{
  return lv_obj_get_scroll_y(body->getLvObj());
}

void PageGroupBase::setScrollY(coord_t y)
{
  lv_obj_scroll_to_y(body->getLvObj(), y, LV_ANIM_OFF);
}

void PageGroupBase::chgPage(int dir)
{
  int idx = currentIndex;
  do {
    idx += dir;
    if (idx < 0) idx = pages.size() - 1;
    if (idx >= (int)pages.size()) idx = 0;
  } while (pages[idx]->enabled && !pages[idx]->enabled());
  setCurrentPage(idx);
}

//-----------------------------------------------------------------------------

PageGroup::PageGroup(EdgeTxIcon icon, const char* title, const PageDef pages[]) :
    PageGroupBase(PAGE_GROUP_BODY_Y, icon)
{
  setWindowFlag(IS_PAGE_GROUP);

  header = new PageGroupHeader(this, icon, title);

  for (int i = 0; pages[i].icon < EDGETX_ICONS_COUNT; i += 1) {
    if (pages[i].create)
      addPage(&pages[i]);
  }

#if defined(HARDWARE_TOUCH)
  header->addCustomButton(0, 0, [=]() { QuickMenu::openQuickMenu(); });
  header->addCustomButton(LCD_W - EdgeTxStyles::MENU_HEADER_HEIGHT, 0, [=]() { onCancel(); });
#endif

  onClosing([=]{
    storageCheck(true);
    ViewMain::instance()->updateTopbarVisibility();
  });
}

//-----------------------------------------------------------------------------

class TabsGroupHeader : public PageGroupHeaderBase
{
 public:
  TabsGroupHeader(TabsGroup* menu, EdgeTxIcon icon, const char* parentTitle) :
      PageGroupHeaderBase(menu, TabsGroup::TABS_GROUP_BODY_Y, icon, parentTitle)
  {
#if PORTRAIT
    lv_obj_set_pos(parentLabel, PageGroup::PAGE_GROUP_TOP_BAR_H + PAD_LARGE, PAD_MEDIUM * 2);
    lv_obj_set_size(parentLabel, LCD_W - PageGroup::PAGE_GROUP_TOP_BAR_H * 2 - PAD_LARGE * 2, PageGroup::PAGE_GROUP_TOP_BAR_H - PAD_MEDIUM * 2);

    auto sep = lv_obj_create(lvobj);
    etx_solid_bg(sep);
    lv_obj_set_pos(sep, 0, EdgeTxStyles::MENU_HEADER_HEIGHT);
    lv_obj_set_size(sep, LCD_W, TabsGroup::TABS_GROUP_TOP_BAR_H - EdgeTxStyles::MENU_HEADER_HEIGHT);

    lv_obj_set_style_pad_left(titleLabel, PAD_MEDIUM, LV_PART_MAIN);
    lv_obj_set_style_pad_top(titleLabel, 1, LV_PART_MAIN);
    lv_obj_set_pos(titleLabel, 0, TabsGroup::TABS_GROUP_TOP_BAR_H);
    lv_obj_set_size(titleLabel, LCD_W, TabsGroup::TABS_GROUP_ALT_TITLE_H);
#endif

    prevBtn = new IconButton(this, ICON_BTN_PREV, LCD_W - PageGroup::PAGE_GROUP_BACK_BTN_W * 3, PAD_MEDIUM, [=]() {
      menu->prevPage();
      return 0;
    });

    nextBtn = new IconButton(this, ICON_BTN_NEXT, LCD_W - PageGroup::PAGE_GROUP_BACK_BTN_W * 2, PAD_MEDIUM, [=]() {
      menu->nextPage();
      return 0;
    });
  }

#if defined(DEBUG_WINDOWS)
  std::string getName() const override { return "TabsGroupHeader"; }
#endif

 protected:
  IconButton* nextBtn = nullptr;
  IconButton* prevBtn = nullptr;
};

//-----------------------------------------------------------------------------

TabsGroup::TabsGroup(EdgeTxIcon icon, const char* parentLabel) :
    PageGroupBase(TABS_GROUP_BODY_Y, icon)
{
  header = new TabsGroupHeader(this, icon, parentLabel);

#if defined(HARDWARE_TOUCH)
  header->addCustomButton(0, 0, [=]() { QuickMenu::openQuickMenu(); });
  header->addCustomButton(LCD_W - EdgeTxStyles::MENU_HEADER_HEIGHT, 0, [=]() { onCancel(); });
#endif
}
