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
                                 const AbstractItemModel * itemModel,
                                 const int defaultSelection,
                                 const AutoSelectWidget::SelectGroups groups,
                                 const QString negRevertText)
  QDialog(parent),
  ui(new Ui::ItemModelPicker)
{
  ui->setupUi(this);

  ui->setWindowTitle(title);

  if (negRevertText.isEmpty())
    ui->btnNegRev->visible(false);
  else
    ui->btnNegRev->setText(negRevertText);

  // connect

}

ItemModelPicker::~ItemModelPicker()
{

}
