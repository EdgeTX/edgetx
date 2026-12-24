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

#include "model_outputs.h"
#include "names.h"

#include "dialog.h"
#include "channel_bar.h"
#include "edgetx.h"
#include "etx_lv_theme.h"
#include "getset_helpers.h"
#include "list_line_button.h"
#include "menu.h"
#include "messaging.h"
#include "output_edit.h"
#include "toggleswitch.h"

#define SET_DIRTY() storageDirty(EE_MODEL)

#define ETX_STATE_MINMAX_BOLD LV_STATE_USER_1
#define ETX_STATE_NAME_FONT_SMALL LV_STATE_USER_1

class OutputLineButton : public ListLineButton
{
  lv_obj_t* source = nullptr;
  lv_obj_t* revert = nullptr;
  lv_obj_t* min = nullptr;
  lv_obj_t* max = nullptr;
  lv_obj_t* offset = nullptr;
  lv_obj_t* center = nullptr;
  StaticIcon* curve = nullptr;

  void delayedInit() override
  {
    lv_obj_enable_style_refresh(false);

    source = etx_label_create(lvobj);
    lv_obj_set_pos(source, SRC_X, SRC_Y);
    lv_obj_set_size(source, SRC_W, SRC_H);

#if !NARROW_LAYOUT
    etx_font(source, FONT_XS_INDEX, ETX_STATE_NAME_FONT_SMALL);
    lv_obj_set_style_pad_top(source, -PAD_TINY, ETX_STATE_NAME_FONT_SMALL);
    lv_obj_set_style_text_line_space(source, -PAD_THREE, ETX_STATE_NAME_FONT_SMALL);
#endif

    min = etx_label_create(lvobj);
    etx_obj_add_style(min, styles->text_align_right, LV_PART_MAIN);
    etx_font(min, FONT_BOLD_INDEX, ETX_STATE_MINMAX_BOLD);
    lv_obj_set_pos(min, MIN_X, MIN_Y);
    lv_obj_set_size(min, MIN_W, EdgeTxStyles::STD_FONT_HEIGHT);

    max = etx_label_create(lvobj);
    etx_obj_add_style(max, styles->text_align_right, LV_PART_MAIN);
    etx_font(max, FONT_BOLD_INDEX, ETX_STATE_MINMAX_BOLD);
    lv_obj_set_pos(max, MAX_X, MAX_Y);
    lv_obj_set_size(max, MAX_W, EdgeTxStyles::STD_FONT_HEIGHT);

    offset = etx_label_create(lvobj);
    etx_obj_add_style(offset, styles->text_align_right, LV_PART_MAIN);
    lv_obj_set_pos(offset, OFF_X, OFF_Y);
    lv_obj_set_size(offset, OFF_W, EdgeTxStyles::STD_FONT_HEIGHT);

    center = etx_label_create(lvobj);
    etx_obj_add_style(center, styles->text_align_right, LV_PART_MAIN);
    lv_obj_set_pos(center, CTR_X, CTR_Y);
    lv_obj_set_size(center, CTR_W, EdgeTxStyles::STD_FONT_HEIGHT);

    revert = lv_img_create(lvobj);
    lv_img_set_src(revert, LV_SYMBOL_SHUFFLE);
    lv_obj_set_pos(revert, REV_X, REV_Y);

    curve =
        new StaticIcon(this, CRV_X, CRV_Y, ICON_TEXTLINE_CURVE, COLOR_THEME_SECONDARY1_INDEX);

    new OutputChannelBar(this, rect_t{BAR_X, PAD_MEDIUM, CH_BAR_WIDTH, CH_BAR_HEIGHT},
                               index, false, false);

    checkEvents();

    lv_obj_update_layout(lvobj);

    lv_obj_enable_style_refresh(true);
    lv_obj_refresh_style(lvobj, LV_PART_ANY, LV_STYLE_PROP_ANY);

    refresh();
  }

