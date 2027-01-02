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

#include "model_mixes.h"

#include <algorithm>

#include "channel_bar.h"
#include "dialog.h"
#include "edgetx.h"
#include "menu.h"
#include "mixer_edit.h"
#include "mixes.h"
#include "toggleswitch.h"

#define SET_DIRTY()     storageDirty(EE_MODEL)

class MixLineButton : public InputMixButtonBase
{
 public:
  MixLineButton(Window* parent, uint8_t index) :
    InputMixButtonBase(parent, index)
  {
    // Allow multiplex icon to render outside this window
    lv_obj_add_flag(lvobj, LV_OBJ_FLAG_OVERFLOW_VISIBLE);

    delayLoad();
  }

  void delayedInit() override
  {
    // Add multiplex icon
    mplex = new StaticIcon(this, 0, 0, ICON_MPLEX_ADD, COLOR_THEME_SECONDARY1_INDEX);
    // Position multiplex icon to the left of the parent mix line
    mplex->setPos(-mplex->width() - PAD_MEDIUM, PAD_SMALL);

    refresh();
    ((InputMixGroupBase*)parent)->adjustHeight();
  }

  void refresh() override
  {
    check(isActive());

    const MixData& line = g_model.mixData[index];
    setWeight(line.weight, MIX_WEIGHT_MIN, MIX_WEIGHT_MAX);
    setSource(line.srcRaw);

    char tmp_str[64];
    char *s = tmp_str;
    *s = '\0';

    if (line.name[0]) {
      s = strAppend(s, line.name, LEN_EXPOMIX_NAME);
    }

    if (!line.swtch.isNone()) {
      if (tmp_str[0]) s = strAppend(s, " ");
      char* sw_pos = getSwitchPositionName(line.swtch);
      s = strAppend(s, sw_pos);
    }

    if (line.curve.value.raw != 0) {
      warning(!isCurveValid(line.curve));
      if (tmp_str[0]) s = strAppend(s, " ");
      getCurveRefString(s, sizeof(tmp_str) - (s - tmp_str), line.curve);
    }

    setOpts(tmp_str);

    if (mplex)
       mplex->setIcon((EdgeTxIcon)(ICON_MPLEX_ADD + line.mltpx));

    setFlightModes(line.flightModes);
  }

  void updatePos(coord_t x, coord_t y) override
  {
    setPos(x, y);
    // Don't show multiplex icon for first line
    if (mplex)
      mplex->show(y > ListLineButton::BTN_H);
  }

  bool isActive() const override { return isMixActive(index); }

 protected:
  StaticIcon* mplex = nullptr;
};

class MixGroup : public InputMixGroupBase
{
 public:
  MixGroup(Window* parent, const SourceRef& source) :
    InputMixGroupBase(parent, source)
  {
    adjustHeight();

    lv_obj_set_pos(label, PAD_TINY, -1);

    lv_obj_t* chText = nullptr;
    if (source.type == SOURCE_TYPE_CHANNEL &&
        g_model.limitData[source.index].name[0] != '\0') {
      chText = etx_label_create(lvobj, FONT_XS_INDEX);
      char chanStr[10];
      char* s = strAppend(chanStr, STR_CH);
      strAppendUnsigned(s, source.index + 1);
      lv_label_set_text(chText, chanStr);
      lv_obj_set_pos(chText, PAD_TINY, CHNUM_Y-1);
    }

    refresh();
  }

  void enableMixerMonitor()
  {
    if (!monitor)
      monitor = new MixerChannelBar(this, {ListLineButton::GRP_W - CHBAR_W - PAD_LARGE, 1, CHBAR_W, CHBAR_H}, source.index);
    monitorVisible = true;
    monitor->show();
    adjustHeight();
  }

  void disableMixerMonitor()
  {
    monitorVisible = false;
    monitor->hide();
    adjustHeight();
  }

  void adjustHeight() override
  {
    _adjustHeight(monitorVisible ? CHNUM_Y : 0);
  }

  static LAYOUT_VAL_SCALED(CHNUM_Y, 17)
  static LAYOUT_VAL_SCALED(CHBAR_W, 100)
  static LAYOUT_VAL_SCALED(CHBAR_H, 14)

 protected:
  MixerChannelBar* monitor = nullptr;
  bool monitorVisible = false;
};

ModelMixesPage::ModelMixesPage(Window* parent) : InputMixPageBase(parent)
{
}

bool ModelMixesPage::reachMixesLimit()
{
  if (getMixCount() >= MAX_MIXERS) {
    new MessageDialog(STR_WARNING, STR_NOFREEMIXER);
    return true;
  }
  return false;
}

