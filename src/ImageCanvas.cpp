#include "ImageCanvas.h"

#include "Theme.h"
#include "ViewMath.h"

#include <QDateTime>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QImageReader>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QUrl>
#include <QWheelEvent>


namespace {
// Qt 6 renamed localPos() to position() on mouse events.
QPointF eventPosition(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->position();
#else
    return event->localPos();
#endif
}

QPointF eventPosition(const QWheelEvent *event)
{
    return event->position();
}
} // namespace

ImageCanvas::ImageCanvas(QWidget *parent)
    : QWidget(parent)
    , m_palette(theme::palette(QStringLiteral("amber"), true))
{
    // One reused transition animation. The old code created a new one per
    // photo with DeleteWhenStopped and kept the pointer, so rapid
    // prev/next called stop() on freed memory — a crash/glitch source.
    m_transitionAnimation = new QPropertyAnimation(this, "transition", this);
    m_transitionAnimation->setDuration(240);
    m_transitionAnimation->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_transitionAnimation, &QPropertyAnimation::finished, this, [this] {
        m_previous = QPixmap();
        update();
    });
    setAcceptDrops(true);
    setMouseTracking(true);
    setMinimumSize(320, 240);
}

bool ImageCanvas::showImage(const QString &path, int direction, bool animate, QString *error)
{
    QImageReader reader(path);
    reader.setAutoTransform(true); // honour EXIF orientation
    // A corrupt or hostile file must fail with a message, not try to
    // allocate gigabytes and take the app down with it.
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    reader.setAllocationLimit(512);
#endif
    const QSize declared = reader.size();
    if (declared.isValid()
        && (declared.width() > 60000 || declared.height() > 60000
            || qint64(declared.width()) * declared.height() > 250000000LL)) {
        if (error)
            *error = tr("This image is too large to display safely (%1 × %2).")
                         .arg(declared.width())
                         .arg(declared.height());
        return false;
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        if (error)
            *error = reader.errorString();
        return false;
    }
    m_errorMessage.clear();

    if (animate && hasImage() && direction != 0)
        m_previous = m_pixmap;
    else
        m_previous = QPixmap();

    delete m_movie;
    m_movie = nullptr;
    m_path = path;
    m_pixmap = QPixmap::fromImage(image);
    m_rotation = 0;
    m_flipped = false;
    m_fitMode = true;
    m_pan = QPointF();

    // Animated GIFs (and any other multi-frame format Qt can play).
    if (reader.supportsAnimation() && reader.imageCount() > 1) {
        m_movie = new QMovie(path, QByteArray(), this);
        if (m_movie->isValid()) {
            QMovie *movie = m_movie;
            connect(movie, &QMovie::frameChanged, this, [this, movie](int) {
                if (movie != m_movie)
                    return; // a newer photo already replaced this GIF
                const QPixmap frame = movie->currentPixmap();
                if (!frame.isNull()) {
                    m_pixmap = frame;
                    update();
                }
            });
            m_movie->start();
        } else {
            delete m_movie;
            m_movie = nullptr;
        }
    }

    if (!m_previous.isNull()) {
        m_transitionDirection = direction;
        m_transition = 0.0;
        m_transitionAnimation->stop();
        m_transitionAnimation->setStartValue(0.0);
        m_transitionAnimation->setEndValue(1.0);
        m_transitionAnimation->start();
    } else {
        m_transition = 1.0;
    }

    emit zoomChanged();
    update();
    return true;
}

void ImageCanvas::clearImage()
{
    delete m_movie;
    m_movie = nullptr;
    m_transitionAnimation->stop();
    m_transition = 1.0;
    m_pixmap = QPixmap();
    m_previous = QPixmap();
    m_path.clear();
    m_errorMessage.clear();
    update();
}

bool ImageCanvas::animationPlaying() const
{
    return m_movie && m_movie->state() == QMovie::Running;
}

void ImageCanvas::toggleAnimationPlayback()
{
    if (!m_movie)
        return;
    if (m_movie->state() == QMovie::Running)
        m_movie->setPaused(true);
    else
        m_movie->setPaused(false);
}

void ImageCanvas::setBackgroundMode(CanvasBackground mode,
                                    const theme::Palette &palette)
{
    m_background = mode;
    m_palette = palette;
    update();
}

