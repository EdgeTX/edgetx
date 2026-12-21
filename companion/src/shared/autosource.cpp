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

#include "autosource.h"

AutoSource::AutoSource(QWidget * parent) :
  AutoSelectWidget(parent)
{

}

AutoSource::~AutoSource()
{

}

void AutoSource::init(RawSource * src, AbstractItemModel * itemModel)
{
  AutoSelectWidget::setField(src);
  AutoSelectWidget::SelectGroups groups = {
    { RawSource::InputsGroup,   tr("Inputs") },
    { RawSource::InputsGroup,   tr("Axis") },
    { RawSource::InputsGroup,   tr("Pots") },
    { RawSource::InputsGroup,   tr("Other") },
    { RawSource::InputsGroup,   tr("Cyclic") },
    { RawSource::TrimsGroup,    tr("Trims") },
    { RawSource::SwitchesGroup, tr("Switches") },
    { RawSource::InputsGroup,   tr("Channels") },
    { RawSource::GVarsGroup,    tr("Gvars") }
  };
  AutoSelectWidget::setup(itemModel, groups);
}
