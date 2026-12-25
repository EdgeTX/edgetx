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

AutoSelectWidget::AutoSelectWidget(QWidget * parent) :
  QWidget(parent),
  m_rawsource(nullptr),
  m_rawswitch(nullptr),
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

AutoSelectWidget::~AutoSelectWidget()
{
  if (m_filteredModel)
    delete m_filteredModel;
}

void AutoSelectWidget::init(ModelData * modelData, GeneralSettings * generalSettings,
                            Firmware * firmware, AbstractItemModel * itemModel,
                            int filter, SelectGroups groups)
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

void AutoSelectWidget::setField(RawSource & field)
{
  m_rawsource = &field;
  m_value = m_rawsource->toValue();
  m_lineEdit->setText(m_rawsource->toString(m_modelData, m_generalSettings));
}

void AutoSelectWidget::setField(RawSwitch & field)
{
  m_rawswitch = &field;
  m_value = m_rawswitch->toValue();
  m_lineEdit->setText(m_rawswitch->toString(m_firmware->getBoard(), m_generalSettings, m_modelData));
}
