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

#include "quick_menu.h"

#include "edgetx.h"
#include "etx_lv_theme.h"
#include "mainwindow.h"
#include "keyboard_base.h"
#include "model_select.h"
#include "quick_menu_group.h"
#include "radio_tools.h"
#include "screen_setup.h"
#include "theme_manager.h"
#include "view_channels.h"
#include "view_main.h"
#include "function_shortcuts.h"
#include "standalone_lua.h"

//-----------------------------------------------------------------------------

bool QMMainDef::isSubMenu(QMPage page) const
{
  for (int i = 0; subMenuItems[i].icon < EDGETX_ICONS_COUNT; i += 1)
    if (subMenuItems[i].qmPage == page)
      return true;
  return false;
}

bool QMMainDef::isSubMenu(QMPage page, EdgeTxIcon curIcon) const
{
  if ((icon != EDGETX_ICONS_COUNT) && (icon != curIcon))
    return false;
  return isSubMenu(page);
}

int QMMainDef::getIndex(QMPage n) const
{
  for (int i = 0; subMenuItems[i].icon < EDGETX_ICONS_COUNT; i += 1)
    if (subMenuItems[i].qmPage == n)
      return i;
  return -1;
}

//-----------------------------------------------------------------------------

class QuickSubMenu
{
 public:
  QuickSubMenu(Window* parent, QuickMenu* quickMenu, const QMMainDef* mainDef):
    parent(parent), quickMenu(quickMenu), mainDef(mainDef)
  {}

  bool isSubMenu(QMPage n)
  {
    return mainDef->isSubMenu(n);
  }

  bool isSubMenu(QMPage n, EdgeTxIcon curIcon)
  {
    return mainDef->isSubMenu(n, curIcon);
  }

  bool isSubMenu(ButtonBase* b)
  {
    return menuButton == b;
  }

  int getIndex(QMPage n)
  {
    return mainDef->getIndex(n);
  }

  ButtonBase* addButton()
  {
    menuButton = quickMenu->getTopMenu()->addButton(mainDef->icon, STR_VAL(mainDef->qmTitle),
                        [=]() -> uint8_t {
                          activate();
                          return 0;
                        }, 
                        mainDef->enabled,
                        [=](bool focus) {
                          if (!quickMenu->deleted()) {
                            if (focus) {
                              if (!subMenu) buildSubMenu();
                              quickMenu->getTopMenu()->setCurrent(menuButton);
                            }
                            if (subMenu)
                              subMenu->show(focus);
                            if (!focus && quickMenu->getTopMenu())
                              quickMenu->getTopMenu()->setGroup();
                          }
                        });

    return menuButton;
  }

  void enableSubMenu()
  {
    subMenu->activate();
    quickMenu->enableSubMenu();
  }

  void setDisabled(bool all)
  {
    if (subMenu)
      subMenu->setDisabled(all);
  }

  void setCurrent(QMPage n)
  {
    if (!subMenu) buildSubMenu();
    quickMenu->getTopMenu()->setCurrent(menuButton);
    quickMenu->getTopMenu()->setDisabled(false);
    subMenu->setCurrent(getIndex(n));
    enableSubMenu();
  }

  void activate()
  {
    if (!subMenu) buildSubMenu();
    quickMenu->getTopMenu()->setCurrent(menuButton);
    quickMenu->getTopMenu()->setDisabled(false);
    quickMenu->getTopMenu()->clearFocus();
    enableSubMenu();
  }

  void buildSubMenu()
  {
    subMenu = new QuickMenuGroup(parent);

    for (int i = 0; mainDef->subMenuItems[i].icon < EDGETX_ICONS_COUNT; i += 1) {
      auto pg = mainDef->subMenuItems[i].qmPage;
      const char* title;
      if (pg < QM_APP) {
        title = STR_VAL(mainDef->subMenuItems[i].qmTitle);
      } else {
        title = getLuaTool(pg - QM_APP)->label.c_str();
      }
      subMenu->addButton(mainDef->subMenuItems[i].icon, title,
          std::bind(&QuickSubMenu::onPress, this, i),
          mainDef->subMenuItems[i].enabled,
          [=](bool focus) { if (focus) QuickMenu::setCurrentPage(mainDef->subMenuItems[i].qmPage, mainDef->icon); });
    }

    doLayout();
    subMenu->hide();
    subMenu->setDisabled(true);
  }

