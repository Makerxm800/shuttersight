#include "Theme.h"

#include <QGuiApplication>
#include <QStyleHints>
#include <QWidget>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif
#if defined(Q_OS_MACOS)
// Minimal Objective-C runtime declarations so the macOS appearance can be
// set from plain C++ without an Objective-C++ translation unit. These are
// stable libobjc entry points; the classes are looked up by name at run
// time and every step is null-checked.
extern "C" {
typedef struct objc_object *id;
typedef struct objc_selector *SEL;
id objc_getClass(const char *name);
SEL sel_registerName(const char *name);
id objc_msgSend(id receiver, SEL selector, ...);
}
#endif

namespace theme {
namespace {

QColor mix(const QColor &a, const QColor &b, qreal t)
{
    return QColor(qRound(a.red() + (b.red() - a.red()) * t),
                  qRound(a.green() + (b.green() - a.green()) * t),
                  qRound(a.blue() + (b.blue() - a.blue()) * t));
}

QString hex(const QColor &c)
{
    return c.name(QColor::HexRgb);
}

} // namespace

QVector<StyleDef> styles()
{
    // The default Amber Slate is the original ShutterSight look; the rest
    // are new in 2.1.0 and carry the NEW tag in Settings.
    return {
        {QStringLiteral("amber"), QStringLiteral("Amber Slate"),
         QColor(0xf5, 0xa6, 0x23), QColor(0x1b, 0x1e, 0x24),
         QColor(0xf7, 0xf8, 0xfa), false},
        {QStringLiteral("ocean"), QStringLiteral("Ocean"),
         QColor(0x2e, 0xa8, 0xe0), QColor(0x0e, 0x1c, 0x28),
         QColor(0xf2, 0xf7, 0xfb), true},
        {QStringLiteral("meadow"), QStringLiteral("Meadow"),
         QColor(0x4c, 0xb8, 0x6d), QColor(0x12, 0x20, 0x17),
         QColor(0xf3, 0xf8, 0xf4), true},
        {QStringLiteral("sunset"), QStringLiteral("Sunset"),
         QColor(0xf0, 0x6f, 0x4a), QColor(0x24, 0x16, 0x14),
         QColor(0xfb, 0xf5, 0xf1), true},
        {QStringLiteral("crimson"), QStringLiteral("Crimson"),
         QColor(0xe0, 0x35, 0x4f), QColor(0x22, 0x11, 0x16),
         QColor(0xfb, 0xf3, 0xf5), true},
        {QStringLiteral("violet"), QStringLiteral("Violet"),
         QColor(0x9a, 0x6b, 0xe8), QColor(0x1a, 0x14, 0x28),
         QColor(0xf6, 0xf3, 0xfb), true},
        {QStringLiteral("graphite"), QStringLiteral("Graphite"),
         QColor(0xb8, 0xbe, 0xc9), QColor(0x16, 0x17, 0x1a),
         QColor(0xf4, 0xf4, 0xf5), true},
        {QStringLiteral("ice"), QStringLiteral("Ice"),
         QColor(0x35, 0xb6, 0xc9), QColor(0x0f, 0x20, 0x24),
         QColor(0xf0, 0xf8, 0xfa), true},
        {QStringLiteral("rose"), QStringLiteral("Rose"),
         QColor(0xe8, 0x6b, 0xa8), QColor(0x24, 0x14, 0x1e),
         QColor(0xfb, 0xf3, 0xf7), true},
    };
}

StyleDef styleById(const QString &id)
{
    for (const StyleDef &def : styles()) {
        if (def.id == id)
            return def;
    }
    return styles().first();
}

QColor accent()
{
    return QColor(0xf5, 0xa6, 0x23);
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
        return QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
#else
        return true; // Qt 5.15 (32-bit Windows) has no colour-scheme API
#endif
    }
    return true;
}

