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

#include "model_gvars.h"
#include "names.h"

#include "choice.h"
#include "dialog.h"
#include "edgetx.h"
#include "etx_lv_theme.h"
#include "getset_helpers.h"
#include "list_line_button.h"
#include "menu.h"
#include "numberedit.h"
#include "page.h"
#include "textedit.h"
#include "toggleswitch.h"

#define SET_DIRTY() storageDirty(EE_MODEL)

#define ETX_STATE_VALUE_SMALL_FONT LV_STATE_USER_1

void getFMExtName(char* dest, int8_t idx)
{
  getFlightModeString(dest, idx);

  const char* fmName = nameGet(NAME_FLIGHT_MODE, idx - 1);
  int userNameLen = strnlen(fmName, LEN_FLIGHT_MODE_NAME);

  if (userNameLen > 0) {
    char* s = strAppend(dest + strlen(dest), ":", 1);
    strAppend(s, fmName, LEN_FLIGHT_MODE_NAME);
  }
}

// Flight modes shown with GVar values: the allocated ones
static int gvarFlightModes()
{
  if (!modelFMEnabled()) return 1;
  int n = flightModesAllocated();
  return n > 0 ? n : 1;
}

static void editGVarValue(uint8_t gvar, uint8_t flightMode, gvar_t value)
{
  gvar_t* v = gvarValueAllocAt(gvar, flightMode);
  if (v) *v = value;
  else new MessageDialog(STR_WARNING, STR_MODEL_MEMORY_FULL);
}

class GVarButton : public ListLineButton
{
 public:
  GVarButton(Window* parent, uint8_t gvar) :
      ListLineButton(parent, gvar)
  {
    padAll(PAD_ZERO);
    setHeight(BTN_H);
    if (!modelFMEnabled()) padLeft(PAD_LARGE);

    delayLoad();
  }

  static LAYOUT_VAL_SCALED(GVAR_NAME_SIZE, 44)
  static constexpr coord_t GVAR_VAL_H = EdgeTxStyles::STD_FONT_HEIGHT + 2;
  static constexpr coord_t GVAR_VAL_SPACE = LCD_W - GVAR_NAME_SIZE - PAD_SMALL * 2 - PAD_BORDER * 2 - PAD_TINY * 2;
  #define GVAR_VAL_MIN_W LAYOUT_SCALE(46)
#if GVAR_VAL_SPACE / GVAR_VAL_MIN_W <= MAX_FLIGHT_MODES
  static constexpr coord_t GVAR_COLS = GVAR_VAL_SPACE / GVAR_VAL_MIN_W;
#else
  static constexpr coord_t GVAR_COLS = MAX_FLIGHT_MODES;
#endif
  static constexpr coord_t GVAR_VAL_W = GVAR_VAL_SPACE / GVAR_COLS;
  static LAYOUT_SIZE_SCALED(BTN_H, 32, 50)
  static LAYOUT_SIZE_SCALED(GVAR_NM_Y, 3, 13)
  static LAYOUT_SIZE_SCALED(GVAR_YO, 3, 2)

  static const lv_obj_class_t gv_label_class;
  static const lv_obj_class_t gv_value_class;

 protected:
  uint8_t currentFlightMode = 0;  // used for checking updates
  lv_obj_t* valueTexts[MAX_FLIGHT_MODES];
  gvar_t values[MAX_FLIGHT_MODES];

  int numFlightModes() { return gvarFlightModes(); }

  void checkEvents() override
  {
    ListLineButton::checkEvents();
    if (loaded) {
      if (modelFMEnabled()) {
        uint8_t newFM = getFlightMode();
        if (currentFlightMode != newFM && newFM < numFlightModes() &&
            currentFlightMode < numFlightModes()) {
          lv_obj_add_state(valueTexts[newFM], LV_STATE_CHECKED);
          lv_obj_clear_state(valueTexts[currentFlightMode], LV_STATE_CHECKED);

          currentFlightMode = newFM;
        }
      }

      for (int flightMode = 0; flightMode < numFlightModes(); flightMode++) {
        if (values[flightMode] != GVAR_VALUE(index, flightMode)) {
          updateValueText(flightMode);
        }
      }
    }
  }