 public:
  OutputLineButton(Window* parent, uint8_t channel) :
      ListLineButton(parent, channel)
  {
    setHeight(CH_LINE_H);
    padAll(PAD_ZERO);

    refreshMsg.subscribe(Messaging::REFRESH, [=](uint32_t param) { refresh(); });

    delayLoad();
  }

  void refresh() override
  {
    if (!loaded) return;

    const LimitData* output = limitAddress(index);
    if (nameIsSet(NAME_OUTPUT, index)) {
#if !NARROW_LAYOUT
      lv_obj_add_state(source, ETX_STATE_NAME_FONT_SMALL);
#endif
      char chanStr[LEN_CHANNEL_NAME + 16];
      // the output's own name: the channel it takes may have another one
      char* s = strAppend(chanStr, nameGet(NAME_OUTPUT, index), LEN_CHANNEL_NAME);
      s = strAppend(s, "\n");
      s = strAppend(s, STR_CH);
      strAppendUnsigned(s, index + 1);
      lv_label_set_text(source, chanStr);
    } else {
#if !NARROW_LAYOUT
      lv_obj_clear_state(source, ETX_STATE_NAME_FONT_SMALL);
#endif
      char chanStr[8];
      strAppendStringWithIndex(chanStr, STR_CH, index + 1);
      lv_label_set_text(source, chanStr);
    }
    if (output->revert) {
      lv_obj_clear_flag(revert, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(revert, LV_OBJ_FLAG_HIDDEN);
    }

    char s[32];
    getLimitNumString(s, sizeof(s), output->min, PREC1,
                      -LIMITS_MIN_MAX_OFFSET, true);
    lv_label_set_text(min, s);

    getLimitNumString(s, sizeof(s), output->max, PREC1,
                      +LIMITS_MIN_MAX_OFFSET, true);
    lv_label_set_text(max, s);

    getLimitNumString(s, sizeof(s), output->offset, PREC1, 0, true);
    lv_label_set_text(offset, s);

    lv_label_set_text_fmt(center, "%d%s", PPM_CENTER + output->ppmCenter,
                          output->symetrical ? " =" : CHAR_DELTA);

    curve->show(output->curve);
    warning(output->curve && !isCurveUsed(abs(output->curve) - 1));
  }

  static LAYOUT_SIZE_SCALED(CH_LINE_H, 32, 50)
  static LAYOUT_VAL_SCALED(CH_BAR_WIDTH, 100)
  static LAYOUT_VAL_SCALED(CH_BAR_HEIGHT, 16)
  static LAYOUT_VAL_SCALED(BAR_XO, 17)
  static constexpr coord_t BAR_X = LCD_W - CH_BAR_WIDTH - BAR_XO;

  static constexpr coord_t SRC_X = PAD_TINY;
  static constexpr coord_t SRC_Y = 1;
  static LAYOUT_VAL_SCALED(SRC_W, 80)
  static constexpr coord_t SRC_H = CH_LINE_H - PAD_MEDIUM;
  static constexpr coord_t MIN_X = SRC_X + SRC_W + PAD_TINY;
  static LAYOUT_SIZE_SCALED(MIN_Y, 4, 2)
  static LAYOUT_VAL_SCALED(MIN_W, 52)
  static constexpr coord_t MAX_X = MIN_X + MIN_W + PAD_TINY;
  static constexpr coord_t MAX_Y = MIN_Y;
  static LAYOUT_SIZE_SCALED(MAX_W, 52, 60)
  static LAYOUT_SIZE(OFF_X, MAX_X + MAX_W + PAD_TINY, SRC_X + SRC_W + PAD_TINY)
  static LAYOUT_SIZE_SCALED(OFF_Y, 4, 24)
  static LAYOUT_SIZE_SCALED(OFF_W, 44, 52)
  static constexpr coord_t CTR_X = OFF_X + OFF_W + PAD_TINY;
  static constexpr coord_t CTR_Y = OFF_Y;
  static LAYOUT_VAL_SCALED(CTR_W, 60)
  static constexpr coord_t REV_X = CTR_X + CTR_W + PAD_TINY;
  static constexpr coord_t REV_Y = CTR_Y;
  static LAYOUT_VAL_SCALED(REV_W, 16)
  static constexpr coord_t CRV_X = REV_X + REV_W + PAD_TINY;
  static constexpr coord_t CRV_Y = REV_Y + 1;

 protected:
  int value = -10000;
  Messaging refreshMsg;

  bool isActive() const override { return false; }

  void checkEvents() override
  {
    if (!loaded) return;

    ListLineButton::checkEvents();

    int newValue = channelOutputs[index];
    if (value != newValue) {
      value = newValue;

      int chanVal = calcRESXto100(ex_chans[getOutputSrcCh(index)]);

      if (chanVal < -DEADBAND) {
        lv_obj_add_state(min, ETX_STATE_MINMAX_BOLD);
      } else {
        lv_obj_clear_state(min, ETX_STATE_MINMAX_BOLD);
      }

      if (chanVal > DEADBAND) {
        lv_obj_add_state(max, ETX_STATE_MINMAX_BOLD);
      } else {
        lv_obj_clear_state(max, ETX_STATE_MINMAX_BOLD);
      }
    }
  }
};

ModelOutputsPage::ModelOutputsPage(const PageDef& pageDef) :
    PageGroupItem(pageDef)
{
}

void ModelOutputsPage::build(Window* window)
{
  window->padAll(PAD_ZERO);
  window->padBottom(PAD_LARGE);

  new TextButton(window, {ADD_TRIMS_X, ADD_TRIMS_Y, ADD_TRIMS_W, ADD_TRIMS_H}, STR_ADD_ALL_TRIMS_TO_SUBTRIMS, [=]() {
    new ConfirmDialog(
        STR_TRIMS2OFFSETS, STR_ADD_ALL_TRIMS_TO_SUBTRIMS,
        [=] {
          moveTrimsToOffsets();
          Messaging::send(Messaging::REFRESH);
        });
    return 0;
  });

  new StaticText(window, {EXLIM_X, EXLIM_Y, EXLIM_W, EdgeTxStyles::STD_FONT_HEIGHT}, STR_ELIMITS, COLOR_THEME_PRIMARY1_INDEX, RIGHT);
  new ToggleSwitch(window, {EXLIMCB_X, EXLIMCB_Y, EXLIMCB_W, EXLIMCB_H}, GET_SET_DEFAULT(g_model.extendedLimits));

  for (uint8_t ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++) {
    // Channel settings
    auto btn = new OutputLineButton(window, ch);
    lv_obj_set_pos(btn->getLvObj(), TRIMB_X, TRIMB_Y + (ch * (OutputLineButton::CH_LINE_H + PAD_TINY)));
    btn->setWidth(TRIMB_W);

    LimitData* output = limitAddress(ch);
    btn->setPressHandler([=]() -> uint8_t {
      Menu* menu = new Menu();
      menu->addLine(STR_EDIT, [=]() { editOutput(ch, btn); });
      menu->addLine(STR_RESET, [=]() {
        output->min.setNumeric(0);
        output->max.setNumeric(0);
        output->offset.setNumeric(0);
        output->ppmCenter = 0;
        output->revert = false;
        output->curve = 0;
        output->symetrical = 0;
        output->srcCh = 0;
        storageDirty(EE_MODEL);
        btn->refresh();
      });
      menu->addLine(STR_COPY_STICKS_TO_OFS, [=]() {
        copySticksToOffset(ch);
        storageDirty(EE_MODEL);
        btn->refresh();
      });
      menu->addLine(STR_COPY_TRIMS_TO_OFS, [=]() {
        copyTrimsToOffset(ch);
        storageDirty(EE_MODEL);
        btn->refresh();
      });
      menu->addLine(STR_COPY_MIN_MAX_TO_OUTPUTS, [=]() {
        copyMinMaxToOutputs(ch);
        storageDirty(EE_MODEL);
        btn->refresh();
      });
      return 0;
    });
  }
}

void ModelOutputsPage::editOutput(uint8_t channel, OutputLineButton* btn)
{
  (new OutputEditWindow(channel))->onClosing([=]() { btn->refresh(); });
}