Palette palette(const QString &styleId, bool dark)
{
    const StyleDef def = styleById(AppSettings::sanitizedStyleId(styleId));
    Palette p;
    p.dark = dark;
    p.accent = def.accent;
    p.danger = QColor(0xe8, 0x11, 0x23); // Windows close-button red
    if (dark) {
        p.bg = def.darkBase;
        p.surface = mix(def.darkBase, QColor(0xff, 0xff, 0xff), 0.055);
        p.surfaceRaised = mix(def.darkBase, QColor(0xff, 0xff, 0xff), 0.10);
        // Borders are tinted by the style accent, never leftover grey.
        p.border = mix(mix(def.darkBase, QColor(0xff, 0xff, 0xff), 0.16),
                       def.accent, 0.22);
        p.text = QColor(0xec, 0xee, 0xf1);
        p.muted = mix(QColor(0x9a, 0xa1, 0xab), def.accent, 0.12);
        p.hover = mix(def.darkBase, QColor(0xff, 0xff, 0xff), 0.13);
        p.canvas = mix(def.darkBase, QColor(0x00, 0x00, 0x00), 0.45);
        p.accentHover = mix(def.accent, QColor(0xff, 0xff, 0xff), 0.16);
        p.accentText = QColor(0x1b, 0x1e, 0x24);
    } else {
        p.bg = def.lightBase;
        p.surface = QColor(0xff, 0xff, 0xff);
        p.surfaceRaised = mix(def.lightBase, QColor(0xff, 0xff, 0xff), 0.55);
        p.border = mix(mix(def.lightBase, QColor(0x2b, 0x2f, 0x36), 0.16),
                       def.accent, 0.30);
        p.text = QColor(0x22, 0x26, 0x2d);
        p.muted = mix(QColor(0x5d, 0x64, 0x70), def.accent, 0.14);
        p.hover = mix(def.lightBase, def.accent, 0.10);
        p.canvas = QColor(0x23, 0x26, 0x2d);
        p.accentHover = mix(def.accent, QColor(0x00, 0x00, 0x00), 0.10);
        // Light accents (amber, graphite) need dark text; saturated ones
        // read better with white. Luminance decides, not a guess per style.
        const qreal lum = 0.2126 * def.accent.redF() + 0.7152 * def.accent.greenF()
            + 0.0722 * def.accent.blueF();
        p.accentText = lum > 0.45 ? QColor(0x1b, 0x1e, 0x24)
                                  : QColor(0xff, 0xff, 0xff);
    }
    return p;
}

QColor canvasColor(CanvasBackground background, const Palette &p)
{
    switch (background) {
    case CanvasBackground::Light:
        return QColor(0xf2, 0xf3, 0xf5);
    case CanvasBackground::Checkerboard:
        return QColor(0x8a, 0x8f, 0x98); // base tone; canvas draws the checks
    case CanvasBackground::Dark:
        return p.canvas;
    }
    return p.canvas;
}

QColor iconColor(const Palette &p, bool enabled, bool checked)
{
    if (!enabled)
        return p.dark ? QColor(0x5a, 0x5f, 0x68) : QColor(0xb6, 0xba, 0xc2);
    if (checked)
        return p.accent;
    return p.text;
}

