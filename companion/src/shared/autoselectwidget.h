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
#include "filtereditemmodels.h"
#include "rawsource.h"
#include "rawswitch.h"

#include <QWidget>
#include <QString>

typedef QPair<int, QString> AutoSelectFilter;
typedef QList<AutoSelectFilter> AutoSelectFilters;

struct AutoSelectSignFilter {
  AutoSelectFilter normal   = { 0, "" };
  AutoSelectFilter inverted = { 0, "" };

  AutoSelectSignFilter() = default;
};

// creates an AutoLineEdit widget with ability to
// interface with ItemModelPicker dialog
template <typename T>
class AutoSelectWidget : public AutoWidget
{
  // Note: Q_OBJECT does not support templated classes
  //       therefore no Qt signals and slots support
  //       thus the workarounds

  public:
    explicit AutoSelectWidget(QWidget * parent = nullptr);
    virtual ~AutoSelectWidget();

    virtual void updateValue() override;

  public slots:
    void onButtonClicked();
    void onPickerValueChanged(int value);

  protected:
    AutoLineEdit * lineEdit() const { return m_lineEdit; }

    void setFieldInit(T & field, const QString title,
                      AbstractItemModel * baseItemModel, const int baseFilter,
                      const AutoSelectSignFilter signFilter,
                      const AutoSelectFilters groupFilters,
                      AbstractPanel * panel = nullptr);

    // pass signal responsibility to the child
    virtual void onValueChanged(int value) = 0;

  private:
    T *m_field;
    QString m_title;
    FilteredItemModel *m_baseModel;
    AutoSelectSignFilter m_signFilter;
    AutoSelectFilters m_groupFilters;
    AutoLineEdit *m_lineEdit;
};
