#include "Theme.h"

#include <QGuiApplication>
#include <QStyleHints>

namespace theme {

QColor accent()
{
    return QColor(0xf5, 0xa6, 0x23); // warm amber
}

bool resolveDark(ThemeMode mode)
{
    switch (mode) {
    case ThemeMode::Light:
        return false;
    case ThemeMode::Dark:
        return true;
    case ThemeMode::System:
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
        return true;
#endif
    }
    return true;
}

QColor canvasColor(CanvasBackground background, bool darkTheme)
{
    switch (background) {
    case CanvasBackground::Light:
        return QColor(0xf2, 0xf3, 0xf5);
    case CanvasBackground::Checkerboard:
        return QColor(0x8a, 0x8f, 0x98); // base tone; the canvas draws the checks
    case CanvasBackground::Dark:
        return darkTheme ? QColor(0x14, 0x16, 0x1a) : QColor(0x23, 0x26, 0x2d);
    }
    return QColor(0x14, 0x16, 0x1a);
}

QColor iconColor(bool darkTheme, bool enabled, bool checked)
{
    if (!enabled)
        return darkTheme ? QColor(0x5a, 0x5f, 0x68) : QColor(0xb6, 0xba, 0xc2);
    if (checked)
        return accent();
    return darkTheme ? QColor(0xe8, 0xea, 0xed) : QColor(0x2b, 0x2f, 0x36);
}

QString styleSheet(bool dark)
{
    const QString bg = dark ? QStringLiteral("#1b1e24") : QStringLiteral("#f7f8fa");
    const QString surface = dark ? QStringLiteral("#23262e") : QStringLiteral("#ffffff");
    const QString border = dark ? QStringLiteral("#33373f") : QStringLiteral("#e2e5ea");
    const QString text = dark ? QStringLiteral("#eceef1") : QStringLiteral("#22262d");
    const QString muted = dark ? QStringLiteral("#9aa1ab") : QStringLiteral("#6b7280");
    const QString hover = dark ? QStringLiteral("#2c3038") : QStringLiteral("#eef0f3");
    const QString amber = QStringLiteral("#f5a623");

    return QStringLiteral(
               "QMainWindow, QDialog { background: %1; color: %4; }"
               "QWidget { color: %4; font-size: 13px;"
               "  font-family: \"Shutter Sans\", \"Noto Sans\", \"DejaVu Sans\", sans-serif; }"
               "QFrame#toolbar { background: %2; border-bottom: 1px solid %3; }"
               "QFrame#statusbar { background: %2; border-top: 1px solid %3; }"
               "QFrame#infopanel { background: %2; border-left: 1px solid %3; }"
               "QLabel#title { font-size: 14px; font-weight: 600; }"
               "QLabel#muted, QLabel#status { color: %5; }"
               "QLabel#bigtitle { font-size: 26px; font-weight: 700; }"
               "QLabel#subtitle { color: %5; font-size: 14px; }"
               "QPushButton { background: %2; color: %4; border: 1px solid %3;"
               "  border-radius: 8px; padding: 7px 18px; }"
               "QPushButton:hover { background: %6; }"
               "QPushButton:default { border-color: %7; font-weight: 600; }"
               "QPushButton#primary { background: %7; color: #1b1e24; border: none;"
               "  border-radius: 9px; padding: 10px 22px; font-weight: 600; }"
               "QPushButton#primary:hover { background: #ffb63e; }"
               "QPushButton#primary:pressed { background: #e0951a; }"
               "QPushButton#ghost { background: transparent; color: %4;"
               "  border: 1px solid %3; border-radius: 9px; padding: 10px 22px; }"
               "QPushButton#ghost:hover { background: %6; }"
               "QListWidget#filmstrip { background: %2; border: none;"
               "  border-top: 1px solid %3; padding: 6px; outline: none; }"
               "QListWidget#filmstrip::item { border: 2px solid transparent;"
               "  border-radius: 8px; margin: 2px; }"
               "QListWidget#filmstrip::item:selected { border: 2px solid %7;"
               "  background: %6; }"
               "QListWidget#filmstrip::item:hover { background: %6; }"
               "QComboBox, QSpinBox { background: %2; border: 1px solid %3;"
               "  border-radius: 7px; padding: 6px 9px; min-height: 20px; }"
               "QComboBox::drop-down { border: none; width: 22px; }"
               "QCheckBox { spacing: 8px; }"
               "QCheckBox::indicator { width: 17px; height: 17px; border-radius: 5px;"
               "  border: 1px solid %3; background: %2; }"
               "QCheckBox::indicator:checked { background: %7; border-color: %7; }"
               "QMenuBar { background: %2; color: %4; font-family: \"Shutter Sans\", sans-serif; }"
               "QMenuBar::item { font-family: \"Shutter Sans\", sans-serif; font-size: 13px; }""QMenuBar::item:selected { background: %6; border-radius: 5px; }"
               "QMenu { background: %2; color: %4; font-family: \"Shutter Sans\", sans-serif; border: 1px solid %3;"
               "  border-radius: 9px; padding: 5px; }"
               "QMenu::item { font-family: \"Shutter Sans\", sans-serif; font-size: 13px; padding: 6px 26px 6px 14px; border-radius: 6px; }"
               "QMenu::item:selected { background: %6; }"
               "QMenu::separator { height: 1px; background: %3; margin: 5px 8px; }"
               "QToolTip { background: %2; color: %4; border: 1px solid %3;"
               "  border-radius: 6px; padding: 5px 8px; }"
               "QScrollBar:horizontal { background: transparent; height: 9px; margin: 0; }"
               "QScrollBar::handle:horizontal { background: %3; border-radius: 4px;"
               "  min-width: 36px; }"
               "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }")
        .arg(bg, surface, border, text, muted, hover, amber);
}

} // namespace theme
