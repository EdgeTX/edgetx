/* Copyright (C) EdgeTX. License GPLv2. */

#include "gtests.h"

#if defined(COLORLCD)
#include "function_shortcuts.h"
#include "lib_file.h"
#include "mainwindow.h"
#include "page.h"
#include "pagegroup.h"
#include "storage/modelslist.h"
#include "quick_menu.h"
#include "radio_tools.h"
#include "standalone_lua.h"
#include "view_main.h"

class FunctionShortcutsTest : public EdgeTxTest
{
 protected:
  int sw;
  uint8_t previousLuaState;
  tmr10ms_t previousTime;
  std::string previousDirectory;

  void SetUp() override
  {
    previousTime = g_tmr10ms;
    previousDirectory = etxGetcwd();
    EdgeTxTest::SetUp();
    customFunctionsReset();
    clearFunctionToolNames(g_model.customFn);
    ViewMain::instance();
    MainWindow::instance()->run();
    sw = findHwSwitch();
    ASSERT_GE(sw, 0);
    g_tmr10ms += 100;
    extern uint8_t s_mixer_first_run_done;
    s_mixer_first_run_done = true;
    previousLuaState = luaState;
    luaState = INTERPRETER_RUNNING;
    auto& function = g_model.customFn[0];
    function.swtch = SWSRC_FIRST_SWITCH + sw * 3 + 2;
    function.func = FUNC_SHORTCUT;
    function.active = true;
    function.all.val = QM_TOOLS_CHAN_MON;
  }

  void TearDown() override
  {
    closeOverlay();
    luaState = previousLuaState;
    g_tmr10ms = previousTime;
    etxChdir(previousDirectory.c_str());
    clearFunctionToolNames(g_model.customFn);
  }

  void evaluate(bool active)
  {
    simuSetSwitch(sw, active ? 1 : -1);
    evalUIFunctionsForTest(g_model.customFn, modelFunctionsContext);
  }

  bool onMain() { return Window::topWindow() == ViewMain::instance(); }

  void closeOverlay()
  {
    if (!onMain()) Window::topWindow()->closeWindow();
    MainWindow::instance()->run();
  }
};

TEST_F(FunctionShortcutsTest, RequiresFreshEdgeAndDoesNotRepeat)
{
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
  closeOverlay();
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
}

TEST_F(FunctionShortcutsTest, BlockedEdgeIsNotDeferred)
{
  evaluate(false);
  auto dialog = new Page(ICON_MODEL);
  evaluate(true);
  EXPECT_EQ(dialog, Window::topWindow());
  closeOverlay();
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
}

TEST_F(FunctionShortcutsTest, StateOnlyUIEvaluationDiscardsShortcutEdge)
{
  evaluate(false);
  simuSetSwitch(sw, 1);
  evalUIFunctionsForTest(g_model.customFn, modelFunctionsContext, false);
  EXPECT_TRUE(onMain());
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
}

TEST_F(FunctionShortcutsTest, ModelResetRequiresAnotherInactiveState)
{
  evaluate(false);
  customFunctionsReset();
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
}

TEST_F(FunctionShortcutsTest, BlockingDialogWithoutFunctionEvaluationDoesNotDefer)
{
  evaluate(false);
  auto dialog = new Page(ICON_MODEL);
  MainWindow::instance()->run();
  simuSetSwitch(sw, 1);
  dialog->closeWindow();
  MainWindow::instance()->run();
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
}

TEST_F(FunctionShortcutsTest, FullscreenWidgetEdgeIsConsumed)
{
  evaluate(false);
  ViewMain::instance()->show(false);
  evaluate(true);
  EXPECT_TRUE(onMain());
  ViewMain::instance()->show(true);
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
}

TEST_F(FunctionShortcutsTest, DisabledFunctionDoesNotArm)
{
  g_model.customFn[0].active = false;
  evaluate(false);
  g_model.customFn[0].active = true;
  evaluate(true);
  EXPECT_TRUE(onMain());
}

TEST_F(FunctionShortcutsTest, MixerDoesNotDispatchGlobalOrModelShortcuts)
{
  evaluate(false);
  simuSetSwitch(sw, 1);
  evalFunctions(g_model.customFn, modelFunctionsContext);
  EXPECT_TRUE(onMain());
  evalUIFunctionsForTest(g_model.customFn, modelFunctionsContext);
  EXPECT_FALSE(onMain());
  closeOverlay();
  g_eeGeneral.customFn[0] = g_model.customFn[0];
  simuSetSwitch(sw, -1);
  evalUIFunctionsForTest(g_eeGeneral.customFn, globalFunctionsContext);
  simuSetSwitch(sw, 1);
  evalFunctions(g_eeGeneral.customFn, globalFunctionsContext);
  EXPECT_TRUE(onMain());
  evalUIFunctionsForTest(g_eeGeneral.customFn, globalFunctionsContext);
  EXPECT_FALSE(onMain());
}

