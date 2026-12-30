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

#include "autowidget.h"
#include "autolineedit.h"
#include "autopushbutton.h"
#include "autotoolbutton.h"
#include "filtereditemmodels.h"
#include "rawsource.h"
#include "rawswitch.h"

#include <QWidget>
#include <QString>

typedef QPair<int, QString> AutoSelectGroup;
typedef QList<AutoSelectGroup> AutoSelectGroups;

struct AutoSelectToggle {
  AutoSelectGroup pos = { 0, "" };
  AutoSelectGroup neg = { 0, "" };

  AutoSelectToggle() = default;
};

template <typename T>
class AutoSelectWidget : public AutoWidget
{
  public:
    explicit AutoSelectWidget(QWidget * parent = nullptr);
    virtual ~AutoSelectWidget();

    virtual void updateValue() override;

  public slots:
    void onButtonClicked();
    void onPickerValueChanged(int value);

  protected:
    void setFieldInit(T & field, const QString title,
                      AbstractItemModel * itemModel, const int filter,
                      const AutoSelectToggle posNeg, const AutoSelectGroups groups,
                      AbstractPanel * panel = nullptr);

  private:
    T *m_field;
    QString m_title;
    FilteredItemModel *m_baseModel;
    AutoSelectToggle m_posNeg;
    AutoSelectGroups m_groups;
    AutoLineEdit *m_lineEdit;
    AutoPushButton *m_pushButton;
    AutoToolButton *m_toolButton;
};