bool ModelMixesPage::hasFreeMix()
{
  if (getMixCount() >= MAX_MIXERS) return false;

  uint8_t index = 0;
  MixData* line = mixAddress(0);

  // search for unused channels
  for (uint8_t ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++) {
    if (index >= MAX_MIXERS) break;
    bool skip_mix = (ch == 0 && is_memclear(line, sizeof(MixData)));
    if (line->destCh == ch && !skip_mix) {
      while (index < MAX_MIXERS && (line->destCh == ch) && !skip_mix) {
        ++index;
        ++line;
        skip_mix = (ch == 0 && is_memclear(line, sizeof(MixData)));
      }
    } else {
      return true;
    }
  }
  
  return false;
}

InputMixGroupBase* ModelMixesPage::getGroupByIndex(uint8_t index)
{
  MixData* mix = mixAddress(index);
  if (is_memclear(mix, sizeof(MixData))) return nullptr;

  int ch = mix->destCh;
  return getGroupBySrc(SourceRef_(SOURCE_TYPE_CHANNEL, ch));
}

InputMixGroupBase* ModelMixesPage::createGroup(Window* form, const SourceRef& src)
{
  auto group = new MixGroup(form, src);
  if (showMonitors) group->enableMixerMonitor();
  return group;
}

InputMixButtonBase* ModelMixesPage::createLineButton(InputMixGroupBase *group, uint8_t index)
{
  auto button = new MixLineButton(group, index);

  lines.emplace_back(button);
  group->addLine(button);

  uint8_t ch = group->getMixSrc().index;
  button->setPressHandler([=]() -> uint8_t {
    Menu *menu = new Menu();
    menu->addLine(STR_EDIT, [=]() {
        uint8_t idx = button->getIndex();
        editMix(ch, idx);
      });
    if (!reachMixesLimit()) {
      if (this->_copyMode != 0) {
        menu->addLine(STR_PASTE_BEFORE, [=]() {
          uint8_t idx = button->getIndex();
          pasteMixBefore(idx);
        });
        menu->addLine(STR_PASTE_AFTER, [=]() {
          uint8_t idx = button->getIndex();
          pasteMixAfter(idx);
        });
      }
      menu->addLine(STR_INSERT_BEFORE, [=]() {
        uint8_t idx = button->getIndex();
        insertMix(ch, idx);
      });
      menu->addLine(STR_INSERT_AFTER, [=]() {
        uint8_t idx = button->getIndex();
        insertMix(ch, idx + 1);
      });
      menu->addLine(STR_COPY, [=]() {
        this->_copyMode = COPY_MODE;
        this->_copySrc = button;
      });
      menu->addLine(STR_MOVE, [=]() {
        this->_copyMode = MOVE_MODE;
        this->_copySrc = button;
      });
    }
    menu->addLine(STR_DELETE, [=]() {
      uint8_t idx = button->getIndex();
      deleteMix(idx);
    });
    return button->isActive();
  });

  return button;
}

void ModelMixesPage::addLineButton(uint8_t index)
{
  MixData* mix = mixAddress(index);
  if (is_memclear(mix, sizeof(MixData))) return;
  int channel = mix->destCh;

  InputMixPageBase::addLineButton(SourceRef_(SOURCE_TYPE_CHANNEL, channel), index);
}

void ModelMixesPage::newMix()
{
  Menu* menu = new Menu();
  menu->setTitle(STR_MENU_CHANNELS);

  uint8_t index = 0;
  MixData* line = mixAddress(0);

  // search for unused channels
  for (uint8_t ch = 0; ch < MAX_OUTPUT_CHANNELS; ch++) {
    if (index >= MAX_MIXERS) break;
    bool skip_mix = (ch == 0 && is_memclear(line, sizeof(MixData)));
    if (line->destCh == ch && !skip_mix) {
      while (index < MAX_MIXERS && (line->destCh == ch) && !skip_mix) {
        ++index;
        ++line;
        skip_mix = (ch == 0 && is_memclear(line, sizeof(MixData)));
      }
    } else {
      std::string ch_name(getSourceString(SourceRef_(SOURCE_TYPE_CHANNEL, ch)));
      menu->addLineBuffered(ch_name.c_str(), [=]() { insertMix(ch, index); });
    }
  }
  menu->updateLines();
}

void ModelMixesPage::editMix(uint8_t channel, uint8_t index)
{
  _copyMode = 0;

  auto line = getLineByIndex(index);
  if (!line) return;

  auto edit = new MixEditWindow(channel, index);
  edit->onClosing([=]() {
    MixData* mix = mixAddress(index);
    if (is_memclear(mix, sizeof(MixData))) {
      deleteMix(index);
    } else {
      line->refresh();
    }
    (getGroupByIndex(index))->adjustHeight();
  });
}

void ModelMixesPage::insertMix(uint8_t channel, uint8_t index)
{
  _copyMode = 0;

  ::insertMix(index, channel);
  InputMixPageBase::addLineButton(SourceRef_(SOURCE_TYPE_CHANNEL, channel), index);
  editMix(channel, index);
}

