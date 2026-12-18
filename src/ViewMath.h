#pragma once

#include <QSize>
#include <QtMath>

// Small, pure helpers for the viewer geometry and navigation. They live in a
// header so the unit tests can cover them without constructing any widgets.
namespace viewmath {

// Scale factor that fits `image` inside `viewport` without cropping.
// A 90/270 degree rotation swaps the effective width and height.
inline double fitScale(QSize image, QSize viewport, int rotationDegrees)
{
    if (image.isEmpty() || viewport.isEmpty())
        return 1.0;
    QSize effective = image;
    const int quarterTurns = ((rotationDegrees / 90) % 4 + 4) % 4;
    if (quarterTurns % 2 == 1)
        effective.transpose();
    const double sx = double(viewport.width()) / double(effective.width());
    const double sy = double(viewport.height()) / double(effective.height());
    return qMin(sx, sy);
}

// Keep zoom inside sane limits: 2% .. 3200%.
inline double clampScale(double scale)
{
    return qBound(0.02, scale, 32.0);
}

// Index after moving `delta` steps through `count` images. With wrapping the
// ends join up; without it the index stops at the first/last image.
// Returns -1 when there is nothing to show.
inline int steppedIndex(int current, int count, int delta, bool wrap)
{
    if (count <= 0)
        return -1;
    if (current < 0)
        return delta >= 0 ? 0 : count - 1;
    int next = current + delta;
    if (wrap) {
        next %= count;
        if (next < 0)
            next += count;
        return next;
    }
    return qBound(0, next, count - 1);
}

} // namespace viewmath
