#pragma once

#include "Settings.h"

#include <QColor>
#include <QString>

// ShutterSight's own visual identity: deep slate surfaces with a warm amber
// accent (a nod to a camera's shutter / aperture markings), clean type, and
// generously rounded corners. Light and dark variants share the same accent.
namespace theme {

bool resolveDark(ThemeMode mode);
QString styleSheet(bool dark);

QColor accent();
QColor canvasColor(CanvasBackground background, bool darkTheme);
QColor iconColor(bool darkTheme, bool enabled, bool checked);

} // namespace theme