  void delayedInit() override
  {
    lv_obj_enable_style_refresh(false);

    currentFlightMode = getFlightMode();

    auto nm = etx_label_create(lvobj);
    lv_label_set_text(nm, getGVarString(index));
    lv_obj_set_pos(nm, PAD_TINY, GVAR_NM_Y);
    lv_obj_set_size(nm, GVAR_NAME_SIZE, EdgeTxStyles::STD_FONT_HEIGHT);

    if (modelFMEnabled()) {
      for (int flightMode = 0; flightMode < numFlightModes(); flightMode++) {
        valueTexts[flightMode] = etx_create(&gv_value_class, lvobj);
        lv_obj_set_pos(valueTexts[flightMode], (flightMode % GVAR_COLS) * GVAR_VAL_W + GVAR_NAME_SIZE + PAD_TINY * 2,
                       (flightMode / GVAR_COLS) * GVAR_VAL_H + GVAR_YO);

        if (flightMode == currentFlightMode) {
          lv_obj_add_state(valueTexts[flightMode], LV_STATE_CHECKED);
        }

        updateValueText(flightMode);
      }
    } else {
      valueTexts[0] = etx_label_create(lvobj);
      lv_obj_set_pos(valueTexts[0], GVAR_NAME_SIZE + PAD_MEDIUM, (BTN_H - EdgeTxStyles::STD_FONT_HEIGHT - PAD_SMALL) / 2);

      updateValueText(0);
    }

    lv_obj_update_layout(lvobj);

    lv_obj_enable_style_refresh(true);
    lv_obj_refresh_style(lvobj, LV_PART_ANY, LV_STYLE_PROP_ANY);
  }

  void updateValueText(uint8_t flightMode)
  {
    lv_obj_t* field = valueTexts[flightMode];
    gvar_t value = GVAR_VALUE(index, flightMode);
    values[flightMode] = value;

    if (value > GVAR_MAX) {
      uint8_t fm = value - GVAR_MAX - 1;
      if (fm >= flightMode) fm += 1;
      char label[16] = {};
      getFlightModeString(label, fm + 1);

      lv_label_set_text(field, label);
    } else {
      uint8_t unit = gvarDataAddress(index)->unit;
      const char* suffix = (unit == 1) ? "%" : "";
      uint8_t prec = gvarDataAddress(index)->prec;
      if (prec)
        lv_label_set_text_fmt(field, "%d.%01u%s", value / 10,
                              (value < 0) ? (-value) % 10 : value % 10, suffix);
      else
        lv_label_set_text_fmt(field, "%d%s", value, suffix);
      if (unit) {
        if (value <= -1000 || value >= 1000 || (prec && (value <= -100))) {
          lv_obj_add_state(field, ETX_STATE_VALUE_SMALL_FONT);
        } else {
          lv_obj_clear_state(field, ETX_STATE_VALUE_SMALL_FONT);
        }
      }
    }
  }

  bool isActive() const override { return false; }
  void refresh() override {}
};

static void gv_label_constructor(const lv_obj_class_t* class_p, lv_obj_t* obj)
{
  etx_obj_add_style(obj, styles->text_align_center, LV_PART_MAIN);
  etx_font(obj, FONT_XS_INDEX);
  etx_solid_bg(obj, COLOR_THEME_ACTIVE_INDEX, LV_STATE_CHECKED);
}

const lv_obj_class_t GVarButton::gv_label_class = {
    .base_class = &lv_label_class,
    .constructor_cb = gv_label_constructor,
    .destructor_cb = nullptr,
    .user_data = nullptr,
    .event_cb = nullptr,
    .width_def = GVarButton::GVAR_VAL_W,
    .height_def = EdgeTxStyles::STD_FONT_HEIGHT - PAD_MEDIUM,
    .editable = LV_OBJ_CLASS_EDITABLE_INHERIT,
    .group_def = LV_OBJ_CLASS_GROUP_DEF_INHERIT,
    .instance_size = sizeof(lv_label_t),
};

static void gv_value_constructor(const lv_obj_class_t* class_p, lv_obj_t* obj)
{
  etx_obj_add_style(obj, styles->text_align_center, LV_PART_MAIN);
  etx_font(obj, FONT_XS_INDEX, LV_PART_MAIN | ETX_STATE_VALUE_SMALL_FONT);
  etx_solid_bg(obj, COLOR_THEME_ACTIVE_INDEX, LV_STATE_CHECKED);
}

