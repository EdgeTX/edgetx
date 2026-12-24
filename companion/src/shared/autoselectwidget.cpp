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
  m_filteredModel(nullptr)
{
  m_lineEdit = new AutoLineEdit(this);
  // set properties
  m_lineEdit->setReadOnly(true);

  m_pushButton = new AutoPushButton(this);
  // set properties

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

void AutoSelectWidget::setField(RawSource * field)
{
  m_rawsource = field;
  m_value = m_rawsource->toValue();
}

void AutoSelectWidget::setField(RawSwitch * field)
{
  m_rawswitch = field;
  m_value = m_rawswitch->toValue();
}

void AutoSelectWidget::setup(AbstractItemModel * itemModel, int allGroup, SelectGroups groups)
{
  m_filteredModel = new FilteredItemModel(itemModel);
  connect(m_pushButton, &QPushButton::pressed, [this, allGroup, groups] () {
    ItemModelPicker *picker = new ItemModelPicker(this, tr("Sources"), m_value, this->m_filteredModel, allGroup, groups);
    picker->show();
    picker->deleteLater();
  });
}

