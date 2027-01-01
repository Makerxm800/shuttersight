#pragma once

#include "Theme.h"

#include <QPushButton>

class QPropertyAnimation;

// Toolbar button with a hand-drawn vector icon (no icon font, no external
// assets) and a smooth animated hover/press highlight. The settings gear
// is the small circular button his other apps use; every X/close button
// is a clean still × that hovers red — no spin, morph or bounce on it.
class IconButton : public QPushButton
{
    Q_OBJECT
    Q_PROPERTY(qreal hover READ hover WRITE setHover)
    Q_PROPERTY(qreal press READ press WRITE setPress)

public:
    enum class Icon {
        OpenImage,
        OpenFolder,
        Previous,
        Next,
        ZoomIn,
        ZoomOut,
        Fit,
        RotateLeft,
        RotateRight,
        Flip,
        Fullscreen,
        Play,
        Pause,
        Info,
        Filmstrip,
        Settings,
        Trash,
        Copy,
        Close
    };

    explicit IconButton(Icon icon, QWidget *parent = nullptr);

    void setIconKind(Icon icon);
    Icon iconKind() const { return m_icon; }
    void setPaletteColors(const theme::Palette &palette);
    void setCircular(bool circular); // the round gear button
    void setAnimationsEnabled(bool enabled) { m_animations = enabled; }

    qreal hover() const { return m_hover; }
    void setHover(qreal value);
    qreal press() const { return m_press; }
    void setPress(qreal value);

protected:
    void paintEvent(QPaintEvent *event) override;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent *event) override;
#else
    void enterEvent(QEvent *event) override;
#endif
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void animateTo(bool hoverProperty, qreal target);

    Icon m_icon;
    theme::Palette m_palette;
    bool m_circular = false;
    bool m_animations = true;
    qreal m_hover = 0.0;
    qreal m_press = 0.0;
    // One reused animation per property: creating a fresh animation on
    // every enter/leave/press let several fight over the same property
    // (visible flicker) and leak until stopped.
    QPropertyAnimation *m_hoverAnimation = nullptr;
    QPropertyAnimation *m_pressAnimation = nullptr;
};