QString styleSheet(const Palette &p)
{
    const QString bg = hex(p.bg);
    const QString surface = hex(p.surface);
    const QString raised = hex(p.surfaceRaised);
    const QString border = hex(p.border);
    const QString text = hex(p.text);
    const QString muted = hex(p.muted);
    const QString hover = hex(p.hover);
    const QString accentHex = hex(p.accent);
    const QString accentHover = hex(p.accentHover);
    const QString accentText = hex(p.accentText);

    return QStringLiteral(
               "QMainWindow, QDialog { background: @bg@; color: @text@; }"
               "QWidget { color: @text@; font-size: 13px;"
               "  font-family: \"Shutter Sans\", \"Noto Sans\", \"DejaVu Sans\", sans-serif; }"
               "QFrame#toolbar { background: @surface@; border-bottom: 1px solid @border@; }"
               "QFrame#statusbar { background: @surface@; border-top: 1px solid @border@; }"
               "QFrame#infopanel { background: @surface@; border-left: 1px solid @border@; }"
               "QFrame#settingscard { background: @surface@; border: 1px solid @border@;"
               "  border-radius: 16px; }"
               "QFrame#group { background: @raised@; border: 1px solid @border@;"
               "  border-radius: 12px; }"
               "QLabel#title { font-size: 14px; font-weight: 600; }"
               "QLabel#section { font-size: 13px; font-weight: 700; }"
               "QLabel#muted, QLabel#status { color: @muted@; }"
               "QLabel#bigtitle { font-size: 27px; font-weight: 700; }"
               "QLabel#subtitle { color: @muted@; font-size: 14px; }"
               "QLabel#newtag { color: @accentText@; background: @accent@; border-radius: 6px;"
               "  padding: 1px 6px; font-size: 10px; font-weight: 700; }"
               "QPushButton { background: @raised@; color: @text@; border: 1px solid @border@;"
               "  border-radius: 8px; padding: 7px 16px; }"
               "QPushButton:hover { background: @hover@; border-color: @accent@; }"
               "QPushButton:pressed { background: @hover@; }"
               "QPushButton:disabled { color: @muted@; }"
               "QPushButton#primary { background: @accent@; color: @accentText@; border: none;"
               "  border-radius: 9px; padding: 10px 22px; font-weight: 600; }"
               "QPushButton#primary:hover { background: @accentHover@; }"
               "QPushButton#primary:disabled { background: @hover@; color: @muted@; }"
               "QPushButton#ghost { background: transparent; color: @text@;"
               "  border: 1px solid @border@; border-radius: 9px; padding: 10px 22px; }"
               "QPushButton#ghost:hover { background: @hover@; border-color: @accent@; }"
               "QPushButton#segment { background: transparent; border: 1px solid @border@;"
               "  border-radius: 9px; padding: 8px 10px; }"
               "QPushButton#segment:hover { background: @hover@; }"
               "QPushButton#segment:checked { background: @accent@; color: @accentText@;"
               "  border-color: @accent@; font-weight: 700; }"
               "QPushButton#stylecard { background: @raised@; border: 2px solid @border@;"
               "  border-radius: 11px; padding: 9px 8px; text-align: left; }"
               "QPushButton#stylecard:hover { background: @hover@; }"
               "QPushButton#stylecard:checked { border-color: @accent@; background: @hover@;"
               "  font-weight: 700; }"
               "QListWidget#filmstrip { background: @surface@; border: none;"
               "  border-top: 1px solid @border@; padding: 6px; outline: none; }"
               "QListWidget#filmstrip::item { border: 2px solid transparent;"
               "  border-radius: 8px; margin: 2px; }"
               "QListWidget#filmstrip::item:selected { border: 2px solid @accent@;"
               "  background: @hover@; }"
               "QListWidget#filmstrip::item:hover { background: @hover@; }"
               "QComboBox, QSpinBox { background: @raised@; border: 1px solid @border@;"
               "  border-radius: 8px; padding: 6px 9px; min-height: 20px; }"
               "QComboBox:hover, QSpinBox:hover { border-color: @accent@; }"
               "QComboBox::drop-down { border: none; width: 24px;"
               "  subcontrol-origin: padding; subcontrol-position: center right; }"
               "QComboBox::down-arrow { image: url(:/assets/chevron-down.svg);"
               "  width: 14px; height: 14px; }"
               "QSpinBox::up-arrow { image: url(:/assets/chevron-up.svg);"
               "  width: 11px; height: 11px; }"
               "QSpinBox::down-arrow { image: url(:/assets/chevron-down.svg);"
               "  width: 11px; height: 11px; }"
               "QSpinBox::up-button, QSpinBox::down-button {"
               "  background: @hover@; border: none; width: 20px; }"
               "QComboBox QAbstractItemView { background: @surface@; color: @text@;"
               "  border: 1px solid @border@; selection-background-color: @hover@;"
               "  selection-color: @text@; outline: none; }"
               "QProgressBar { background: @hover@; border: 1px solid @border@;"
               "  border-radius: 6px; height: 10px; text-align: center; color: @text@; }"
               "QProgressBar::chunk { background: @accent@; border-radius: 5px; }"
               "QMenuBar { background: @surface@; color: @text@;"
               "  font-family: \"Shutter Sans\", sans-serif; }"
               "QMenuBar::item { font-family: \"Shutter Sans\", sans-serif;"
               "  font-size: 13px; padding: 4px 10px; }"
               "QMenuBar::item:selected { background: @hover@; border-radius: 5px; }"
               "QMenu { background: @surface@; color: @text@;"
               "  font-family: \"Shutter Sans\", sans-serif;"
               "  border: 1px solid @border@; border-radius: 9px; padding: 5px; }"
               "QMenu::item { font-family: \"Shutter Sans\", sans-serif;"
               "  font-size: 13px; padding: 6px 26px 6px 14px;"
               "  border-radius: 6px; }"
               "QMenu::item:selected { background: @hover@; }"
               "QMenu::item:disabled { color: @muted@; }"
               "QMenu::separator { height: 1px; background: @border@; margin: 5px 8px; }"
               "QToolTip { background: @surface@; color: @text@; border: 1px solid @border@;"
               "  border-radius: 6px; padding: 5px 8px; }"
               "QScrollArea { background: transparent; border: none; }"
               "QScrollArea > QWidget > QWidget { background: transparent; }"
               "QScrollBar:vertical { background: transparent; width: 9px; margin: 0; }"
               "QScrollBar::handle:vertical { background: @border@; border-radius: 4px;"
               "  min-height: 36px; }"
               "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
               "QScrollBar:horizontal { background: transparent; height: 9px; margin: 0; }"
               "QScrollBar::handle:horizontal { background: @border@; border-radius: 4px;"
               "  min-width: 36px; }"
               "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }"
               "QMessageBox { background: @surface@; }"
               "QMessageBox QLabel { color: @text@; }")
        .replace(QStringLiteral("@bg@"), bg)
        .replace(QStringLiteral("@surface@"), surface)
        .replace(QStringLiteral("@raised@"), raised)
        .replace(QStringLiteral("@border@"), border)
        .replace(QStringLiteral("@text@"), text)
        .replace(QStringLiteral("@muted@"), muted)
        .replace(QStringLiteral("@hover@"), hover)
        .replace(QStringLiteral("@accentHover@"), accentHover)
        .replace(QStringLiteral("@accentText@"), accentText)
        .replace(QStringLiteral("@accent@"), accentHex);
}