  uint8_t onPress(int n)
  {
    if (mainDef->subMenuItems[n].pageAction == PAGE_CREATE) {
      quickMenu->getTopMenu()->clearFocus();
      int pgIdx = getPageNumber(n);
      if (quickMenu->getPageGroup() && quickMenu->isInMenu(quickMenu->getPageGroup()->getIcon()) && quickMenu->getPageGroup()->hasSubMenu(mainDef->subMenuItems[n].qmPage)) {
        quickMenu->onSelect(false);
        quickMenu->getPageGroup()->setCurrentTab(pgIdx);
      } else {
        quickMenu->onSelect(true);
        auto pg = new PageGroup(mainDef->icon, STR_VAL(mainDef->title), mainDef->subMenuItems);
        pg->setCurrentTab(pgIdx);
      }
    } else {
      quickMenu->getTopMenu()->setCurrent(menuButton);
      quickMenu->getTopMenu()->setDisabled(false);
      quickMenu->getTopMenu()->clearFocus();
      enableSubMenu();
      onSelect(true);
      mainDef->subMenuItems[n].action();
    }
    return 0;
  }

  void onSelect(bool close)
  {
    quickMenu->onSelect(close);
  }

  int getPageNumber(int iconNumber)
  {
    int pageNumber = 0;
    for (int i = 0; i < iconNumber; i += 1)
      if (mainDef->subMenuItems[i].pageAction == PAGE_CREATE)
        pageNumber += 1;
    return pageNumber;
  }

  void doLayout()
  {
    if (subMenu)
      subMenu->doLayout(QuickMenu::QM_SUB_COLS);
  }

  void clearSubMenu()
  {
    if (subMenu) {
      subMenu->closeWindow();
      subMenu = nullptr;
    }
  }

 protected:
  Window* parent;
  QuickMenu* quickMenu;
  const QMMainDef* mainDef;
  QuickMenuGroup* subMenu = nullptr;
  ButtonBase* menuButton = nullptr;
};

//-----------------------------------------------------------------------------

QuickMenu* QuickMenu::instance = nullptr;
QMPage QuickMenu::curPage = QM_NONE;
EdgeTxIcon QuickMenu::curIcon = EDGETX_ICONS_COUNT;

void QuickMenu::openQuickMenu()
{
  if (instance && instance->isVisible())
    return;

  if (!instance)
    instance = new QuickMenu();

  QMPage qmPage = QM_NONE;
  PageGroup* p = Window::pageGroup();
  if (p)
    qmPage = p->getCurrentTab()->pageId();

  instance->openQM(p, qmPage);
}

void QuickMenu::shutdownQuickMenu()
{
  if (instance) instance->closeWindow();
}

