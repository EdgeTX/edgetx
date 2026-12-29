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

#include "custom_failsafe.h"

#include "channel_bar.h"
#include "edgetx.h"
#include "etx_lv_theme.h"
#include "numberedit.h"

#define SET_DIRTY() storageDirty(EE_MODEL)

class ChannelFailsafeBargraph : public Window
{
 public:
  ChannelFailsafeBargraph(Window* parent, const rect_t& rect, uint8_t channel, uint8_t moduleIdx) :
      Window(parent, rect), channel(channel), moduleIdx(moduleIdx)
  {
    etx_obj_add_style(lvobj, styles->border_thin, LV_PART_MAIN);
    etx_obj_add_style(lvobj, styles->border_color[COLOR_BLACK_INDEX], LV_PART_MAIN);

    new OutputChannelBar(this, {0, 1, width() - 2, ChannelBar::BAR_HEIGHT},
                         channel, false, false);

    new ChannelBar(
        this, {0, ChannelBar::BAR_HEIGHT + PAD_THREE, width() - 2, ChannelBar::BAR_HEIGHT}, channel,
        [=] { return getModuleFailsafeChannels(moduleIdx)[channel]; },
        COLOR_THEME_WARNING_INDEX);

    hide();
  }

 protected:
  uint8_t channel;
  uint8_t moduleIdx;

  void checkEvents() override
  {
    Window::checkEvents();

    show(getModuleFailsafeChannels(moduleIdx)[channel] != FAILSAFE_CHANNEL_HOLD &&
         getModuleFailsafeChannels(moduleIdx)[channel] != FAILSAFE_CHANNEL_NOPULSE);
  }
};

class ChannelFailsafeEdit : public NumberEdit
{
  uint8_t channel;
  uint8_t moduleIdx;

  std::string getString()
  {
    auto value = getModuleFailsafeChannels(moduleIdx)[channel];
    if (value == FAILSAFE_CHANNEL_HOLD) {
      return STR_HOLD;
    } else if (value == FAILSAFE_CHANNEL_NOPULSE) {
      return STR_NONE;
    } else {
      if (g_eeGeneral.ppmunit == PPM_US) {
        value = PPM_CH_CENTER(channel) + value / 2;
        return formatNumberAsString(value, 0, 0, "", "");
      } else if (g_eeGeneral.ppmunit == PPM_PERCENT_PREC1) {
        value = calcRESXto1000(value);
        return formatNumberAsString(value, PREC1, 0, "", "%");
      } else {
        value = calcRESXto100(value);
        return formatNumberAsString(value, 0, 0, "", "%");
      }
    }
  }

 public:
  ChannelFailsafeEdit(Window* parent, uint8_t ch, int vmin, int vmax, uint8_t moduleIdx) :
      NumberEdit(parent, rect_t{0, 0, EdgeTxStyles::EDIT_FLD_WIDTH_NARROW, 0}, vmin, vmax,
                [=]() {
                  return calcRESXto1000(getModuleFailsafeChannels(moduleIdx)[ch]);
                },
                [=](int newValue) {
                  auto value = getModuleFailsafeChannels(moduleIdx)[channel];
                  if (value != FAILSAFE_CHANNEL_HOLD && value != FAILSAFE_CHANNEL_NOPULSE) {
                    getModuleFailsafeChannels(moduleIdx)[channel] = calc1000toRESX(newValue);
                    SET_DIRTY();
                  }
                }),
      channel(ch),
      moduleIdx(moduleIdx)
  {
    setDisplayHandler([=](int) -> std::string { return getString(); });
    update();
  }

  void update() override
  {
    auto value = getModuleFailsafeChannels(moduleIdx)[channel];
    if (value == FAILSAFE_CHANNEL_HOLD || value == FAILSAFE_CHANNEL_NOPULSE)
      disable();
    else
      enable();
    NumberEdit::update();
  }

  void toggle()
  {
    int16_t value = getModuleFailsafeChannels(moduleIdx)[channel];
    if (value == FAILSAFE_CHANNEL_HOLD) {
      value = FAILSAFE_CHANNEL_NOPULSE;
    } else if (value == FAILSAFE_CHANNEL_NOPULSE) {
      value = 0;
    } else {
      value = FAILSAFE_CHANNEL_HOLD;
    }
    getModuleFailsafeChannels(moduleIdx)[channel] = value;
    SET_DIRTY();
    update();
  }

  void copyChannel()
  {
    getModuleFailsafeChannels(moduleIdx)[channel] = channelOutputs[channel];
    SET_DIRTY();
    update();
  }
};

class ChannelFSCombo : public Window
{
  ChannelFailsafeEdit* edit = nullptr;

 public:
  ChannelFSCombo(Window* parent, uint8_t ch, int vmin, int vmax, uint8_t moduleIdx) :
      Window(parent, rect_t{})
  {
    padAll(PAD_TINY);

    setFlexLayout(LV_FLEX_FLOW_ROW, PAD_TINY, LV_SIZE_CONTENT);

    lv_obj_set_style_pad_column(lvobj, PAD_TINY, 0);
    lv_obj_set_style_flex_cross_place(lvobj, LV_FLEX_ALIGN_CENTER, 0);

    edit = new ChannelFailsafeEdit(this, ch, vmin, vmax, moduleIdx);
    new TextButton(this, rect_t{}, LV_SYMBOL_SETTINGS, [=]() {
      edit->toggle();
      return 0;
    });

    new TextButton(this, rect_t{}, LV_SYMBOL_COPY, [=]() {
      edit->copyChannel();
      return 0;
    });
  }

  void update() { edit->update(); }

 protected:
  Messaging refreshMsg;
};

static const lv_coord_t line_col_dsc[] = {LV_GRID_FR(2), LV_GRID_FR(5),
                                          LV_GRID_FR(3), LV_GRID_TEMPLATE_LAST};

FailSafePage::FailSafePage(uint8_t moduleIdx) : Page(ICON_STATS_ANALOGS)
{
  header->setTitle(STR_FAILSAFESET);

  body->setFlexLayout(LV_FLEX_FLOW_COLUMN, PAD_ZERO);

  FlexGridLayout grid(line_col_dsc, PAD_ZERO);

  new TextButton(body, rect_t{0, 0, LV_PCT(100), 0}, STR_CHANNELS2FAILSAFE,
                  [=]() {
                    setCustomFailsafe(moduleIdx);
                    AUDIO_WARNING1();
                    SET_DIRTY();
                    return 0;
                  });

  ModuleData* md = &g_model.moduleData[moduleIdx];
  auto start_ch = md->channelsStart;
  auto end_ch = md->channelsStart + maxModuleChannels(moduleIdx);

  const int lim = calcRESXto1000(
      g_model.extendedLimits ? 1024 * LIMIT_EXT_PERCENT / 100 : 1024);

  for (int ch = start_ch; ch < end_ch; ch++) {
    // Channel name
    auto line = body->newLine(grid);
    if (ch == start_ch) line->padTop(PAD_TINY);
    const char* ch_label = getSourceString(MIXSRC_FIRST_CH + ch);
    new StaticText(line, rect_t{}, ch_label);

    // Channel value
    new ChannelFSCombo(line, ch, -lim, lim, moduleIdx);

    // Channel bargraph
    auto bar = new ChannelFailsafeBargraph(
        line, rect_t{0, 0, FS_BARGRAPH_WIDTH, EdgeTxStyles::UI_ELEMENT_HEIGHT},
        ch, moduleIdx);
    lv_obj_set_style_grid_cell_x_align(bar->getLvObj(), LV_GRID_ALIGN_END, 0);
  }
}
