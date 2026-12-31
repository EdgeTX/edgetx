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

#include <QLineEdit>
#include <QAction>

class AutoLineEdit: public QLineEdit, public AutoWidget
{
  Q_OBJECT

  public:
    explicit AutoLineEdit(QWidget * parent = nullptr, bool updateOnChange = false);
    virtual ~AutoLineEdit();


    virtual void updateValue() override;
    virtual void setText(const QString & text);
    virtual QString text() const;

    void setBindAction(std::function<void()> fn);
    void setBindModel(std::function<QAbstractItemModel*()> fn) = delete;

    void setField(char * field, int len, AbstractPanel * panel = nullptr);
    void setField(QString & field, int len = 0, AbstractPanel * panel = nullptr);

    void setLength(int len);
    void setEditSignal(bool onChange);
    // use for widget not bound to a memory address
    void setValue(QString text, AbstractPanel * panel, int len = 0);
    void setValue(QString text);

    signals:
    void currentDataChanged();

  protected slots:
    void onEdited();

  protected:
    virtual void setAutoText(QString text) override;

  private:
    char *m_charField;
    QString *m_strField;
    QString m_value;
    QAction *m_buttonAction;

    std::function<void()> m_action;

    QIcon createDropdownIcon(QWidget* widget);
    void setFieldInit(int len, AbstractPanel * panel);
};