#if defined(KEYS_LOCK_KEY1) && defined(KEYS_LOCK_KEY2)
TEST_F(FunctionShortcutsTest, LockedEdgeIsConsumed)
{
  g_eeGeneral.keyLockEnabled = true;
  evaluate(false);
  setKeyLockedState(true);
  evaluate(true);
  EXPECT_TRUE(onMain());
  setKeyLockedState(false);
  evaluate(true);
  EXPECT_TRUE(onMain());
  evaluate(false);
  evaluate(true);
  EXPECT_FALSE(onMain());
}
#endif

TEST_F(FunctionShortcutsTest, NavigatesAcrossPagesAndConsumesEditedEdges)
{
  modelCellManager.setCurrentModel(modelCellManager.addModel("Shortcut", false));
  storageDirtyMsk = 0;
  auto trigger = [&](QMPage page) {
    g_model.customFn[0].all.val = page;
    evaluate(false);
    evaluate(true);
  };
  trigger(QM_RADIO_SETUP);
  auto radio = Window::pageGroup();
  ASSERT_NE(nullptr, radio);
  trigger(QM_RADIO_VERSION);
  ASSERT_EQ(radio, Window::pageGroup());
  EXPECT_EQ(QM_RADIO_VERSION, radio->getCurrentTab()->pageId());
  lv_group_set_editing(lv_group_get_default(), true);
  trigger(QM_MODEL_SETUP);
  lv_group_set_editing(lv_group_get_default(), false);
  evaluate(true);
  ASSERT_EQ(radio, Window::pageGroup());
  trigger(QM_MODEL_SETUP);
  ASSERT_NE(nullptr, Window::pageGroup());
  EXPECT_EQ(QM_MODEL_SETUP, Window::pageGroup()->getCurrentTab()->pageId());
  trigger(QM_OPEN_QUICK_MENU);
  ASSERT_NE(nullptr, QuickMenu::activeMenu());
  trigger(QM_TOOLS_CHAN_MON);
  EXPECT_TRUE(Window::topWindow()->hasWindowFlag(IS_CHANNEL_MONITOR));
  trigger(QM_TOOLS_APPS);
  ASSERT_NE(nullptr, Window::pageGroup());
  EXPECT_EQ(QM_TOOLS_APPS, Window::pageGroup()->getCurrentTab()->pageId());
  trigger(QM_TOOLS_CHAN_MON);
  EXPECT_TRUE(Window::topWindow()->hasWindowFlag(IS_CHANNEL_MONITOR));
  closeOverlay();
  EXPECT_TRUE(onMain());
  modelCellManager.clear();
}

TEST_F(FunctionShortcutsTest, RejectsConfigurationActionsAndUnknownPages)
{
  EXPECT_FALSE(QuickMenu::isShortcutAvailable(QM_TOOLS_RESET));
  EXPECT_FALSE(QuickMenu::isShortcutAvailable(QM_UI_ADD_PG));
  EXPECT_FALSE(QuickMenu::isShortcutAvailable(-1));
  EXPECT_FALSE(QuickMenu::isShortcutAvailable(30000));
  EXPECT_TRUE(QuickMenu::isShortcutAvailable(QM_TOOLS_CHAN_MON));
}

