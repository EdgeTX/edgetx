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
  AutoWidget(parent),
  m_field(nullptr),
  m_baseModel(nullptr)
{
  //  TODO check if now required since single widget
  QHBoxLayout *layout = new QHBoxLayout(parent);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);

  m_lineEdit = new AutoLineEdit(parent);
  m_lineEdit->setFixedWidth(120); // should be set to content but no native support
  m_lineEdit->setReadOnly(true);
  m_lineEdit->setBindAction([this] { this->onButtonClicked(); });

  layout->addWidget(m_lineEdit);

  //m_pushButton = new AutoPushButton(parent, "v");
  //m_pushButton->setFixedWidth(25);
  //m_pushButton->setBindClicked([this] { this->onButtonClicked(); } );

  //layout->addWidget(m_pushButton);
}

template <typename T>
AutoSelectWidget<T>::~AutoSelectWidget()
{
  if (m_baseModel)
    delete m_baseModel;
}

template <typename T>
void AutoSelectWidget<T>::setFieldInit(T & field,
                                       const QString title,
                                       AbstractItemModel * itemModel,
                                       const int filter,
                                       const AutoSelectToggle posNeg,
                                       const AutoSelectGroups groups,
                                       AbstractPanel * panel)
{
  setPanel(panel);
  m_field = &field;
  m_title = title;
  // apply the primary use case filter for the widget
  // this establishes the list of all valid items and
  // from which all subset filters are based
  m_baseModel = new FilteredItemModel(itemModel, filter);
  m_posNeg = posNeg;
  m_groups = groups;
  updateValue();
}

template <typename T>
void AutoSelectWidget<T>::onButtonClicked()
{
  ItemModelPicker *picker = new ItemModelPicker(m_lineEdit, m_title, m_field->toValue(),
                                                m_baseModel, m_posNeg, m_groups);
  picker->setBindValueChanged([this] (int value) {
    *this->m_field = T(value);
    this->updateValue();
    this->runPostChanged();
  });
  picker->exec();
  picker->deleteLater();
}

template <typename T>
void AutoSelectWidget<T>::updateValue()
{
  setLock(true);
  QModelIndexList list = m_baseModel->match(m_baseModel->index(0, 0),
                                            AbstractItemModel::IMDR_Id,
                                            m_field->toValue(), 1, Qt::MatchExactly);
  m_lineEdit->setText(list.count() > 0 ? list.at(0).data().toString() : CPN_STR_UNKNOWN_ITEM);
  setLock(false);
}

// Explicitly instantiate the exact types used:
template class AutoSelectWidget<RawSource>;
template class AutoSelectWidget<RawSwitch>;