void ModelMixesPage::deleteMix(uint8_t index, bool confirm)
{
  auto group = getGroupByIndex(index);
  if (!group) return;

  auto line = getLineByIndex(index);
  if (!line) return;

  auto mix = mixAddress(index);
  std::string s(getSourceString(group->getMixSrc()));
  s += " - ";
  if (mix->name[0]) {
    s += mix->name;
  } else {
    s += "#";
    s += std::to_string(group->getLineNumber(index));
  }

  if (!confirm || confirmationDialog(STR_DELETE_MIX_LINE, s.c_str())) {
    _copyMode = 0;

    ::deleteMix(index);

    group->removeLine(line);
    if (group->getLineCount() == 0) {
      group->closeWindow();
      removeGroup(group);
    } else {
      line->closeWindow();
    }
    removeLine(line);
  }
}

void ModelMixesPage::pasteMix(uint8_t dst_idx, uint8_t channel)
{
  if (!_copyMode || !_copySrc) return;
  uint8_t src_idx = _copySrc->getIndex();

  ::copyMix(src_idx, dst_idx, channel);
  addLineButton(dst_idx);

  if (_copyMode == MOVE_MODE) {
    src_idx = _copySrc->getIndex();
    deleteMix(src_idx, false);
  }

  _copyMode = 0;
}

static int _mixChnFromIndex(uint8_t index)
{
  MixData* mix = mixAddress(index);
  if (is_memclear(mix, sizeof(MixData))) return -1;
  return mix->destCh;
}

void ModelMixesPage::pasteMixBefore(uint8_t dst_idx)
{
  int channel = _mixChnFromIndex(dst_idx);
  pasteMix(dst_idx, channel);
}

void ModelMixesPage::pasteMixAfter(uint8_t dst_idx)
{
  int channel = _mixChnFromIndex(dst_idx);
  pasteMix(dst_idx + 1, channel);
}

void ModelMixesPage::build()
{
  setFlexLayout(LV_FLEX_FLOW_COLUMN, PAD_TINY);

  form = new Window(this, rect_t{0, 0, ListLineButton::GRP_W, LV_SIZE_CONTENT});
  form->setFlexLayout(LV_FLEX_FLOW_COLUMN, PAD_TINY);

  auto box = new Window(this, rect_t{});
  box->padAll(PAD_TINY);
  box->setFlexLayout(LV_FLEX_FLOW_ROW, PAD_SMALL);
  box->padLeft(PAD_MEDIUM);

  auto box_obj = box->getLvObj();
  lv_obj_set_style_flex_cross_place(box_obj, LV_FLEX_ALIGN_CENTER, 0);

  new StaticText(box, rect_t{}, STR_SHOW_MIXER_MONITORS);
  new ToggleSwitch(
      box, rect_t{}, [=]() { return showMonitors; },
      [=](uint8_t val) { enableMonitors(val); });

  addNewButton = new TextButton(this, rect_t{}, LV_SYMBOL_PLUS, [=]() {
    newMix();
    return 0;
  });
  auto btn_obj = addNewButton->getLvObj();
  lv_obj_set_width(btn_obj, lv_pct(100));
  lv_group_focus_obj(btn_obj);

  groups.clear();
  lines.clear();

  bool focusSet = false;
  uint8_t index = 0;
  MixData* line = g_model.mixData;
  for (uint8_t ch = 0; (ch < MAX_OUTPUT_CHANNELS) && (index < MAX_MIXERS); ch++) {

    bool skip_mix = (ch == 0 && is_memclear(line, sizeof(MixData)));
    if (line->destCh == ch && !skip_mix) {

      // one group for the complete mixer channel
      auto group = createGroup(form, SourceRef_(SOURCE_TYPE_CHANNEL, ch));
      groups.emplace_back(group);
      while (index < MAX_MIXERS && (line->destCh == ch) && !skip_mix) {
        // one button per input line
        auto btn = createLineButton(group, index);
        if (!focusSet) {
          focusSet = true;
          lv_group_focus_obj(btn->getLvObj());
        }
        ++index;
        ++line;
        skip_mix = (ch == 0 && is_memclear(line, sizeof(MixData)));
      }
    }
  }
}

void ModelMixesPage::enableMonitors(bool enabled)
{
  if (showMonitors == enabled) return;
  showMonitors = enabled;

  for(auto* g : groups) {
    MixGroup* group = (MixGroup*)g;
    if (enabled) {
      group->enableMixerMonitor();
    } else {
      group->disableMixerMonitor();
    }
  }
}

void ModelMixesPage::checkEvents()
{
  PageGroupContent::checkEvents();
  addNewButton->show(hasFreeMix());
}
