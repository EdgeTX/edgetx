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

// read-only text box to manage the display and editing a RawSource
// provides Qt signals and slots for parent template class
class AutoSource : public QWidget, public AutoSelectWidget<RawSource>
{
  Q_OBJECT

  public:
    explicit AutoSource(QWidget * parent = nullptr);
    virtual ~AutoSource();

    void setField(RawSource & src, AbstractItemModel * itemModel,
                  const RawSource::FilterGroups filter,
                  AbstractPanel * panel = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

  signals:
    void currentDataChanged(int value);

  protected:
    virtual void onValueChanged(int value) override;

  private:
};
