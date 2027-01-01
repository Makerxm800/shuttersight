#pragma once

#include "Settings.h"
#include "Theme.h"

#include <QMovie>
#include <QPixmap>
#include <QPointF>
#include <QWidget>

class QPropertyAnimation;
class QWheelEvent;

// The viewing surface: one image, centered, with fit/zoom/pan, rotation,
// animated transitions between photos, swipe + wheel navigation, and
// animated-GIF playback.
class ImageCanvas : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal transition READ transition WRITE setTransition)

public:
    explicit ImageCanvas(QWidget *parent = nullptr);

    // Load and show `path`. `direction` (-1/0/+1) picks the slide direction
    // of the transition. Returns false and fills `error` when the file
    // cannot be decoded.
    bool showImage(const QString &path, int direction, bool animate, QString *error);
    void clearImage();

    bool hasImage() const { return !m_pixmap.isNull(); }
    QSize imageSize() const { return m_pixmap.size(); }
    QPixmap currentPixmap() const { return m_pixmap; }
    bool isAnimated() const { return m_movie != nullptr; }
    bool animationPlaying() const;

    void setBackgroundMode(CanvasBackground mode, const theme::Palette &palette);
    void showError(const QString &message); // corrupt/unreadable file state
    void setWheelZooms(bool wheelZooms) { m_wheelZooms = wheelZooms; }

    void zoomIn();
    void zoomOut();
    void zoomFit();
    void zoomActualSize();
    bool isFitMode() const { return m_fitMode; }
    double scalePercent() const;

    void rotateBy(int degrees);
    void flipHorizontal();
    void toggleAnimationPlayback();

    qreal transition() const { return m_transition; }
    void setTransition(qreal value);

signals:
    void navigateRequested(int delta);
    void zoomChanged();
    void filesDropped(const QStringList &paths);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    double effectiveScale() const;
    void setManualScale(double scale, const QPointF &anchor);
    void clampPan();
    void drawImage(QPainter &painter, const QPixmap &pixmap, qreal opacity,
                   qreal slideOffset) const;

    QPixmap m_pixmap;
    QPixmap m_previous;
    QMovie *m_movie = nullptr;
    QString m_path;

    bool m_fitMode = true;
    double m_manualScale = 1.0;
    int m_rotation = 0;
    bool m_flipped = false;
    QPointF m_pan;

    CanvasBackground m_background = CanvasBackground::Dark;
    theme::Palette m_palette;
    QString m_errorMessage;
    bool m_wheelZooms = true;

    qreal m_transition = 1.0;
    int m_transitionDirection = 0;
    QPropertyAnimation *m_transitionAnimation = nullptr;

    bool m_dragging = false;
    QPointF m_dragStart;
    QPointF m_panStart;
    qint64 m_lastWheelStepMs = 0;
};
