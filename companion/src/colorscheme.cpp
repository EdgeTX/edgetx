/*
 * Copyright (C) EdgeTX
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

#include <QApplication>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QTimer>
#include <QWidget>
#include <memory>

#include "helpers.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0) && !defined(Q_OS_MACOS) && \
    !defined(Q_OS_WIN)
#define CPN_PALETTE_FOLLOWS_SCHEME

// Linux platform themes report the requested or system color scheme, but
// the palette comes from the toolkit theme: with GNOME's light "Adwaita"
// GTK theme the palette stays light even when dark is preferred. Use the
// Fusion palette for the active scheme whenever the theme palette does not
// match, and go back to the theme palette when it does.
static bool customPaletteSet = false;
static bool customPaletteDark = false;

static void updatePaletteForScheme()
{
  const bool wantDark =
      QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;

  if (customPaletteSet) {
    // Keep a palette that still matches: resetting it and setting it again
    // lets the theme's class palettes (e.g. QMenuBar) win over ours
    if (customPaletteDark == wantDark) return;
    QApplication::setPalette(QPalette());  // back to the theme palette
    customPaletteSet = false;
  }

  const bool isDark =
      QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
  if (wantDark != isDark) {
    // Fusion's standard palette follows the active color scheme
    std::unique_ptr<QStyle> fusion(QStyleFactory::create("Fusion"));
    if (fusion) {
      QApplication::setPalette(fusion->standardPalette());
      customPaletteSet = true;
      customPaletteDark = wantDark;
    }
  }
}
#endif

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
// A widget with a style sheet gets its palette fixed when the sheet is
// applied, so after a palette change it keeps the old colors (e.g. a light
// model list or a light palette(midlight) border in a dark window). Apply
// the sheets again once the new palette has reached every widget.
class StyleSheetRefresher : public QObject
{
 public:
  using QObject::QObject;

 protected:
  bool eventFilter(QObject* obj, QEvent* event) override
  {
    if (event->type() == QEvent::ApplicationPaletteChange && obj == qApp &&
        !pending) {
      pending = true;
      QTimer::singleShot(0, this, [this] {
        pending = false;
        const auto widgets = QApplication::allWidgets();
        for (QWidget* widget : widgets) {
          const QString sheet = widget->styleSheet();
          if (!sheet.isEmpty()) {
            widget->setStyleSheet(QString());
            widget->setStyleSheet(sheet);
          }
        }
      });
    }
    return false;
  }

 private:
  bool pending = false;
};
#endif

void Helpers::applyColorScheme(int scheme)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
  static bool refresherInstalled = false;
  if (!refresherInstalled) {
    qApp->installEventFilter(new StyleSheetRefresher(qApp));
    refresherInstalled = true;
  }

  Qt::ColorScheme cs = Qt::ColorScheme::Unknown;  // follow the system
  if (scheme == COLOR_SCHEME_LIGHT)
    cs = Qt::ColorScheme::Light;
  else if (scheme == COLOR_SCHEME_DARK)
    cs = Qt::ColorScheme::Dark;
  QGuiApplication::styleHints()->setColorScheme(cs);

#ifdef CPN_PALETTE_FOLLOWS_SCHEME
  // the system scheme may only become known later, e.g. from the portal
  static bool connected = false;
  if (!connected) {
    QObject::connect(QGuiApplication::styleHints(),
                     &QStyleHints::colorSchemeChanged, qApp,
                     [] { updatePaletteForScheme(); });
    connected = true;
  }
  updatePaletteForScheme();
#endif
#else
  Q_UNUSED(scheme)
#endif
}
