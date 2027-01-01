#include "IconButton.h"

#include "Theme.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QEnterEvent>
#endif
#include <QMouseEvent>
#include <QPainter>
#include <QtMath>
#include <QPainterPath>
#include <QPropertyAnimation>

IconButton::IconButton(Icon icon, QWidget *parent)
    : QPushButton(parent)
    , m_icon(icon)
    , m_palette(theme::palette(QStringLiteral("amber"), true))
{
    setFixedSize(40, 40);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setFlat(true);
    m_hoverAnimation = new QPropertyAnimation(this, "hover", this);
    m_hoverAnimation->setDuration(140);
    m_hoverAnimation->setEasingCurve(QEasingCurve::OutCubic);
    m_pressAnimation = new QPropertyAnimation(this, "press", this);
    m_pressAnimation->setDuration(110);
    m_pressAnimation->setEasingCurve(QEasingCurve::OutCubic);
}

void IconButton::setPaletteColors(const theme::Palette &palette)
{
    m_palette = palette;
    update();
}

void IconButton::setCircular(bool circular)
{
    m_circular = circular;
    update();
}

void IconButton::setIconKind(Icon icon)
{
    m_icon = icon;
    update();
}

void IconButton::setHover(qreal value)
{
    m_hover = value;
    update();
}

void IconButton::setPress(qreal value)
{
    m_press = value;
    update();
}

