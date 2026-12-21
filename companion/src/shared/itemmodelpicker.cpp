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
                                 FilteredItemModel * filteredModel,
                                 const int initialSelect,
                                 const AutoSelectWidget::SelectGroups groups,
                                 const QString negativeText,
                                 const bool clearButton) :
  QDialog(parent),
  ui(new Ui::ItemModelPicker),
  m_filteredModel(filteredModel),
  m_initialSelect(initialSelect)
{
  ui->setupUi(this);

  setWindowTitle(title);

  if (negativeText.isEmpty())
    ui->btnNegative->setVisible(false);
  else
    ui->btnNegative->setText(negativeText);

  ui->btnClear->setVisible(clearButton);

  connect(ui->btnAll, &QPushButton::pressed, [this] () {
    this->m_filteredModel->setFilterFlags(0);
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
      if (!groups.at(i).second.isEmpty()) {
        m_filteredModel->setFilterFlags(groups.at(i).first);

        // do not display buttons with no items to list
        if (m_filteredModel->rowCount() > 0) {
          buttons.at(btnindex)->setText(groups.at(i).second);
          connect(buttons.at(btnindex), &QPushButton::pressed, [this, groups, i] () {
            this->m_filteredModel->setFilterFlags(groups.at(i).first);
          });
          btnindex++;
        }
      }
    }
  }

  // hide unused buttons
  for (int i = btnindex; i < buttons.count(); i++)
    buttons.at(i)->setVisible(false);

  ui->btnAll->click();

  // refresh with timer
}

ItemModelPicker::~ItemModelPicker()
{

}

void ItemModelPicker::accept()
{
  //if (ui->listView-> != m_initialSelect)
    emit changed(0);  // fix when above fixed

  QDialog::accept();
}