void ImageCanvas::showError(const QString &message)
{
    // Corrupt file: a clear in-canvas message, never a modal dialog that
    // stacks up while arrowing through a folder with a bad file in it.
    m_transitionAnimation->stop();
    m_transition = 1.0;
    delete m_movie;
    m_movie = nullptr;
    m_pixmap = QPixmap();
    m_previous = QPixmap();
    m_errorMessage = message;
    emit zoomChanged();
    update();
}

double ImageCanvas::effectiveScale() const
{
    if (!hasImage())
        return 1.0;
    if (m_fitMode) {
        // Leave a small breathing margin around the photo, like a mat.
        const QSize viewport(qMax(1, width() - 32), qMax(1, height() - 32));
        return viewmath::fitScale(m_pixmap.size(), viewport, m_rotation);
    }
    return m_manualScale;
}

double ImageCanvas::scalePercent() const
{
    return effectiveScale() * 100.0;
}

void ImageCanvas::setManualScale(double scale, const QPointF &anchor)
{
    const double oldScale = effectiveScale();
    const double newScale = viewmath::clampScale(scale);
    // Keep the image point under the anchor fixed while zooming.
    const QPointF center(width() / 2.0, height() / 2.0);
    if (oldScale > 0) {
        const QPointF imagePoint = (anchor - center - m_pan) / oldScale;
        m_pan = anchor - center - imagePoint * newScale;
    }
    m_manualScale = newScale;
    m_fitMode = false;
    clampPan();
    emit zoomChanged();
    update();
}

void ImageCanvas::zoomIn()
{
    if (hasImage())
        setManualScale(effectiveScale() * 1.25, QPointF(width() / 2.0, height() / 2.0));
}

void ImageCanvas::zoomOut()
{
    if (hasImage())
        setManualScale(effectiveScale() / 1.25, QPointF(width() / 2.0, height() / 2.0));
}

void ImageCanvas::zoomFit()
{
    m_fitMode = true;
    m_pan = QPointF();
    emit zoomChanged();
    update();
}

void ImageCanvas::zoomActualSize()
{
    if (hasImage())
        setManualScale(1.0, QPointF(width() / 2.0, height() / 2.0));
}

void ImageCanvas::rotateBy(int degrees)
{
    m_rotation = ((m_rotation + degrees) % 360 + 360) % 360;
    m_pan = QPointF();
    emit zoomChanged();
    update();
}

void ImageCanvas::flipHorizontal()
{
    m_flipped = !m_flipped;
    update();
}

void ImageCanvas::setTransition(qreal value)
{
    m_transition = value;
    update();
}

void ImageCanvas::clampPan()
{
    if (!hasImage())
        return;
    const double scale = effectiveScale();
    QSize shown = m_pixmap.size();
    if (m_rotation % 180 != 0)
        shown.transpose();
    const double overflowX = qMax(0.0, (shown.width() * scale - width()) / 2.0);
    const double overflowY = qMax(0.0, (shown.height() * scale - height()) / 2.0);
    m_pan.setX(qBound(-overflowX, m_pan.x(), overflowX));
    m_pan.setY(qBound(-overflowY, m_pan.y(), overflowY));
}

void ImageCanvas::drawImage(QPainter &painter, const QPixmap &pixmap, qreal opacity,
                            qreal slideOffset) const
{
    if (pixmap.isNull())
        return;
    const double scale = (pixmap.cacheKey() == m_pixmap.cacheKey())
        ? effectiveScale()
        : viewmath::fitScale(pixmap.size(), QSize(qMax(1, width() - 32), qMax(1, height() - 32)),
                             0);
    painter.save();
    painter.setOpacity(opacity);
    painter.translate(width() / 2.0 + slideOffset, height() / 2.0);
    if (pixmap.cacheKey() == m_pixmap.cacheKey()) {
        painter.translate(m_pan);
        painter.rotate(m_rotation);
        if (m_flipped)
            painter.scale(-1, 1);
    }
    painter.scale(scale, scale);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, scale < 1.0);
    painter.drawPixmap(QPointF(-pixmap.width() / 2.0, -pixmap.height() / 2.0), pixmap);
    painter.restore();
}

