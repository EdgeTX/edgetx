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
  m_filteredModel(nullptr)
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
void AutoSelectWidget<T>::init(T & field, const QString title,
                               AbstractItemModel * itemModel, const int filter,
                               const AutoSelectToggle posNeg, const AutoSelectGroups groups,
                               const bool clearButton)
{
  m_field = &field;
  m_value = m_field->toValue();
  m_title = title;
  m_filteredModel = new FilteredItemModel(itemModel, filter);
  m_posNeg = posNeg;
  m_groups = groups;
  m_clearButton = clearButton;
  setLineEditText();
  connect(m_pushButton, &QPushButton::clicked, this, &AutoSelectWidget<T>::onButtonClicked);
}

template <typename T>
void AutoSelectWidget<T>::onButtonClicked()
{
  ItemModelPicker *picker = new ItemModelPicker(this, m_title, m_value,
                                m_filteredModel, m_posNeg, m_groups, m_clearButton);

  connect(picker, &ItemModelPicker::changed, this, [this] (int value) {
    this->m_value = value;
    this->setLineEditText();
    // TODO update the source m_field !!!!!!
  });

  picker->exec();
  picker->deleteLater();
}

template <typename T>
void AutoSelectWidget<T>::setLineEditText()
{
  QModelIndexList list = m_filteredModel->match(m_filteredModel->index(0, 0),
                                                AbstractItemModel::IMDR_Id,
                                                m_value, 1, Qt::MatchExactly);
  m_lineEdit->setText(list.count() > 0 ? list.at(0).data().toString() : "");
}

// Explicitly instantiate the exact types used:
template class AutoSelectWidget<RawSource>;
template class AutoSelectWidget<RawSwitch>;
