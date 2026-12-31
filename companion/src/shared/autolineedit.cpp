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

#include "autolineedit.h"

#include <QIcon>
#include <QStyle>
#include <QStyleOption>
#include <QPainter>
#include <QPixmap>


AutoLineEdit::AutoLineEdit(QWidget * parent, bool updateOnChange):
  QLineEdit(parent),
  AutoWidget(parent),
  m_charField(NULL),
  m_strField(nullptr),
  m_value("")
{
  setEditSignal(updateOnChange);
}

AutoLineEdit::~AutoLineEdit()
{
}

QIcon AutoLineEdit::createDropdownIcon(QWidget* widget) {
  // 1. Determine appropriate icon size from the current style
  int iconSize = widget->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, widget);
  qreal dpr = widget->devicePixelRatioF();

  // 2. Create a High-DPI transparent pixmap
  QPixmap pixmap(QSize(iconSize, iconSize) * dpr);
  pixmap.setDevicePixelRatio(dpr);
  pixmap.fill(Qt::transparent);

  // 3. Configure the style option to match the widget's state and palette
  QStyleOption option;
  option.initFrom(widget);
  option.rect = QRect(0, 0, iconSize, iconSize);

  // 4. Ask the active QStyle to draw the native downward dropdown arrow
  QPainter painter(&pixmap);
  widget->style()->drawPrimitive(QStyle::PE_IndicatorArrowDown, &option, &painter, widget);

  return QIcon(pixmap);
}

void AutoLineEdit::setBindAction(std::function<void()> fn)
{
  m_action = std::move(fn);

  m_buttonAction = this->addAction(createDropdownIcon(this), QLineEdit::TrailingPosition);

  connect(m_buttonAction, &QAction::triggered, [this]() {
    this->m_action();
  });
}

void AutoLineEdit::setField(char * field, int len, AbstractPanel * panel)
{
  m_charField = field;
  setFieldInit(len, panel);
}

void AutoLineEdit::setField(QString & field, int len, AbstractPanel * panel)
{
  m_strField = &field;
  setFieldInit(len, panel);
}

void AutoLineEdit::setFieldInit(int len, AbstractPanel * panel)
{
  setPanel(panel);
  setLength(len);
  updateValue();
}

void AutoLineEdit::setLength(int len)
{
  if (len) setMaxLength(len);
}

void AutoLineEdit::setEditSignal(bool onChange)
{
  disconnect(this, &QLineEdit::textChanged, this, &AutoLineEdit::onEdited);
  disconnect(this, &QLineEdit::editingFinished, this, &AutoLineEdit::onEdited);

  if (onChange)
    connect(this, &QLineEdit::textChanged, this, &AutoLineEdit::onEdited);
  else
    connect(this, &QLineEdit::editingFinished, this, &AutoLineEdit::onEdited);
}

void AutoLineEdit::updateValue()
{
  setLock(true);

  if (m_strField)
    setText(*m_strField);
  else if (m_charField)
    setText(m_charField);
  else
    setText(m_value);

  setLock(false);
}

void AutoLineEdit::onEdited()
{
  if (lock())
    return;

  if (m_strField && *m_strField != text())
    *m_strField = text();
  else if (m_charField && strcmp(m_charField, text().toLatin1()))
    strcpy(m_charField, text().toLatin1());
  else if (m_value != text())
    m_value = text();
  else
    return;

  emit currentDataChanged();
  runPostChanged();
}

void AutoLineEdit::setAutoText(QString text)
{
  setLock(true);
  QLineEdit::setText(text);
  setLock(false);
}

void AutoLineEdit::setValue(QString text)
{
  if (!m_strField && !m_charField) {
    m_value = text;
    updateValue();
  }
}

void AutoLineEdit::setValue(QString text, AbstractPanel * panel, int len)
{
  if (!m_strField && !m_charField) {
    m_value = text;
    setFieldInit(len, panel);
  }
}

// virtual default
void AutoLineEdit::setText(const QString & text)
{
  QLineEdit::setText(text);
}

// virtual default
QString AutoLineEdit::text() const
{
  return QLineEdit::text();
}
