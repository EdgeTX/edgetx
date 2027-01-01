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

#include <QHBoxLayout>

constexpr int MINIMUM_WIDTH { 120 };

AutoSource::AutoSource(QWidget * parent) :
  QWidget(parent),
  AutoSelectWidget<RawSource>(this)   // must use this as the placholder for the child layout
{
  // Remove layout margins so geometry matches the inner QLineEdit
  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  layout->addWidget(lineEdit());

  // Match standard QLineEdit size policy (Expanding horizontally, Fixed vertically)
  setSizePolicy(lineEdit()->sizePolicy());

  // Forward focus to the inner line edit
  setFocusProxy(lineEdit());
}

// Forward size hints so layouts treat the wrapper identically to QLineEdit
QSize AutoSource::sizeHint() const
{
  QSize hint = lineEdit()->sizeHint();
  hint.setWidth(qMax(hint.width(), MINIMUM_WIDTH));
  return hint;
}

QSize AutoSource::minimumSizeHint() const
{
  QSize minHint = lineEdit()->minimumSizeHint();
  minHint.setWidth(qMax(minHint.width(), MINIMUM_WIDTH));
  return minHint;
}

AutoSource::~AutoSource()
{
}

void AutoSource::onValueChanged(int value)
{
  emit currentDataChanged(value);
}

void AutoSource::setField(RawSource & src, AbstractItemModel * itemModel,
                          const RawSource::FilterGroups filter,
                          AbstractPanel * panel)
{
  const AutoSelectFilterToggle posNegFilter = {
    { RawSource::PositiveGroup,    tr("Positive") },
    { RawSource::NegativeGroup,    tr("Negative") }
  };

  // order sets button sequence in picker dialog
  const AutoSelectFilters groupFilters = {
    { RawSource::InputsGroup,      tr("Inputs") },
    { RawSource::AxisGroup,        tr("Axis") },
    { RawSource::PotsGroup |
      RawSource::SlidersGroup,     tr("Pots") },
    { RawSource::TrimsGroup,       tr("Trims") },
    { RawSource::OthersGroup,      tr("Others") },
    { RawSource::SwitchesGroup |
      RawSource::FuncSwGroup,      tr("Switches") },
    { RawSource::ChannelsGroup,    tr("Channels") },
    { RawSource::LogicalSwGroup,   tr("Logical Switches") },
    { RawSource::GVarsGroup,       tr("Global Variables") },
    { RawSource::TelemGroup,       tr("Telemetry") },
    { RawSource::TrainerGroup,     tr("Trainer") },
    { RawSource::CyclicGroup,      tr("Cyclic") },
    { RawSource::MixScriptsGroup,  tr("Scripts") }
  };

  AutoSelectWidget<RawSource>::setFieldInit(src, tr("Sources"), itemModel, (int)filter,
                                            posNegFilter, groupFilters, panel);
}
