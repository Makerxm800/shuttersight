#pragma once

#include "Settings.h"

#include <QColor>
#include <QString>
#include <QVector>

// ShutterSight's own visual identity: deep slate surfaces with a warm amber
// accent (a nod to a camera's shutter / aperture markings) by default, plus
// optional styles. Every style has a dark and a light variant, so the
// Dark / Light / Device choice and the style choice compose: exactly one
// mode and exactly one style are ever selected. Every colour in a palette
// — borders included — is derived from the style, so no theme leaves
// another theme's grey borders behind.
class QWidget;

namespace theme {

struct StyleDef
{
    QString id;
    QString name;
    QColor accent;
    QColor darkBase;  // window background tint in dark mode
    QColor lightBase; // window background tint in light mode
    bool isNew = false;
};

QVector<StyleDef> styles();
StyleDef styleById(const QString &id);

struct Palette
{
    bool dark = true;
    QColor bg;
    QColor surface;
    QColor surfaceRaised;
    QColor border;
    QColor text;
    QColor muted;
    QColor hover;
    QColor accent;
    QColor accentHover;
    QColor accentText; // readable text on top of the accent
    QColor canvas;
    QColor danger; // close-button hover red
};

bool resolveDark(ThemeMode mode);
Palette palette(const QString &styleId, bool dark);
QString styleSheet(const Palette &palette);

QColor accent();
QColor canvasColor(CanvasBackground background, const Palette &palette);
QColor iconColor(const Palette &palette, bool enabled, bool checked);

// Make the outside window frame/titlebar follow the palette: Windows DWM
// caption/border/text colours + immersive dark mode, macOS window
// appearance, and Qt's colour scheme where the Qt version supports it.
// Safe to call before the window is shown (no white flash) and on every
// theme change; a no-op where the platform has no such API.
void applyWindowFrame(QWidget *window, const Palette &palette);

} // namespace theme