QuickMenu::QuickMenu() :
    NavWindow(MainWindow::instance(), {QM_X, QM_Y, QM_W, QM_H})
{
  setWindowFlag(OPAQUE);

  etx_solid_bg(lvobj, COLOR_THEME_QM_BG_INDEX);

  auto sep = lv_obj_create(lvobj);
  etx_solid_bg(sep, COLOR_THEME_QM_FG_INDEX);
  lv_obj_set_size(sep, QM_W, PAD_THREE);

  auto mask = getBuiltinIcon(ICON_TOP_LOGO);
  new StaticIcon(this, (QM_W - mask->width) / 2, 0, ICON_TOP_LOGO, COLOR_THEME_QM_FG_INDEX);
  mask = getBuiltinIcon(ICON_BTN_CLOSE);
  new StaticIcon(this, LCD_W - mask->width + 1, (EdgeTxStyles::UI_ELEMENT_HEIGHT - mask->height) / 2, ICON_BTN_CLOSE, COLOR_THEME_QM_FG_INDEX);

  new ButtonBase(
    this, {0, 0, QM_W, EdgeTxStyles::UI_ELEMENT_HEIGHT},
    [=]() -> uint8_t {
      inSubMenu = false;
      onCancel();
      return 0;
    },
    window_create);

  auto box = new Window(this, {QM_MAIN_X, QM_MAIN_Y, QM_MAIN_W, QM_MAIN_H});

  mainMenu = new QuickMenuGroup(box);

  box = new Window(this, {QM_SUB_X, QM_SUB_Y, QM_SUB_W, QM_SUB_H});

  updateFavorites();

  for (int i = 0; qmTopItems[i].icon != EDGETX_ICONS_COUNT; i += 1) {
    if (qmTopItems[i].pageAction == QM_ACTION) {
      mainMenu->addButton(qmTopItems[i].icon, STR_VAL(qmTopItems[i].qmTitle),
                  [=]() { topMenuAction(i); }, qmTopItems[i].enabled);
    } else {
      auto sub = new QuickSubMenu(box, this, &qmTopItems[i]);
      sub->addButton();
      subMenus.emplace_back(sub);
    }
  }

  onClosing([=] () {
    instance = nullptr;
  });
}

void QuickMenu::openQM(PageGroupBase* newPageGroup, QMPage newCurPage)
{
  pushLayer();

  mainMenu->doLayout(QM_MAIN_COLS);
  for (size_t i = 0; i < subMenus.size(); i += 1)
    subMenus[i]->doLayout();

  // If opening from Favorites check that page is still in Favorites list
  // Handle case where Favorites was edited and Radio Settings was removed
  // from Favorites list
  if (newPageGroup && (newPageGroup->getIcon() == ICON_QM_FAVORITES)) {
    bool hasPage = false;
    for (int i = 0; favoritesMenuItems[i].icon != EDGETX_ICONS_COUNT; i += 1)
      if (favoritesMenuItems[i].qmPage == curPage) {
        hasPage = true;
        break;
      }
    if (!hasPage) {
      newPageGroup = nullptr;
      curPage = QM_NONE;
    }
  }

  show();
  lv_obj_move_foreground(lvobj);
  if (newPageGroup) {
    pageGroup = newPageGroup;
    curPage = newCurPage;
    curIcon = pageGroup->getIcon();
    mainMenu->setDisabled(false);
    mainMenu->clearFocus();
    setFocus(curPage);
  } else {
    pageGroup = nullptr;
    mainMenu->clearFocus();
    if (curPage != QM_MANAGE_MODELS && curPage != QM_NONE) {
      mainMenu->setDisabled(false);
      setFocus(curPage);
    } else {
      for (int i = 0; qmTopItems[i].icon != EDGETX_ICONS_COUNT; i += 1) {
        if (qmTopItems[i].qmPage == curPage && qmTopItems[i].pageAction == QM_ACTION) {
          mainMenu->setCurrent(i);
          break;
        }
      }
      focusMainMenu();
    }
  }
}

void QuickMenu::selected()
{
  if (instance)
    instance->onSelect(true);
}

void QuickMenu::topMenuAction(int n)
{
  selected();
  setCurrentPage(qmTopItems[n].qmPage, qmTopItems[n].icon);
  qmTopItems[n].action();
}

void QuickMenu::openPage(QMPage page)
{
  for (int i = FIRST_SEARCH_IDX; qmTopItems[i].icon != EDGETX_ICONS_COUNT; i += 1) {
    if (qmTopItems[i].pageAction == QM_ACTION) {
      if (qmTopItems[i].qmPage == page) {
        topMenuAction(i);
        return;
      }
    } else {
      const PageDef* sub = qmTopItems[i].subMenuItems;
      for (int j = 0, k = 0; sub[j].icon != EDGETX_ICONS_COUNT; j += 1) {
        if (sub[j].qmPage == page) {
          selected();
          setCurrentPage(page, qmTopItems[i].icon);
          if (sub[j].pageAction == PAGE_ACTION) {
            sub[j].action();
          } else {
            auto pg = new PageGroup(qmTopItems[i].icon, STR_VAL(qmTopItems[i].title), sub);
            pg->setCurrentTab(k);
            return;
          }
        } else if (sub[j].pageAction == PAGE_CREATE) {
          k += 1;
        }
      }
    }
  }
}