void IconButton::animateTo(bool hoverProperty, qreal target)
{
    QPropertyAnimation *animation =
        hoverProperty ? m_hoverAnimation : m_pressAnimation;
    const qreal current = hoverProperty ? m_hover : m_press;
    animation->stop();
    if (!m_animations) {
        if (hoverProperty)
            setHover(target);
        else
            setPress(target);
        return;
    }
    animation->setStartValue(current);
    animation->setEndValue(target);
    animation->start();
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void IconButton::enterEvent(QEnterEvent *event)
#else
void IconButton::enterEvent(QEvent *event)
#endif
{
    QPushButton::enterEvent(event);
    if (isEnabled())
        animateTo(true, 1.0);
}

void IconButton::leaveEvent(QEvent *event)
{
    QPushButton::leaveEvent(event);
    animateTo(true, 0.0);
    animateTo(false, 0.0);
}

void IconButton::mousePressEvent(QMouseEvent *event)
{
    QPushButton::mousePressEvent(event);
    if (isEnabled())
        animateTo(false, 1.0);
}

void IconButton::mouseReleaseEvent(QMouseEvent *event)
{
    QPushButton::mouseReleaseEvent(event);
    animateTo(false, 0.0);
}

void IconButton::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // Animated highlight: fades in on hover, deepens while pressed, and a
    // checked toggle keeps a soft amber wash.
    const QRectF bounds = rect().adjusted(2, 2, -2, -2);
    const bool isClose = m_icon == Icon::Close;
    if (m_circular && isEnabled()) {
        // The circular gear: a real round button with a themed border,
        // not a bare glyph floating in the toolbar.
        painter.setPen(QPen(m_palette.border, 1.0));
        QColor fill = m_palette.surfaceRaised;
        if (m_hover > 0.001)
            fill = m_palette.hover;
        painter.setBrush(fill);
        painter.drawEllipse(bounds);
    }
    QColor wash = m_palette.dark ? QColor(0xff, 0xff, 0xff)
                                 : QColor(0x14, 0x16, 0x1a);
    const qreal strength = 0.10 * m_hover + 0.10 * m_press + (isChecked() ? 0.16 : 0.0);
    if (strength > 0.001 && isEnabled() && !m_circular) {
        wash.setAlphaF(qMin(strength, 0.32));
        if (isClose) {
            // Window/popup X: red hover like Windows, colour only.
            wash = m_palette.danger;
            wash.setAlphaF(qMin(0.25 + 0.75 * m_hover, 1.0));
        } else if (isChecked()) {
            wash = m_palette.accent;
            wash.setAlphaF(qMin(strength, 0.32));
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(wash);
        painter.drawRoundedRect(bounds, 10, 10);
    }

    QColor ink = theme::iconColor(m_palette, isEnabled(), isChecked());
    if (isClose && m_hover > 0.5 && isEnabled())
        ink = QColor(0xff, 0xff, 0xff);
    QPen pen(ink, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    // Slight shrink while pressed sells the click — except on the X,
    // which stays perfectly still (fade/colour only).
    const qreal scale = isClose ? 1.0 : 1.0 - 0.08 * m_press;
    painter.translate(rect().center());
    painter.scale(scale, scale);
    painter.translate(-rect().center());

    const QRectF r = rect().adjusted(10, 10, -10, -10); // 20x20 icon box
    const QPointF c = r.center();

    switch (m_icon) {
    case Icon::OpenImage: {
        painter.drawRoundedRect(r, 3, 3);
        painter.drawEllipse(QPointF(r.left() + 6, r.top() + 6), 2.2, 2.2);
        QPainterPath mountains;
        mountains.moveTo(r.left() + 2, r.bottom() - 2);
        mountains.lineTo(r.left() + 8, r.top() + 10);
        mountains.lineTo(r.left() + 12, r.top() + 14);
        mountains.lineTo(r.left() + 15, r.top() + 11);
        mountains.lineTo(r.right() - 2, r.bottom() - 2);
        painter.drawPath(mountains);
        break;
    }
    case Icon::OpenFolder: {
        QPainterPath folder;
        folder.moveTo(r.left() + 1, r.top() + 5);
        folder.lineTo(r.left() + 7, r.top() + 5);
        folder.lineTo(r.left() + 10, r.top() + 8);
        folder.lineTo(r.right() - 1, r.top() + 8);
        folder.lineTo(r.right() - 1, r.bottom() - 3);
        folder.lineTo(r.left() + 1, r.bottom() - 3);
        folder.closeSubpath();
        painter.drawPath(folder);
        break;
    }
    case Icon::Previous: {
        QPainterPath chevron;
        chevron.moveTo(c.x() + 4, c.y() - 7);
        chevron.lineTo(c.x() - 4, c.y());
        chevron.lineTo(c.x() + 4, c.y() + 7);
        painter.drawPath(chevron);
        break;
    }
    case Icon::Next: {
        QPainterPath chevron;
        chevron.moveTo(c.x() - 4, c.y() - 7);
        chevron.lineTo(c.x() + 4, c.y());
        chevron.lineTo(c.x() - 4, c.y() + 7);
        painter.drawPath(chevron);
        break;
    }
    case Icon::ZoomIn:
    case Icon::ZoomOut: {
        painter.drawEllipse(QPointF(c.x() - 2, c.y() - 2), 6.5, 6.5);
        painter.drawLine(QPointF(c.x() + 3, c.y() + 3), QPointF(c.x() + 8, c.y() + 8));
        painter.drawLine(QPointF(c.x() - 5, c.y() - 2), QPointF(c.x() + 1, c.y() - 2));
        if (m_icon == Icon::ZoomIn)
            painter.drawLine(QPointF(c.x() - 2, c.y() - 5), QPointF(c.x() - 2, c.y() + 1));
        break;
    }
    case Icon::Fit: {
        // Four corner brackets.
        const qreal l = r.left() + 1, t = r.top() + 1, rr = r.right() - 1, b = r.bottom() - 1;
        const qreal arm = 6;
        painter.drawLine(QPointF(l, t + arm), QPointF(l, t));
        painter.drawLine(QPointF(l, t), QPointF(l + arm, t));
        painter.drawLine(QPointF(rr - arm, t), QPointF(rr, t));
        painter.drawLine(QPointF(rr, t), QPointF(rr, t + arm));
        painter.drawLine(QPointF(rr, b - arm), QPointF(rr, b));
        painter.drawLine(QPointF(rr, b), QPointF(rr - arm, b));
        painter.drawLine(QPointF(l + arm, b), QPointF(l, b));
        painter.drawLine(QPointF(l, b), QPointF(l, b - arm));
        break;
    }
    case Icon::RotateLeft:
    case Icon::RotateRight: {
        const bool left = m_icon == Icon::RotateLeft;
        QRectF arc = r.adjusted(2, 2, -2, -2);
        // Qt angles are 1/16 degree, counter-clockwise from 3 o'clock.
        if (left)
            painter.drawArc(arc, 60 * 16, 290 * 16);
        else
            painter.drawArc(arc, 120 * 16, -290 * 16);
        QPainterPath head;
        if (left) {
            head.moveTo(c.x() - 1, r.top());
            head.lineTo(c.x() - 6, r.top() + 1);
            head.lineTo(c.x() - 3, r.top() + 6);
        } else {
            head.moveTo(c.x() + 1, r.top());
            head.lineTo(c.x() + 6, r.top() + 1);
            head.lineTo(c.x() + 3, r.top() + 6);
        }
        painter.drawPath(head);
        break;
    }
    case Icon::Flip: {
        painter.drawLine(QPointF(c.x(), r.top() + 1), QPointF(c.x(), r.bottom() - 1));
        QPainterPath left;
        left.moveTo(c.x() - 3, r.top() + 4);
        left.lineTo(c.x() - 9, c.y());
        left.lineTo(c.x() - 3, r.bottom() - 4);
        left.closeSubpath();
        painter.setBrush(ink);
        painter.drawPath(left);
        painter.setBrush(Qt::NoBrush);
        QPainterPath right;
        right.moveTo(c.x() + 3, r.top() + 4);
        right.lineTo(c.x() + 9, c.y());
        right.lineTo(c.x() + 3, r.bottom() - 4);
        right.closeSubpath();
        painter.drawPath(right);
        break;
    }
    case Icon::Fullscreen: {
        const qreal l = r.left() + 1, t = r.top() + 1, rr = r.right() - 1, b = r.bottom() - 1;
        const qreal arm = 6;
        painter.drawLine(QPointF(l, t + arm), QPointF(l, t));
        painter.drawLine(QPointF(l, t), QPointF(l + arm, t));
        painter.drawLine(QPointF(rr - arm, t), QPointF(rr, t));
        painter.drawLine(QPointF(rr, t), QPointF(rr, t + arm));
        painter.drawLine(QPointF(rr, b - arm), QPointF(rr, b));
        painter.drawLine(QPointF(rr, b), QPointF(rr - arm, b));
        painter.drawLine(QPointF(l + arm, b), QPointF(l, b));
        painter.drawLine(QPointF(l, b), QPointF(l, b - arm));
        painter.setBrush(ink);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(c, 1.8, 1.8);
        break;
    }
    case Icon::Play: {
        QPainterPath triangle;
        triangle.moveTo(c.x() - 5, c.y() - 7);
        triangle.lineTo(c.x() + 7, c.y());
        triangle.lineTo(c.x() - 5, c.y() + 7);
        triangle.closeSubpath();
        painter.setBrush(ink);
        painter.drawPath(triangle);
        break;
    }
    case Icon::Pause: {
        painter.setBrush(ink);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(QRectF(c.x() - 6, c.y() - 7, 4.5, 14), 1.5, 1.5);
        painter.drawRoundedRect(QRectF(c.x() + 1.5, c.y() - 7, 4.5, 14), 1.5, 1.5);
        break;
    }
    case Icon::Info: {
        painter.drawEllipse(c, 8.5, 8.5);
        painter.setBrush(ink);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPointF(c.x(), c.y() - 4.5), 1.6, 1.6);
        painter.drawRoundedRect(QRectF(c.x() - 1.2, c.y() - 1, 2.4, 6.5), 1.2, 1.2);
        break;
    }
    case Icon::Filmstrip: {
        painter.drawRoundedRect(r.adjusted(0, 3, 0, -3), 3, 3);
        for (int i = 0; i < 3; ++i) {
            const qreal x = r.left() + 3 + i * 5.5;
            painter.drawLine(QPointF(x, r.top() + 3), QPointF(x, r.bottom() - 3));
        }
        break;
    }
    case Icon::Settings: {
        // Gear: eight short thick teeth around a ring with a hub hole —
        // reads as a gear at toolbar size, not a sun.
        painter.save();
        QPen toothPen(ink, 3.2, Qt::SolidLine, Qt::RoundCap);
        painter.setPen(toothPen);
        for (int i = 0; i < 8; ++i) {
            const qreal angle = i * 3.141592653589793 / 4.0;
            const QPointF inner(c.x() + 5.4 * qCos(angle), c.y() + 5.4 * qSin(angle));
            const QPointF outer(c.x() + 8.2 * qCos(angle), c.y() + 8.2 * qSin(angle));
            painter.drawLine(inner, outer);
        }
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(c, 5.8, 5.8);
        painter.setBrush(ink);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(c, 2.1, 2.1);
        painter.restore();
        break;
    }
    case Icon::Trash: {
        painter.drawLine(QPointF(r.left() + 2, r.top() + 5), QPointF(r.right() - 2, r.top() + 5));
        painter.drawLine(QPointF(c.x() - 3, r.top() + 5), QPointF(c.x() - 3, r.top() + 2));
        painter.drawLine(QPointF(c.x() - 3, r.top() + 2), QPointF(c.x() + 3, r.top() + 2));
        painter.drawLine(QPointF(c.x() + 3, r.top() + 2), QPointF(c.x() + 3, r.top() + 5));
        QPainterPath bin;
        bin.moveTo(r.left() + 4, r.top() + 5);
        bin.lineTo(r.left() + 5.5, r.bottom() - 1);
        bin.lineTo(r.right() - 5.5, r.bottom() - 1);
        bin.lineTo(r.right() - 4, r.top() + 5);
        painter.drawPath(bin);
        painter.drawLine(QPointF(c.x() - 3, r.top() + 9), QPointF(c.x() - 2.6, r.bottom() - 4));
        painter.drawLine(QPointF(c.x() + 3, r.top() + 9), QPointF(c.x() + 2.6, r.bottom() - 4));
        break;
    }
    case Icon::Copy: {
        painter.drawRoundedRect(QRectF(r.left() + 6, r.top() + 2, 12, 14), 2.5, 2.5);
        QPainterPath back;
        back.moveTo(r.left() + 6, r.top() + 6);
        back.lineTo(r.left() + 3.5, r.top() + 6);
        back.lineTo(r.left() + 3.5, r.bottom() - 1.5);
        back.lineTo(r.left() + 14, r.bottom() - 1.5);
        painter.drawPath(back);
        break;
    }
    case Icon::Close: {
        painter.drawLine(QPointF(c.x() - 6, c.y() - 6), QPointF(c.x() + 6, c.y() + 6));
        painter.drawLine(QPointF(c.x() + 6, c.y() - 6), QPointF(c.x() - 6, c.y() + 6));
        break;
    }
    }
}
