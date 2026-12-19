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

#include <QMessageBox>

ItemModelPicker::ItemModelPicker(QWidget * parent, const QString title,
                                 const int value,
                                 FilteredItemModel * baseModel,
                                 const AutoSelectToggle posNeg,
                                 const AutoSelectGroups groups,
                                 const bool clearButton) :
  QDialog(parent),
  ui(new Ui::ItemModelPicker),
  m_groupModel(nullptr),
  m_posNegModel(nullptr),
  m_initialValue(value),
  m_group(-1),
  m_filterPositive(true)
{
  ui->setupUi(this);
  setWindowTitle(title);

  connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &ItemModelPicker::accept);
  connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

  // child item model to filter all available items optionally with group filter
  m_groupModel = new FilteredItemModel(baseModel);
  // child item model to further filter group with positive/negative filter
  // this must be refreshed after group model refreshed (in theory it should be handled by Qt as cascade)
  m_posNegModel = new FilteredItemModel(m_groupModel);
  // attach the last filtered model to the list
  ui->listView->setModel(m_posNegModel);

  connect(ui->btnAll, &QPushButton::clicked, [this, title, posNeg] () {
    // save currently selected index
    QModelIndex index = this->ui->listView->currentIndex();
    int savedvalue = 0;
    // Check if an item is actually active
    if (index.isValid()) {
      savedvalue = index.data(AbstractItemModel::IMDR_Id).toInt();
    }

    this->m_filterPositive = savedvalue >= 0;
    this->ui->btnGroupTitle->setText(title);
    this->m_groupModel->setFilterFlags(0);
    this->m_posNegModel->setFilterFlags(this->m_filterPositive ? posNeg.pos.first : posNeg.neg.first);
    this->updateView(savedvalue);

    if (this->ui->btnPosNeg->isVisible())
      this->ui->btnPosNeg->setText(this->m_filterPositive ? posNeg.neg.second : posNeg.pos.second);
  });

  if (clearButton) {
    ui->btnClear->setVisible(clearButton);
    // TODO do something eg set value to 0 and call btnAll
    connect(ui->btnClear, &QPushButton::clicked, this, [this, posNeg] ()
    {
      this->m_filterPositive = true;
      this->m_groupModel->setFilterFlags(0);
      this->m_posNegModel->setFilterFlags(posNeg.pos.first);

      if (ui->listView->model() && ui->listView->model()->rowCount() > 0) {
        ui->listView->setCurrentIndex(ui->listView->model()->index(0, 0));
      }

      this->ui->btnAll->clicked();
    });
  }

  if (posNeg.pos.first) {
    ui->btnPosNeg->setText(posNeg.neg.second);

    connect(ui->btnPosNeg, &QPushButton::clicked, [this, title, posNeg, groups] () {
      // save currently selected index
      QModelIndex index = this->ui->listView->currentIndex();
      int savedvalue = 0;
      // Check if an item is actually active
      if (index.isValid()) {
        savedvalue = index.data(AbstractItemModel::IMDR_Id).toInt();
      }

      this->m_filterPositive = !this->m_filterPositive;
      this->m_posNegModel->setFilterFlags(m_filterPositive ? posNeg.pos.first : posNeg.neg.first);
      // button text is opposite to filter
      ui->btnPosNeg->setText(m_filterPositive ? posNeg.neg.second : posNeg.pos.second);

      // opposite value
      this->updateView(-savedvalue);
    });
  } else
    ui->btnPosNeg->setVisible(false);

  // find all group buttons with name in format btnxx where xx is 01 to ...
  QList<QPushButton *> buttons = findChildren<QPushButton *>();

  for (int i = buttons.count() - 1; i > 0; i--) {
    if (buttons.at(i)->objectName().mid(3).toInt() == 0)
      buttons.remove(i);
  }

  // set buttons and connect
  for (int idx = 0; idx < buttons.count(); idx++) {
    if (idx < groups.count()) {
      m_groupModel->setFilterFlags(groups.at(idx).first);
      // do not display buttons with no items to list
      if (m_groupModel->rowCount() > 0) {
        buttons.at(idx)->setText(groups.at(idx).second);

        connect(buttons.at(idx), &QPushButton::clicked, [this, posNeg, groups, idx] () {
          this->m_group = idx;
          this->m_groupModel->setFilterFlags(groups.at(idx).first);
          // if qt does not invalidate
          // this->m_posNegModel->setFilterFlags(m_filterPositive ? posNeg.pos.first : posNeg.neg.first);
          // or
          // this->m_posNegModel->invalidate();
          this->ui->btnGroupTitle->setText(groups.at(idx).second);
        });
      } else {
        // hide buttons without entries
        buttons.at(idx)->setVisible(false);
      }
    } else {
      // hide unused buttons
      buttons.at(idx)->setVisible(false);
    }
  }

  // reset filter
  ui->btnAll->click();

  // running adjustSize inline does not give enogh time for widgets to have updated their geometry
  QTimer::singleShot(0, this, &ItemModelPicker::adjustSize);

  // need to allow time for adjustSize to complete otherwise this has no effect
  // this is an abitary delay through trial and error
  QTimer::singleShot(100, this, [this] () {
    this->updateView(this->m_initialValue);
    this->setFixedSize(this->size());
  });
}

ItemModelPicker::~ItemModelPicker()
{
  if (m_posNegModel)
    delete m_posNegModel;

  if (m_groupModel)
    delete m_groupModel;
}

void ItemModelPicker::accept()
{
  QModelIndexList selected = ui->listView->selectionModel()->selectedIndexes();

  if (selected.count() > 0 && selected.at(0).isValid()) {
    int newvalue = selected.at(0).data(AbstractItemModel::IMDR_Id).toInt();

    if (newvalue != m_initialValue)
      emit changed(newvalue);
  } else {
    QMessageBox::information(this, CPN_STR_APP_NAME, tr("Nothing selected"));
    return;
  }

  QDialog::accept();
}

void ItemModelPicker::updateView(const int value)
{
  QModelIndexList list = m_posNegModel->match(m_posNegModel->index(0, 0),
                                               AbstractItemModel::IMDR_Id,
                                               value, 1, Qt::MatchExactly);

  if (list.count() > 0) {
    this->ui->listView->setCurrentIndex(list.at(0));
    this->ui->listView->scrollTo(list.at(0), QAbstractItemView::PositionAtCenter);
  } else {
    this->ui->listView->setCurrentIndex(m_posNegModel->index(0, 0));
    this->ui->listView->scrollToTop();
  }
}