bool QuickMenu::isShortcutAvailable(int destination)
{
  if (destination == QM_NONE || destination == QM_OPEN_QUICK_MENU)
    return true;
  if (destination >= QM_APP) {
#if defined(LUA)
    auto tool = getLuaTool(destination - QM_APP);
    return tool && tool->label.size() <= MAX_FUNCTION_TOOL_NAME;
#else
    return false;
#endif
  }
  // These entries change configuration rather than navigate to a page.
  if (destination == QM_TOOLS_RESET || destination == QM_UI_ADD_PG)
    return false;
  for (int i = FIRST_SEARCH_IDX; qmTopItems[i].icon != EDGETX_ICONS_COUNT; ++i) {
    const auto& group = qmTopItems[i];
    if (group.enabled && !group.enabled()) continue;
    if (group.pageAction == QM_ACTION) {
      if (group.qmPage == destination) return true;
    } else {
      for (auto page = group.subMenuItems; page->icon != EDGETX_ICONS_COUNT; ++page)
        if (page->qmPage == destination)
          return !page->enabled || page->enabled();
    }
  }
  return false;
}

bool functionShortcutsAllowed()
{
  auto top = Window::topWindow();
  if (!top || areKeysLocked() || Keyboard::keyboardWindow()) return false;
#if defined(LUA)
  if (auto tool = StandaloneLuaWindow::instance())
    return top == tool && tool->canSwitchTool() &&
           (!tool->useLvglLayout() || !lv_group_get_editing(lv_group_get_default()));
  if (luaState != INTERPRETER_RUNNING) return false;
#endif
  if (top == QuickMenu::activeMenu() || top->hasWindowFlag(IS_CHANNEL_MONITOR))
    return true;
  if (top->isPageGroup())
    return !lv_group_get_editing(lv_group_get_default());
  if (!ViewMain::canRunShortcut()) return false;
  auto main = ViewMain::instance();
  return top == main || top == (Window*)main->getTopbar();
}

void runFunctionShortcut(const CustomFunctionData* function)
{
  if (!functionShortcutsAllowed()) return;
  auto page = (QMPage)CFN_PARAM(function);
  if (page == QM_NONE) return;
#if defined(LUA)
  auto current = StandaloneLuaWindow::instance();
  if (current && page != QM_APP) return;
  if (page == QM_APP) {
    loadLuaTools();
    auto tool = getLuaTool(getLuaToolId(getFunctionToolName(function)));
    if (!tool || f_stat(tool->path.c_str(), nullptr) != FR_OK) {
      POPUP_BUBBLE(STR_NO_SCRIPTS_ON_SD, 1500, DEFAULT_BUBBLE_WIDTH, DEFAULT_BUBBLE_Y);
      return;
    }
    if (current && current->running(tool->path)) return;
  }
#endif
  if (page != QM_APP && !QuickMenu::isShortcutAvailable(page)) return;

  // Consume simultaneous edges before changing the active window.
  resetFunctionShortcutTriggers();
  auto top = Window::topWindow();
  if (page == QM_OPEN_QUICK_MENU) {
    QuickMenu::openQuickMenu();
    return;
  }
  if (auto menu = QuickMenu::activeMenu()) {
    menu->onSelect(true);
  } else if (top->isPageGroup() || top->hasWindowFlag(IS_CHANNEL_MONITOR)) {
    auto group = static_cast<PageGroupBase*>(top);
    if (top->isPageGroup() && group->hasSubMenu(page) &&
        QuickMenu::subMenuIcon(page) == group->getIcon()) {
      group->setCurrentTab(QuickMenu::pageIndex(page));
      return;
    }
    group->onCancel();
  }
#if defined(LUA)
  if (page == QM_APP) {
    if (current) current->closeWindow();
    runLuaTool(getFunctionToolName(function));
    return;
  }
#endif
  QuickMenu::openPage(page);
}

