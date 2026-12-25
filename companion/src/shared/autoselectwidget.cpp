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

#include "autoselectwidget.h"
#include "itemmodelpicker.h"

#include <QHBoxLayout>

template <typename T>
AutoSelectWidget<T>::AutoSelectWidget(QWidget * parent) :
  QWidget(parent),
  m_field(nullptr),
  m_filteredModel(nullptr),
  m_modelData(nullptr),
  m_generalSettings(nullptr),
  m_firmware(nullptr)
{
  m_lineEdit = new AutoLineEdit(this);
  // set properties
  m_lineEdit->setFixedWidth(100);
  m_lineEdit->setReadOnly(true);

  m_pushButton = new AutoPushButton(this);
  // set properties
  m_pushButton->setFixedWidth(25);

  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(m_lineEdit);
  layout->addWidget(m_pushButton);
}

template <typename T>
AutoSelectWidget<T>::~AutoSelectWidget()
{
  if (m_filteredModel)
    delete m_filteredModel;
}

template <typename T>
void AutoSelectWidget<T>::init(ModelData * modelData, GeneralSettings * generalSettings,
                            Firmware * firmware, AbstractItemModel * itemModel,
                            int filter, AutoSelectGroups groups)
{
  m_modelData = modelData;
  m_generalSettings = generalSettings;
  m_firmware = firmware;
  m_filteredModel = new FilteredItemModel(itemModel, filter);
  connect(m_pushButton, &QPushButton::clicked, [this, groups] () {
    ItemModelPicker *picker = new ItemModelPicker(this, tr("Sources"), this->m_value, this->m_filteredModel, groups);
    picker->show();
    picker->deleteLater();
  });
}

template <typename T>
void AutoSelectWidget<T>::setField(T & field)
{
  m_field = &field;
  m_value = m_field->toValue();
  m_lineEdit->setText(m_field->toString(m_modelData, m_generalSettings));
}

// Explicitly instantiate the exact types used:
template class AutoSelectWidget<RawSource>;
template class AutoSelectWidget<RawSwitch>;