void applyWindowFrame(QWidget *window, const Palette &p)
{
    if (!window)
        return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    // Qt 6.8+: tells the platform (macOS appearance, Windows titlebar)
    // which scheme this app is using.
    QGuiApplication::styleHints()->setColorScheme(
        p.dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
#endif
#if defined(Q_OS_WIN)
    // DWM caption/border/text colours (Windows 11) + immersive dark mode
    // (Windows 10 1809+ / 11). Loaded dynamically: older Windows simply
    // ignores the attributes it does not know, and a missing dwmapi must
    // never stop the app from opening.
    using DwmSetWindowAttributeFn = HRESULT(WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
    static DwmSetWindowAttributeFn setAttribute = [] {
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        if (!dwm)
            return static_cast<DwmSetWindowAttributeFn>(nullptr);
        return reinterpret_cast<DwmSetWindowAttributeFn>(
            GetProcAddress(dwm, "DwmSetWindowAttribute"));
    }();
    if (!setAttribute)
        return;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd)
        return;
    const BOOL darkMode = p.dark ? TRUE : FALSE;
    // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE (19 on pre-20H1 builds).
    if (FAILED(setAttribute(hwnd, 20, &darkMode, sizeof(darkMode))))
        setAttribute(hwnd, 19, &darkMode, sizeof(darkMode));
    const auto colorRef = [](const QColor &c) {
        return static_cast<COLORREF>(RGB(c.red(), c.green(), c.blue()));
    };
    const COLORREF caption = colorRef(p.surface);
    const COLORREF border = colorRef(p.border);
    const COLORREF text = colorRef(p.text);
    setAttribute(hwnd, 35, &caption, sizeof(caption)); // DWMWA_CAPTION_COLOR
    setAttribute(hwnd, 34, &border, sizeof(border));   // DWMWA_BORDER_COLOR
    setAttribute(hwnd, 36, &text, sizeof(text));       // DWMWA_TEXT_COLOR
#elif defined(Q_OS_MACOS)
    // [NSWindow setAppearance: [NSAppearance appearanceNamed: ...]]
    if (QGuiApplication::platformName() == QStringLiteral("offscreen")) return; const id nsView = reinterpret_cast<id>(window->winId());
    if (!nsView)
        return;
    const id nsWindow = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(nsView, sel_registerName("window"));
    if (!nsWindow)
        return;
    const id appearanceClass = objc_getClass("NSAppearance");
    const id stringClass = objc_getClass("NSString");
    if (!appearanceClass || !stringClass)
        return;
    const id name = reinterpret_cast<id (*)(id,  SEL, const char *)>(objc_msgSend)(
        stringClass, sel_registerName("stringWithUTF8String:"),
        p.dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua");
    if (!name)
        return;
    const id appearance = reinterpret_cast<id (*)(id, SEL, id)>(objc_msgSend)(
        appearanceClass, sel_registerName("appearanceNamed:"), name);
    if (appearance)
        reinterpret_cast<void (*)(id, SEL, id)>(objc_msgSend)(nsWindow, sel_registerName("setAppearance:"), appearance);
#else
    Q_UNUSED(p);
#endif
}

} // namespace theme