EdgeTxIcon QuickMenu::subMenuIcon(QMPage page)
{
  for (int i = FIRST_SEARCH_IDX; qmTopItems[i].icon != EDGETX_ICONS_COUNT; i += 1) {
    if (qmTopItems[i].pageAction == QM_ACTION) {
      if (qmTopItems[i].qmPage == page) {
        return qmTopItems[i].icon;
        }
    } else {
      const PageDef* sub = qmTopItems[i].subMenuItems;
      for (int j = 0; sub[j].icon != EDGETX_ICONS_COUNT; j += 1) {
        if (sub[j].qmPage == page) {
          return qmTopItems[i].icon;
        }
      }
    }
  }
  return EDGETX_ICONS_COUNT;
}

int QuickMenu::pageIndex(QMPage page)
{
  for (int i = FIRST_SEARCH_IDX; qmTopItems[i].icon != EDGETX_ICONS_COUNT; i += 1) {
    if (qmTopItems[i].pageAction == QM_ACTION) {
      if (qmTopItems[i].qmPage == page) {
        return 0;
        }
    } else {
      const PageDef* sub = qmTopItems[i].subMenuItems;
      for (int j = 0, k = 0; sub[j].icon != EDGETX_ICONS_COUNT; j += 1) {
        if (sub[j].qmPage == page) {
          if (sub[j].pageAction == PAGE_CREATE)
            return k;
          else
            return 0;
        } else if (sub[j].pageAction == PAGE_CREATE) {
          k += 1;
        }
      }
    }
  }
  return 0;
}

std::vector<std::string>& QuickMenu::menuPageNames(bool forFavorites)
{
  static std::vector<std::string> qmPages;

  qmPages.clear();
  qmPages.emplace_back(STR_NONE);
  qmPages.emplace_back(STR_OPEN_QUICK_MENU);

  for (int i = FIRST_SEARCH_IDX; qmTopItems[i].icon != EDGETX_ICONS_COUNT; i += 1) {
    if (qmTopItems[i].pageAction == QM_ACTION) {
      qmPages.emplace_back(STR_VAL(qmTopItems[i].title));
    } else {
      const PageDef* sub = qmTopItems[i].subMenuItems;
      for (int j = 0; sub[j].icon != EDGETX_ICONS_COUNT; j += 1) {
        std::string s(STR_VAL(qmTopItems[i].title));
        s += " - ";
        if (!forFavorites && sub[j].qmPage >= QM_UI_SCREEN1 && sub[j].qmPage <= QM_UI_SCREEN10)
          s += STR_CURRENT_SCREEN;
        else
          s += STR_VAL(sub[j].title);
        strReplaceAll(s, "\n", " ");
        qmPages.emplace_back(s);
      }
    }
  }

#if defined(LUA)
  getLuaToolNames(qmPages);
#endif

  return qmPages;
}

void QuickMenu::resetFavorites()
{
  if (instance)
    instance->updateFavorites();
}

void QuickMenu::updateFavorites()
{
  loadLuaTools();

  int f = 0;
  for (int i = 0; i < MAX_QM_FAVORITES; i += 1) {
    if (setupFavorite(i, f))
      f += 1;
  }
  favoritesMenuItems[f].icon = EDGETX_ICONS_COUNT;

  if (subMenus.size() >= 1)
    subMenus[0]->clearSubMenu();
}