void ImageCanvas::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    if (m_background == CanvasBackground::Checkerboard) {
        // Transparency checkerboard, so alpha in PNG/WebP is visible.
        const int cell = 14;
        for (int y = 0; y < height(); y += cell) {
            for (int x = 0; x < width(); x += cell) {
                const bool light = ((x / cell) + (y / cell)) % 2 == 0;
                painter.fillRect(x, y, cell, cell,
                                 light ? QColor(0xd8, 0xdb, 0xe0) : QColor(0xa9, 0xad, 0xb5));
            }
        }
    } else {
        painter.fillRect(rect(), theme::canvasColor(m_background, m_palette));
    }

    if (!hasImage()) {
        if (!m_errorMessage.isEmpty()) {
            painter.setPen(m_palette.dark ? QColor(0xec, 0xee, 0xf1)
                                          : QColor(0x22, 0x26, 0x2d));
            QFont font = painter.font();
            font.setPixelSize(15);
            painter.setFont(font);
            painter.drawText(rect().adjusted(40, 40, -40, -40),
                             Qt::AlignCenter | Qt::TextWordWrap, m_errorMessage);
        }
        return;
    }

    // Soft shadow under the photo lifts it off the canvas.
    if (m_transition >= 1.0) {
        const double scale = effectiveScale();
        QSize shown = m_pixmap.size();
        if (m_rotation % 180 != 0)
            shown.transpose();
        const QRectF photoRect(width() / 2.0 + m_pan.x() - shown.width() * scale / 2.0,
                               height() / 2.0 + m_pan.y() - shown.height() * scale / 2.0,
                               shown.width() * scale, shown.height() * scale);
        if (photoRect.width() < width() && photoRect.height() < height()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, 70));
            painter.drawRoundedRect(photoRect.adjusted(-1, 5, 1, 9), 6, 6);
        }
    }

    if (!m_previous.isNull() && m_transition < 1.0) {
        const qreal slide = width() * 0.06;
        drawImage(painter, m_previous, 1.0 - m_transition,
                  -m_transitionDirection * slide * m_transition);
        drawImage(painter, m_pixmap, m_transition,
                  m_transitionDirection * slide * (1.0 - m_transition));
    } else {
        drawImage(painter, m_pixmap, 1.0, 0.0);
    }
}

void ImageCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && hasImage()) {
        m_dragging = true;
        m_dragStart = eventPosition(event);
        m_panStart = m_pan;
        const bool zoomed = !m_fitMode && effectiveScale() > viewmath::fitScale(
            m_pixmap.size(), QSize(width(), height()), m_rotation);
        setCursor(zoomed ? Qt::ClosedHandCursor : Qt::ArrowCursor);
    }
    QWidget::mousePressEvent(event);
}

void ImageCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && hasImage() && !m_fitMode) {
        m_pan = m_panStart + (eventPosition(event) - m_dragStart);
        clampPan();
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void ImageCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        const QPointF delta = eventPosition(event) - m_dragStart;
        // A horizontal swipe in fit mode steps through the folder.
        if (m_fitMode && qAbs(delta.x()) > 70 && qAbs(delta.x()) > qAbs(delta.y()) * 1.6)
            emit navigateRequested(delta.x() < 0 ? 1 : -1);
    }
    m_dragging = false;
    setCursor(Qt::ArrowCursor);
    QWidget::mouseReleaseEvent(event);
}

void ImageCanvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (hasImage()) {
        if (m_fitMode)
            setManualScale(qMax(1.0, effectiveScale() * 2.0), eventPosition(event));
        else
            zoomFit();
    }
    QWidget::mouseDoubleClickEvent(event);
}

void ImageCanvas::wheelEvent(QWheelEvent *event)
{
    if (!hasImage())
        return;
    const bool zoom = m_wheelZooms || (event->modifiers() & Qt::ControlModifier);
    const int steps = event->angleDelta().y();
    if (steps == 0)
        return;
    if (zoom) {
        const double factor = steps > 0 ? 1.12 : 1.0 / 1.12;
        setManualScale(effectiveScale() * factor, eventPosition(event));
    } else {
        // One photo per wheel notch, with a small cooldown for trackpads.
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastWheelStepMs > 180) {
            m_lastWheelStepMs = now;
            emit navigateRequested(steps < 0 ? 1 : -1);
        }
    }
    event->accept();
}

void ImageCanvas::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void ImageCanvas::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    if (!paths.isEmpty()) {
        emit filesDropped(paths);
        event->acceptProposedAction();
    }
}

void ImageCanvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    clampPan();
    emit zoomChanged();
}
