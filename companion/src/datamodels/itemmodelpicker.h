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

#pragma once

#include "autoselectwidget.h"

#include <QDialog>

namespace Ui {
  class ItemModelPicker;
}

class ItemModelPicker : public QDialog, public AutoWidget
{
    Q_OBJECT

  public:
    ItemModelPicker(QWidget * parent, const QString title,
                    const int value,
                    FilteredItemModel * baseModel,
                    const AutoSelectSignFilter signFilter,
                    const AutoSelectFilters groupFilters);

    virtual ~ItemModelPicker();

    // unused
    virtual void updateValue() override {}

    // called when OK button clicked and value has changed from
    // from time of loading the dialog
    // enables passing the new value by optional function call to non Q_OBJECT widgets
    // emit valueChanged(int) is called in the same circumstances for Q_OBJECT widgets
    void setBindValueChanged(std::function<void(int value)> pred);

  public slots:
    virtual void accept() Q_DECL_OVERRIDE;

  signals:
    void valueChanged(int value);

  private:
    Ui::ItemModelPicker *ui;
    FilteredItemModel *m_groupModel;
    FilteredItemModel *m_signModel;
    const int m_initialValue;
    int m_group;
    bool m_signNormal;

    std::function<void(int value)> m_valueChanged;

    void updateView(const int value);
};
