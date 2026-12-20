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
                                 const QString negativeText) :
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

  connect(ui->btnAll, &QPushButton::pressed, [this] () {
    this->m_filteredModel->setFilterFlags(0);
  });

  // build buttons and connect
  const int maxgrpbtns = (ui->grdButtons->rowCount() - 2) * 2; // exclude All and Negative rows and 2 per row
  const int grpcnt = groups.count();

  for (int i = 0; i < maxgrpbtns; i++) {
    if (grpcnt < i){

    }
  }
}

ItemModelPicker::~ItemModelPicker()
{

}

void ItemModelPicker::accept()
{
  //if (m_filteredModel->selection() != m_initialSelect)
    emit changed(0);  // fix when above fixed

  QDialog::accept();
}
