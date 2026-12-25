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

void AutoSource::init(RawSource & src, ModelData * model, GeneralSettings * generalSettings,
                      Firmware * firmware, AbstractItemModel * itemModel,
                      RawSource::FilterGroups filter)
{
  // order sets button sequence in picker dialog
  AutoSelectWidget::SelectGroups groups = {
    { RawSource::InputsGroup,      tr("Inputs") },
    { RawSource::AxisGroup,        tr("Axis") },
    { RawSource::PotsGroup,        tr("Pots") },
    { RawSource::TrimsGroup,       tr("Trims") },
    { RawSource::OthersGroup,      tr("Others") },
    { RawSource::SwitchesGroup,    tr("Switches") },
    { RawSource::ChannelsGroup,    tr("Channels") },
    { RawSource::LogicalSwGroup,   tr("Logical Switches") },
    { RawSource::TelemGroup,       tr("Telemetry") },
    { RawSource::TimersGroup,      tr("Timers") },
    { RawSource::TrainInputsGroup, tr("Trainer") },
    { RawSource::CyclicGroup,      tr("Cyclic") },
    { RawSource::MixScriptsGroup,  tr("Scripts") }
  };

  AutoSelectWidget::setup(model, generalSettings, firmware, itemModel, (int)filter, groups);
  AutoSelectWidget::setField(src);
}
