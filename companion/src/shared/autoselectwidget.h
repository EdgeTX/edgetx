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

#include "autolineedit.h"
#include "autopushbutton.h"
#include "filtereditemmodels.h"
#include "rawsource.h"
#include "rawswitch.h"
#include "generalsettings.h"
#include "modeldata.h"
#include "eeprominterface.h"

#include <QWidget>
#include <QString>

typedef QPair<unsigned int, QString> AutoSelectGroup;
typedef QList<AutoSelectGroup> AutoSelectGroups;

template <typename T>
class AutoSelectWidget : public QWidget
{
  public:
    explicit AutoSelectWidget(QWidget * parent = nullptr);
    virtual ~AutoSelectWidget();

  protected:
    void setField(T & field);
    void init(ModelData * model, GeneralSettings * generalSettings, Firmware * firmware,
              AbstractItemModel * itemModel, int filter, AutoSelectGroups groups);

  private:
    AutoLineEdit *m_lineEdit;
    AutoPushButton *m_pushButton;
    T *m_field;
    int m_value;
    FilteredItemModel *m_filteredModel;
    ModelData *m_modelData;
    GeneralSettings *m_generalSettings;
    Firmware *m_firmware;
};