const lv_obj_class_t GVarButton::gv_value_class = {
    .base_class = &lv_label_class,
    .constructor_cb = gv_value_constructor,
    .destructor_cb = nullptr,
    .user_data = nullptr,
    .event_cb = nullptr,
    .width_def = GVarButton::GVAR_VAL_W,
    .height_def = EdgeTxStyles::STD_FONT_HEIGHT,
    .editable = LV_OBJ_CLASS_EDITABLE_INHERIT,
    .group_def = LV_OBJ_CLASS_GROUP_DEF_INHERIT,
    .instance_size = sizeof(lv_label_t),
};

class GVarHeader : public Window
{
 public:
  GVarHeader(Window* parent) :
      Window(parent, {0, 0, LCD_W, HDR_H})
  {
    padAll(PAD_ZERO);
    etx_solid_bg(lvobj, COLOR_THEME_SECONDARY3_INDEX);

    delayLoad();
  }

  static LAYOUT_SIZE(HDR_H, EdgeTxStyles::STD_FONT_HEIGHT + PAD_TINY, EdgeTxStyles::STD_FONT_HEIGHT * 2)

 protected:
  uint8_t currentFlightMode = 0;  // used for checking updates
  lv_obj_t* labelTexts[MAX_FLIGHT_MODES];

  int numFlightModes() { return gvarFlightModes(); }

  void checkEvents() override
  {
    Window::checkEvents();
    if (loaded) {
      uint8_t newFM = getFlightMode();
      if (currentFlightMode != newFM && newFM < numFlightModes() &&
          currentFlightMode < numFlightModes()) {
        lv_obj_add_state(labelTexts[newFM], LV_STATE_CHECKED);
        lv_obj_clear_state(labelTexts[currentFlightMode], LV_STATE_CHECKED);

        currentFlightMode = newFM;
      }
    }
  }

  void delayedInit() override
  {
    currentFlightMode = getFlightMode();

    char label[16] = {};

    for (int flightMode = 0; flightMode < numFlightModes(); flightMode++) {
      getFlightModeString(label, flightMode + 1);

      labelTexts[flightMode] = etx_create(&GVarButton::gv_value_class, lvobj);
      lv_label_set_text(labelTexts[flightMode], label);
      lv_obj_set_pos(labelTexts[flightMode], (flightMode % GVarButton::GVAR_COLS) * GVarButton::GVAR_VAL_W + GVarButton::GVAR_NAME_SIZE + PAD_SMALL + PAD_BORDER + PAD_TINY * 2,
                      (flightMode / GVarButton::GVAR_COLS) * EdgeTxStyles::STD_FONT_HEIGHT + 1);

      if (flightMode == currentFlightMode) {
        lv_obj_add_state(labelTexts[flightMode], LV_STATE_CHECKED);
      }
    }

    lv_obj_update_layout(lvobj);
  }
};

class GVarEditWindow : public Page
{
 public:
  explicit GVarEditWindow(uint8_t gvarIndex) :
      Page(ICON_MODEL_GVARS), index(gvarIndex)
  {
    buildHeader(header);
    buildBody(body);
  }

 protected:
  uint8_t index;
  gvar_t lastGVar = 0;
  bool refreshTitle = true;
  uint8_t lastFlightMode = 255;  // Force initial setting of header title
  NumberEdit* min = nullptr;
  NumberEdit* max = nullptr;
  NumberEdit* values[MAX_FLIGHT_MODES] = {};
  StaticText* gVarInHeader = nullptr;

  int numFlightModes() { return gvarFlightModes(); }

  void buildHeader(Window* window)
  {
    header->setTitle(STR_MENU_GLOBAL_VARS);
    gVarInHeader = header->setTitle2("");
  }

  void checkEvents()
  {
    Page::checkEvents();

    auto curFM = getFlightMode();

    if (gVarInHeader && ((lastFlightMode != curFM) ||
                         (lastGVar != GVAR_VALUE(index, curFM)) || refreshTitle)) {
      char label[32];
      refreshTitle = false;
      lastFlightMode = curFM;
      lastGVar = GVAR_VALUE(index, curFM);
      sprintf(label, "%s=", getSourceString(SourceRef_(SOURCE_TYPE_GVAR, (uint16_t)index)));
      if (lastGVar > GVAR_MAX) {
        uint8_t fm = lastGVar - GVAR_MAX - 1;
        if (fm >= curFM) fm++;
        getFMExtName(label + strlen(label), fm + 1);
      } else {
        strcat(label, getGVarValue(index, lastGVar, 0).c_str());
      }
      gVarInHeader->setText(label);
    }
  }

