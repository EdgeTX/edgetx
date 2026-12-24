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

#include "view_channels.h"

#include "channel_bar.h"
#include "model_select.h"
#include "edgetx.h"

//-----------------------------------------------------------------------------

class ChannelsViewFooter : public Window
{
 public:
  explicit ChannelsViewFooter(Window* parent) :
      Window(parent, {0, parent->height() - FOOTER_H, LCD_W, FOOTER_H})
  {
    etx_solid_bg(lvobj, COLOR_THEME_SECONDARY1_INDEX);

    auto w =
        new Window(this, {PAD_MEDIUM, PAD_SMALL, LEG_COLORBOX + PAD_TINY, LEG_COLORBOX + PAD_TINY});
    w->setWindowFlag(NO_FOCUS);
    etx_solid_bg(w->getLvObj(), COLOR_THEME_SECONDARY3_INDEX);
    w = new Window(w, {1, 1, LEG_COLORBOX, LEG_COLORBOX});
    w->setWindowFlag(NO_FOCUS);
    etx_solid_bg(w->getLvObj(), COLOR_THEME_ACTIVE_INDEX);

    new StaticText(this, {LEG_COLORBOX + PAD_MEDIUM + PAD_SMALL, PAD_TINY, LV_SIZE_CONTENT, TXT_H}, STR_MONITOR_OUTPUT_DESC, COLOR_THEME_PRIMARY2_INDEX);

    int x = getTextWidth(STR_MONITOR_OUTPUT_DESC) + LEG_COLORBOX + PAD_MEDIUM * 2;

    w = new Window(this, {x + PAD_MEDIUM, PAD_SMALL, LEG_COLORBOX + PAD_TINY, LEG_COLORBOX + PAD_TINY});
    w->setWindowFlag(NO_FOCUS);
    etx_solid_bg(w->getLvObj(), COLOR_THEME_SECONDARY3_INDEX);
    w = new Window(w, {1, 1, LEG_COLORBOX, LEG_COLORBOX});
    w->setWindowFlag(NO_FOCUS);
    etx_solid_bg(w->getLvObj(), COLOR_THEME_FOCUS_INDEX);

    new StaticText(this, {x + LEG_COLORBOX + PAD_MEDIUM + PAD_SMALL, PAD_TINY, LV_SIZE_CONTENT, TXT_H},
                   STR_MONITOR_MIXER_DESC, COLOR_THEME_PRIMARY2_INDEX);
  }

  static LAYOUT_VAL_SCALED(LEG_COLORBOX, 14)
  static LAYOUT_VAL_SCALED(TXT_H, 18)
  static constexpr coord_t FOOTER_H = LEG_COLORBOX + PAD_SMALL * 2 + PAD_TINY;
};

//-----------------------------------------------------------------------------

static constexpr coord_t CHANS_H = 3 * ChannelBar::BAR_HEIGHT + PAD_THREE;

#if PORTRAIT
static constexpr int CHAN_COLS = 1;
static constexpr int CHAN_ROWS = 8;
#else
static constexpr int CHAN_COLS = 2;
static constexpr int CHAN_ROWS = (LCD_H - EdgeTxStyles::MENU_HEADER_HEIGHT - ChannelsViewFooter::FOOTER_H) / CHANS_H;
#endif

//-----------------------------------------------------------------------------

class ChannelsViewPage : public PageGroupContent
{
 public:
  explicit ChannelsViewPage(Window* parent, int page) :
      PageGroupContent(parent)
  {
    first = page * CHAN_COLS * CHAN_ROWS;
    last = first + CHAN_COLS * CHAN_ROWS - 1;
    if (last > MAX_OUTPUT_CHANNELS)
      last = MAX_OUTPUT_CHANNELS - 1;

    sprintf(title, STR_MONITOR_CHANNELS, first + 1, last + 1);
  }

  const char* getTitle() override
  {
    return title;
  }

 protected:
  char title[50];
  int first;
  int last;

  void build() override
  {
    padAll(PAD_ZERO);

    coord_t w = width() / CHAN_COLS - (PAD_SMALL * 2);

    // Channels bars
    for (uint8_t chan = first; chan <= last; chan += 1) {
      uint8_t i = chan - first;
#if PORTRAIT
      coord_t xPos = PAD_SMALL;
      coord_t yPos = i * ((height() - PAD_LARGE * 3) / CHAN_ROWS);
#else
      coord_t xPos = (i & 1) ? w + (PAD_SMALL * 2) : PAD_SMALL;
      coord_t yPos = (i / CHAN_COLS) * ((height() - ChannelsViewFooter::FOOTER_H) / CHAN_ROWS);
#endif
      new ComboChannelBar(this, {xPos, yPos, w, CHANS_H}, chan);
    }

    // Footer
    new ChannelsViewFooter(this);
  }
};

//-----------------------------------------------------------------------------

static bool isChanViewEnabled(int page)
{
  return page * CHAN_COLS * CHAN_ROWS < MAX_OUTPUT_CHANNELS;
}

static const PageDef channelsPages[] = {
  { ICON_MONITOR, nullptr, STR_DEF(STR_MONITOR_CHANNELS), PAGE_CREATE, QM_NONE, [](Window* parent) { return new ChannelsViewPage(parent, 0); }, []() { return isChanViewEnabled(0); }},
  { ICON_MONITOR, nullptr, STR_DEF(STR_MONITOR_CHANNELS), PAGE_CREATE, QM_NONE, [](Window* parent) { return new ChannelsViewPage(parent, 1); }, []() { return isChanViewEnabled(1); }},
  { ICON_MONITOR, nullptr, STR_DEF(STR_MONITOR_CHANNELS), PAGE_CREATE, QM_NONE, [](Window* parent) { return new ChannelsViewPage(parent, 2); }, []() { return isChanViewEnabled(2); }},
  { ICON_MONITOR, nullptr, STR_DEF(STR_MONITOR_CHANNELS), PAGE_CREATE, QM_NONE, [](Window* parent) { return new ChannelsViewPage(parent, 3); }, []() { return isChanViewEnabled(3); }},
  { EDGETX_ICONS_COUNT }
};

ChannelsViewMenu::ChannelsViewMenu() :
    TabsGroup(ICON_MONITOR, STR_MAIN_MENU_CHANNEL_MONITOR)
{
  for (int i = 0; channelsPages[i].icon != EDGETX_ICONS_COUNT; i += 1) {
    if (channelsPages[i].enabled())
      addPage(&channelsPages[i]);
  }
  setCurrentPage(0);
}
