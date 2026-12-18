#pragma once

#include <QPushButton>

// Toolbar button with a hand-drawn vector icon (no icon font, no external
// assets) and a smooth animated hover/press highlight.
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
    void setDarkTheme(bool dark);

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
    void animateTo(const char *property, qreal target);

    Icon m_icon;
    bool m_dark = true;
    qreal m_hover = 0.0;
    qreal m_press = 0.0;
};