bool QuickMenu::setupFavorite(int favIdx, int favBtn)
{
  auto page = g_eeGeneral.qmFavorites[favIdx].shortcut;
  PageDef& fav = favoritesMenuItems[favBtn];

  if (page == QM_NONE)
    return false;

  if (page == QM_APP) {
    std::string nm = g_eeGeneral.getFavoriteToolName(favIdx);
    int idx = getLuaToolId(nm);
    if (idx >= 0) {
      fav.icon = ICON_TOOLS_APPS;
      fav.qmTitle = nullptr;  // retreived on use (no translation strings)
      fav.title = nullptr;    // retrieved on use (no translation strings)
      fav.pageAction = PAGE_ACTION;
      fav.qmPage = (QMPage)(page + idx);
      fav.create = nullptr;
      fav.enabled = nullptr;
      fav.action = [=]() { runLuaTool(nm); };
      return true;
    }
    return false;
  }

  for (int i = FIRST_SEARCH_IDX; qmTopItems[i].icon != EDGETX_ICONS_COUNT; i += 1) {
    if (qmTopItems[i].pageAction == QM_ACTION) {
      if (qmTopItems[i].qmPage == page) {
          fav.icon = qmTopItems[i].icon;
          fav.qmTitle = qmTopItems[i].qmTitle;
          fav.title = qmTopItems[i].title;
          fav.pageAction = PAGE_ACTION;
          fav.qmPage = qmTopItems[i].qmPage;
          fav.create = nullptr;
          fav.enabled = nullptr;
          fav.action = qmTopItems[i].action;
        return true;
        }
    } else {
      const PageDef* sub = qmTopItems[i].subMenuItems;
      for (int j = 0; sub[j].icon != EDGETX_ICONS_COUNT; j += 1) {
        if (sub[j].qmPage == page) {
          fav.icon = sub[j].icon;
          fav.qmTitle = sub[j].qmTitle;
          fav.title = sub[j].title;
          fav.pageAction = sub[j].pageAction;
          fav.qmPage = sub[j].qmPage;
          fav.create = sub[j].create;
          fav.enabled = sub[j].enabled;
          fav.action = sub[j].action;
          return true;
        }
      }
    }
  }

  return false;
}

void QuickMenu::setCurrentPage(QMPage newPage, EdgeTxIcon newIcon)
{
  curPage = newPage;
  curIcon = newIcon;
}

void QuickMenu::focusMainMenu()
{
  inSubMenu = false;
  mainMenu->activate();
  for(auto sub : subMenus)
    sub->setDisabled(true);
}

void QuickMenu::onSelect(bool close)
{
  closeQM();
  Messaging::send(Messaging::QUICK_MENU_ITEM_SELECT, close);
}

void QuickMenu::closeQM()
{
  if (isVisible()) {
    popLayer();
    hide();
  }
}

void QuickMenu::onCancel()
{
  if (inSubMenu) {
    focusMainMenu();
    curPage = QM_NONE;
  } else {
    closeQM();
  }
}

void QuickMenu::setFocus(QMPage selection)
{
  for(auto sub : subMenus) {
    if (sub->isSubMenu(selection, curIcon)) {
      sub->setCurrent(selection);
      return;
    }
  }
}

void QuickMenu::enableSubMenu()
{
  inSubMenu = true;
}

#if defined(HARDWARE_KEYS)
void QuickMenu::doKeyShortcut(event_t event)
{
  QMPage pg = g_eeGeneral.getKeyShortcut(event);
  if (pg == QM_APP) {
    closeQM();
    runLuaTool(g_eeGeneral.getKeyToolName(event));
  } else if (pg == QM_OPEN_QUICK_MENU) {
    closeQM();
  } else {
    onSelect(true);
    QuickMenu::openPage(pg);
  }
}

void QuickMenu::onLongPressRTN() { closeQM(); }

void QuickMenu::afterPG()
{
  auto b = mainMenu->getFocusedButton();
  if (b) {
    for(auto sub : subMenus) {
      if (sub->isSubMenu(b)) {
        sub->activate();
        return;
      }
    }
    focusMainMenu();
    curPage = QM_NONE;
  }
}

void QuickMenu::onPressPGDN()
{
  mainMenu->nextEntry();
  afterPG();
}

void QuickMenu::onPressPGUP()
{
  mainMenu->prevEntry();
  afterPG();
}
#endif