#if defined(LUA)
#if defined(FUNCTION_SWITCHES)
TEST_F(FunctionShortcutsTest, CustomSwitchToolDirections)
{
  int switches[3], count = 0;
  switchInit();
  for (int i = 0; i < switchGetMaxSwitches() && count < 3; ++i) {
    if (!switchIsCustomSwitch(i)) continue;
    switches[count++] = i;
    g_model.cfsSetType(i, SWITCH_TOGGLE);
    g_model.cfsSetGroup(i, 0);
    simuSetSwitch(i, -1);
  }
  if (count < 3) GTEST_SKIP();
  setFSStartupPosition();
  evalFunctionSwitches();
  loadLuaTools();
  auto fixture = getLuaTool(getLuaToolId("Shortcut Test"));
  ASSERT_NE(nullptr, fixture);
  auto path = fixture->path;
  extern std::vector<ToolEntry> luaTools;
  auto saved = std::move(luaTools);
  static int launched;
  luaTools = {{"Alpha", path, [](const std::string&) { launched = 0; }},
              {"Beta", path, [](const std::string&) { launched = 1; }},
              {"Gamma", path, [](const std::string&) { launched = 2; }}};
  auto pages = QuickMenu::menuPageNames(true);
  for (int i = 0; i < 3; ++i) {
    auto& fn = g_model.customFn[i];
    fn = g_model.customFn[0];
    fn.swtch = SWSRC_FIRST_SWITCH + switches[i] * 3 + 2;
    fn.all.val = QM_APP;
    auto& label = luaTools[2 - i].label;
    EXPECT_NE(std::string::npos, pages.at(QM_APP + 2 - i).find(label));
    setFunctionToolName(&fn, label);
  }
  auto poll = [] {
    evalFunctionSwitches();
    evalUIFunctionsForTest(g_model.customFn, modelFunctionsContext);
  };
  poll();
  for (int i : {0, 1, 2, 2, 0, 1}) {
    launched = -1;
    simuSetSwitch(switches[i], 1);
    poll();
    EXPECT_EQ(2 - i, launched);
    launched = -1;
    poll();
    simuSetSwitch(switches[i], -1);
    poll();
    EXPECT_EQ(-1, launched);
  }
  // Grouped 2POS switches activate the previous member's up condition.
  for (int i = 0; i < 3; ++i) {
    g_model.cfsSetType(switches[i], SWITCH_2POS);
    g_model.cfsSetGroup(switches[i], 1);
    g_model.customFn[i].swtch = SWSRC_FIRST_SWITCH + switches[i] * 3;
  }
  resetFunctionShortcutTriggers();
  g_model.cfsSetGroupAlwaysOn(1, true);
  g_model.cfsSetState(switches[0], true);
  poll();
  launched = -1;
  simuSetSwitch(switches[1], 1);
  poll();
  EXPECT_EQ(2, launched);
  simuSetSwitch(switches[1], -1);
  poll();
  luaTools = std::move(saved);
}
#endif

TEST_F(FunctionShortcutsTest, MissingToolDoesNotRetryWhileHeld)
{
  g_model.customFn[0].all.val = QM_APP;
  setFunctionToolName(&g_model.customFn[0], "Missing tool for shortcut test");
  evaluate(false);
  evaluate(true);
  EXPECT_EQ(nullptr, StandaloneLuaWindow::instance());
  EXPECT_TRUE(onMain());
  closeOverlay();
  evaluate(true);
  EXPECT_TRUE(onMain());
}

TEST_F(FunctionShortcutsTest, SwitchesNativeToolsOnlyOnFreshValidRequests)
{
  unloadLuaTools();
  auto& function = g_model.customFn[0];
  function.all.val = QM_APP;
  setFunctionToolName(&function, "Shortcut Test");
  evaluate(false);
  evaluate(true);
  auto tool = StandaloneLuaWindow::instance();
  ASSERT_NE(nullptr, tool);
  EXPECT_EQ(INTERPRETER_PAUSED, luaState);
  evaluate(false);
  evaluate(true);
  EXPECT_EQ(tool, StandaloneLuaWindow::instance());
  function.all.val = QM_TOOLS_CHAN_MON;
  evaluate(false);
  evaluate(true);
  EXPECT_EQ(tool, StandaloneLuaWindow::instance());
  function.all.val = QM_APP;
  setFunctionToolName(&function, "Second Shortcut");
  evaluate(false);
  evaluate(true);
  auto next = StandaloneLuaWindow::instance();
  ASSERT_NE(nullptr, next);
  EXPECT_TRUE(next->running("/SCRIPTS/TOOLS/shortcut_second.lua"));
  EXPECT_EQ(INTERPRETER_PAUSED, luaState);
  closeOverlay();
  EXPECT_EQ(INTERPRETER_RUNNING, luaState);
  evaluate(true);
  EXPECT_EQ(nullptr, StandaloneLuaWindow::instance());
}
#endif

TEST_F(FunctionShortcutsTest, NamesFollowCopiesAndScopeClearing)
{
  auto source = &g_model.customFn[0];
  auto destination = &g_eeGeneral.customFn[1];
  setFunctionToolName(source, "ExpressLRS");
  copyFunctionToolName(destination, source);
  copyFunctionToolName(source, source);
  clearFunctionToolNames(g_model.customFn);
  EXPECT_TRUE(getFunctionToolName(source).empty());
  EXPECT_EQ("ExpressLRS", getFunctionToolName(destination));
  clearFunctionToolNames(g_eeGeneral.customFn);
  EXPECT_TRUE(getFunctionToolName(destination).empty());
}
#endif