  void setProperties(int onlyForFlightMode = -1)
  {
    const GVarData* gvar = gvarDataAddress(index);
    int32_t minValue = GVAR_MIN + gvar->min;
    int32_t maxValue = GVAR_MAX - gvar->max;
    const char* suffix = gvar->unit ? "%" : "";

    if (min && max) {
      min->setMax(maxValue);
      max->setMin(minValue);

      min->setSuffix(suffix);
      max->setSuffix(suffix);

      if (gvar->prec) {
        min->setTextFlag(PREC1);
        max->setTextFlag(PREC1);
      } else {
        min->clearTextFlag(PREC1);
        max->clearTextFlag(PREC1);
      }

      min->update();
      max->update();
    }
    for (int fm = 0; fm < numFlightModes(); fm++) {
      if (values[fm] == nullptr)  // KLK: the order of calls has changed and
                                  // this might not be initialized yet.
        continue;

      if (onlyForFlightMode >= 0 && fm != onlyForFlightMode) continue;

      // custom value
      if (GVAR_VALUE(index, fm) <= GVAR_MAX || fm == 0) {
        values[fm]->setMin(GVAR_MIN + gvar->min);
        values[fm]->setMax(GVAR_MAX - gvar->max);
        // Update value if outside min/max range
        values[fm]->setValue(values[fm]->getValue());

        if (gvar->prec)
          values[fm]->setTextFlag(PREC1);
        else
          values[fm]->clearTextFlag(PREC1);

        values[fm]->setDisplayHandler(nullptr);
      } else {
        values[fm]->setMin(GVAR_MAX + 1);
        values[fm]->setMax(GVAR_MAX + MAX_FLIGHT_MODES - 1);
        values[fm]->setDisplayHandler([=](int32_t value) {
          uint8_t targetFlightMode = value - GVAR_MAX - 1;
          if (targetFlightMode >= fm) targetFlightMode++;
          char label[16];
          getFlightModeString(label, targetFlightMode + 1);
          return std::string(label);
        });
      }

      values[fm]->setSuffix(suffix);
    }
  }

  void buildBody(Window* window)
  {
    static const lv_coord_t col_dsc[] = {LV_GRID_FR(1), LV_GRID_FR(1),
                                         LV_GRID_FR(2), LV_GRID_TEMPLATE_LAST};

    window->setFlexLayout();
    FlexGridLayout grid(col_dsc, PAD_TINY);

    auto line = window->newLine(grid);

    // allocated by the caller before opening the editor
    GVarData* gvar = gvarAllocAt(index);

    new StaticText(line, rect_t{}, STR_NAME);
    grid.nextCell();
    new NameEdit(line, rect_t{}, NAME_GVAR, index, LEN_GVAR_NAME, [=]() { refreshTitle = true; });

    line = window->newLine(grid);

    static const char* const strUnits[] = { "-", "%" };
    new StaticText(line, rect_t{}, STR_UNIT);
    grid.nextCell();
    new Choice(line, rect_t{}, strUnits, 0, 1, GET_DEFAULT(gvar->unit),
               [=](int16_t newValue) {
                 refreshTitle = (gvar->unit != newValue);
                 gvar->unit = newValue;
                 SET_DIRTY();
                 setProperties();
               });

    line = window->newLine(grid);

    new StaticText(line, rect_t{}, STR_PRECISION);
    grid.nextCell();
    new Choice(line, rect_t{}, STR_VPREC, 0, 1, GET_DEFAULT(gvar->prec),
               [=](int16_t newValue) {
                 refreshTitle = (gvar->prec != newValue);
                 gvar->prec = newValue;
                 SET_DIRTY();
                 setProperties();
               });

    line = window->newLine(grid);

    new StaticText(line, rect_t{}, STR_MIN);
    grid.nextCell();
    min = new NumberEdit(
        line, rect_t{}, GVAR_MIN, GVAR_MAX - gvar->max,
        [=] { return gvar->min + GVAR_MIN; },
        [=](int32_t newValue) {
          gvar->min = newValue - GVAR_MIN;
          SET_DIRTY();
          setProperties();
        });
    min->setAccelFactor(16);

    line = window->newLine(grid);

    new StaticText(line, rect_t{}, STR_MAX);
    grid.nextCell();
    max = new NumberEdit(
        line, rect_t{}, GVAR_MIN + gvar->min, GVAR_MAX,
        [=] { return GVAR_MAX - gvar->max; },
        [=](int32_t newValue) {
          gvar->max = GVAR_MAX - newValue;
          SET_DIRTY();
          setProperties();
        });
    max->setAccelFactor(16);

    line = window->newLine(grid);
    new StaticText(line, rect_t{}, STR_POPUP);
    grid.nextCell();
    new ToggleSwitch(line, rect_t{}, GET_SET_DEFAULT(gvar->popup));

    line = window->newLine(grid);
    char flightModeName[16];

    for (int flightMode = 0; flightMode < numFlightModes(); flightMode++) {
      if (modelFMEnabled()) {
        getFMExtName(flightModeName, flightMode + 1);
        new StaticText(line, rect_t{}, flightModeName);
      } else {
        new StaticText(line, rect_t{}, STR_VALUE);
      }

      if (flightMode > 0) {
        auto cb = new ToggleSwitch(
            line, rect_t{}, [=] { return GVAR_VALUE(index, flightMode) <= GVAR_MAX; },
            [=](uint8_t checked) {
              editGVarValue(index, flightMode, checked ? 0 : GVAR_MAX + 1);
              SET_DIRTY();
              setProperties(flightMode);
            });
        lv_obj_set_style_grid_cell_x_align(cb->getLvObj(), LV_GRID_ALIGN_END, 0);
      } else {
        grid.nextCell();
      }

      values[flightMode] = new NumberEdit(
          line, rect_t{}, GVAR_MIN + gvar->min, GVAR_MAX + MAX_FLIGHT_MODES - 1,
          [=]() -> int32_t { return GVAR_VALUE(index, flightMode); },
          [=](int32_t v) { editGVarValue(index, flightMode, v); SET_DIRTY(); });
      values[flightMode]->setAccelFactor(16);
      line = window->newLine(grid);
    }

    setProperties();
    lv_obj_set_height(window->getLvObj(),
                      LCD_H - lv_obj_get_height(header->getLvObj()));
    lv_obj_set_height(lvobj, LCD_H);
  }
};

