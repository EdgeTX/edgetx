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

#include "itemmodelpicker.h"
#include "ui_itemmodelpicker.h"

ItemModelPicker::ItemModelPicker(QWidget * parent, const QString title,
                                 const int value,
                                 FilteredItemModel * baseModel,
                                 const AutoSelectWidget::SelectGroups groups,
                                 const QString negativeText,
                                 const bool clearButton) :
  QDialog(parent),
  ui(new Ui::ItemModelPicker),
  m_groupedModel(nullptr),
  m_initialValue(value)
{
  // create a clone item model to appy group filters against
  m_groupedModel = new FilteredItemModel();
  m_groupedModel->setSourceModel(baseModel);

  ui->setupUi(this);

  setWindowTitle(title);
  ui->btnClear->setVisible(clearButton);

  if (negativeText.isEmpty())
    ui->btnNegative->setVisible(false);
  else
    ui->btnNegative->setText(negativeText);

  connect(ui->btnAll, &QPushButton::pressed, [this] () {
    this->m_groupedModel->setFilterFlags(0);
  });

  // find all group buttons with name in format btnxx where xx is 01 to ...
  QList<QPushButton *> buttons = findChildren<QPushButton *>();

  for (int i = buttons.count() - 1; i > 0; i--) {
    if (buttons.at(i)->objectName().mid(3).toInt() == 0)
      buttons.remove(i);
  }

  int btnindex = 0;
  // set buttons and connect
  for (int i = 0; i < buttons.count(); i++) {
    if (i < groups.count()) {
      // do not display buttons with no items to list
      m_groupedModel->setFilterFlags(groups.at(i).first);

      if (m_groupedModel->rowCount() > 0) {
        buttons.at(btnindex)->setText(groups.at(i).second);
        connect(buttons.at(btnindex), &QPushButton::clicked, [this, groups, i] () {
          this->m_groupedModel->setFilterFlags(groups.at(i).first);
          this->ui->btnGroupTitle->setText(groups.at(i).second);
        });
        btnindex++;
      }
    } else {
      // hide unused buttons
      buttons.at(i)->setVisible(false);
    }
  }

  // reset filter
  ui->btnAll->click();

  // select selected to initialSelection
  QModelIndexList list = m_groupedModel->match(m_groupedModel->index(0, 0),
                                                AbstractItemModel::IMDR_Id,
                                                value, 1, Qt::MatchExactly);

  // running adjustSize inline does not give enogh time for widgets to have updated their geometry
  QTimer::singleShot(0, this, &ItemModelPicker::adjustSize);
  // need to allow time for adjustSize to complete otherwise this has no effect
  // this is an abitary delay through trial and error
  QTimer::singleShot(100, this, [this, list] () {
    if (list.count() > 0) {
      this->ui->listView->scrollTo(list.at(0), QAbstractItemView::PositionAtCenter);
      this->ui->listView->setCurrentIndex(list.at(0));
    }
  });
}

ItemModelPicker::~ItemModelPicker()
{

}

void ItemModelPicker::accept()
{
  QModelIndexList selected = ui->listView->selectionModel()->selectedIndexes();

  if (selected.count() > 0) {
    int newvalue = selected.at(0).data(AbstractItemModel::IMDR_Id).toInt();

    if (newvalue != m_initialValue)
      emit changed(newvalue);
  }

  QDialog::accept();
}
