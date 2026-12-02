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

#include "mixer_edit.h"

#include "channel_bar.h"
#include "curve_param.h"
#include "curveedit.h"
#include "edgetx.h"
#include "etx_lv_theme.h"
#include "getset_helpers.h"
#include "mixer_edit_adv.h"
#include "mixes.h"
#include "pagegroup.h"
#include "source_numberedit.h"
#include "sourcechoice.h"
#include "switchchoice.h"
#include "textedit.h"

#define SET_DIRTY() storageDirty(EE_MODEL)

class MixerEditStatusBar : public Window
{
 public:
  MixerEditStatusBar(Window *parent, const rect_t &rect, int8_t channel) :
      Window(parent, rect), _channel(channel)
  {
    // The mixer channel this line writes (MXn), not an output: an output
    // may take another mixer channel
    char s[LEN_CHANNEL_NAME + 16];
    char *p = strAppendStringWithIndex(s, STR_MIXCH, channel + 1);
    const char *name = nameGet(NAME_CHANNEL, channel);
    if (name[0]) {
      p = strAppend(p, " ");
      strAppend(p, name, LEN_CHANNEL_NAME);
    }
    new StaticText(this,
                   {MIX_STATUS_BAR_MARGIN, 0, LV_SIZE_CONTENT, ChannelBar::VAL_H},
                   s, COLOR_THEME_PRIMARY2_INDEX, FONT(XS) | LEFT);
    new MixerChannelBar(this,
                        {MIX_STATUS_BAR_MARGIN, ChannelBar::BAR_HEIGHT + PAD_TINY,
                         rect.w - (MIX_STATUS_BAR_MARGIN * 2),
                         ChannelBar::BAR_HEIGHT},
                        channel);
  }

  static LAYOUT_SIZE_SCALED(MIX_STATUS_BAR_MARGIN, 3, 0)

 protected:
  int8_t _channel;
};

MixEditWindow::MixEditWindow(int8_t channel, uint8_t index) :
    Page(ICON_MODEL_MIXER, PAD_MEDIUM), channel(channel), index(index)
{
  buildBody(body);
  buildHeader(header);
}

void MixEditWindow::buildHeader(Window *window)
{
  std::string title2(getSourceString(SourceRef_(SOURCE_TYPE_CHANNEL, (uint16_t)channel)));
  header->setTitle(STR_MIXES);
  header->setTitle2(title2);

  new MixerEditStatusBar(
      window,
      {window->getRect().w - MIX_STATUS_BAR_WIDTH - PageGroup::PAGE_GROUP_BACK_BTN_W, 0,
       MIX_STATUS_BAR_WIDTH, EdgeTxStyles::MENU_HEADER_HEIGHT},
      channel);
}

#if !NARROW_LAYOUT
static const lv_coord_t col_dsc[] = {LV_GRID_FR(1), LV_GRID_FR(2),
                                     LV_GRID_FR(1), LV_GRID_FR(3),
                                     LV_GRID_TEMPLATE_LAST};
#else
static const lv_coord_t col_dsc[] = {LV_GRID_FR(1), LV_GRID_FR(2),
                                     LV_GRID_TEMPLATE_LAST};
#endif

void MixEditWindow::buildBody(Window *form)
{
  FlexGridLayout grid(col_dsc, PAD_TINY);
  form->setFlexLayout();

  MixData *mix = mixAddress(index);

  // Name of the mixer channel this line mixes into
  auto line = form->newLine(grid);
  new StaticText(line, rect_t{}, STR_MIXCH_NAME);
  new NameEdit(line, rect_t{}, NAME_CHANNEL, mix->destCh, LEN_CHANNEL_NAME);

  // Mix name
  line = form->newLine(grid);
  new StaticText(line, rect_t{}, STR_NAME);
  new NameEdit(line, rect_t{}, NAME_MIX, index, LEN_EXPOMIX_NAME);

  // Source
  line = form->newLine(grid);
  new StaticText(line, rect_t{}, STR_SOURCE);
  new SourceChoice(line, rect_t{},
                   [=]() { return mix->srcRaw; },
                   [=](SourceRef ref) {
                     mix->srcRaw = ref;
                     SET_DIRTY();
                   }, true);

  // Weight
  line = form->newLine(grid);
  new StaticText(line, rect_t{}, STR_WEIGHT);
  auto svar = new SourceNumberEdit(line, MIX_WEIGHT_MIN, MIX_WEIGHT_MAX,
                                   &mix->weight,
                                   [=]() { SET_DIRTY(); });
  svar->setSuffix("%");

  // Offset
  new StaticText(line, rect_t{}, STR_OFFSET);
  auto gvar = new SourceNumberEdit(line, MIX_OFFSET_MIN, MIX_OFFSET_MAX,
                                   &mix->offset,
                                   [=]() { SET_DIRTY(); });
  gvar->setSuffix("%");

  // Switch
  line = form->newLine(grid);
  new StaticText(line, rect_t{}, STR_SWITCH);
  new SwitchChoice(line, rect_t{},
                   [=]() { return mix->swtch; },
                   [=](SwitchRef ref) {
                     mix->swtch = ref;
                     SET_DIRTY();
                   });

  // Curve
  const SourceRef& srcForCurve = mix->srcRaw;
  new StaticText(line, rect_t{}, STR_CURVE);
  new CurveParam(line, rect_t{}, &mix->curve, srcForCurve);

  line = form->newLine(grid);
  line->padAll(PAD_LARGE);
  auto btn =
      new TextButton(line, rect_t{}, LV_SYMBOL_SETTINGS, [=]() -> uint8_t {
        new MixEditAdvanced(channel, index);
        return 0;
      });
  lv_obj_set_width(btn->getLvObj(), lv_pct(100));
}