ModelGVarsPage::ModelGVarsPage(const PageDef& pageDef) :
    PageGroupItem(pageDef)
{
}

void ModelGVarsPage::cleanup()
{
  if (hdr)
    hdr->closeWindow();
  hdr = nullptr;
}

void ModelGVarsPage::rebuild(Window* window)
{
  auto scroll_y = lv_obj_get_scroll_y(window->getLvObj());
  window->clear();
  cleanup();
  build(window);
  lv_obj_scroll_to_y(window->getLvObj(), scroll_y, LV_ANIM_OFF);
}

void ModelGVarsPage::build(Window* window)
{
  coord_t yo = 0;
  if (modelFMEnabled()) {
    window->padTop(PAD_OUTLINE);
    hdr = new GVarHeader(window->getParent());
    lv_obj_set_pos(hdr->getLvObj(), 0, PageGroup::PAGE_GROUP_BODY_Y);
    yo = GVarHeader::HDR_H;
  }

  for (uint8_t index = 0; index < getGVarCount(); index++) {
    auto button = new GVarButton(window, index);
    lv_obj_set_pos(button->getLvObj(), 0, yo + index * (GVarButton::BTN_H + PAD_OUTLINE));
    button->setPressHandler([=]() {
      Menu* menu = new Menu();
      menu->addLine(STR_EDIT, [=]() {
        if (!gvarAllocAt(index)) {
          new MessageDialog(STR_WARNING, STR_MODEL_MEMORY_FULL);
          return;
        }
        Window* editWindow = new GVarEditWindow(index);
        editWindow->onClosing([=]() {
          // a GVar left at its defaults is freed
          flightModesGVarsTrimTrailing();
          rebuild(window);
        });
      });
      menu->addLine(STR_CLEAR, [=]() {
        for (int i = 0; i < gvarFlightModes(); i++)
          editGVarValue(index, i, 0);
        SET_DIRTY();
      });
      menu->addLine(STR_SF_RESET, [=]() {
        for (int i = 0; i < flightModesAllocated(); i++)
          editGVarValue(index, i, i == 0 ? 0 : GVAR_MAX + 1);
        flightModesGVarsTrimTrailing();
        SET_DIRTY();
      });
      return 0;
    });
  }
}
