#include "SettingsDialog.h"

#include "IconButton.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

// Animated toggle switch, visible in both themes: accent track when on,
// themed border + muted track when off, knob slides smoothly.
class ToggleSwitch : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal knob READ knob WRITE setKnob)

public:
    explicit ToggleSwitch(QWidget *parent = nullptr)
        : QAbstractButton(parent)
    {
        setCheckable(true);
        setFixedSize(48, 27);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        m_animation = new QPropertyAnimation(this, "knob", this);
        m_animation->setDuration(170);
        m_animation->setEasingCurve(QEasingCurve::OutCubic);
        connect(this, &QAbstractButton::toggled, this, [this](bool on) {
            m_animation->stop();
            m_animation->setStartValue(m_knob);
            m_animation->setEndValue(on ? 1.0 : 0.0);
            m_animation->start();
        });
    }

    void setPaletteColors(const theme::Palette &palette)
    {
        m_palette = palette;
        update();
    }
    void snapToState() { m_knob = isChecked() ? 1.0 : 0.0; update(); }
    qreal knob() const { return m_knob; }
    void setKnob(qreal value) { m_knob = value; update(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF track = rect().adjusted(1, 1, -1, -1);
        QColor fill = m_palette.hover;
        if (m_knob > 0.001) {
            fill = QColor(
                qRound(fill.red() + (m_palette.accent.red() - fill.red()) * m_knob),
                qRound(fill.green() + (m_palette.accent.green() - fill.green()) * m_knob),
                qRound(fill.blue() + (m_palette.accent.blue() - fill.blue()) * m_knob));
        }
        painter.setPen(QPen(m_knob > 0.5 ? m_palette.accent : m_palette.border, 1.2));
        painter.setBrush(fill);
        painter.drawRoundedRect(track, track.height() / 2, track.height() / 2);
        const qreal d = track.height() - 6;
        const qreal x = track.left() + 3 + m_knob * (track.width() - d - 6);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_knob > 0.5 ? m_palette.accentText
                                      : (m_palette.dark ? QColor(0xec, 0xee, 0xf1)
                                                        : QColor(0xff, 0xff, 0xff)));
        painter.drawEllipse(QRectF(x, track.top() + 3, d, d));
        if (hasFocus()) {
            painter.setPen(QPen(m_palette.accent, 1.6));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1),
                                    rect().height() / 2, rect().height() / 2);
        }
    }

private:
    theme::Palette m_palette = theme::palette(QStringLiteral("amber"), true);
    qreal m_knob = 0.0;
    QPropertyAnimation *m_animation = nullptr;
};

namespace {
QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("section"));
    return label;
}

QHBoxLayout *toggleRow(const QString &text, ToggleSwitch *toggle, QWidget *parent)
{
    auto *row = new QHBoxLayout;
    row->setSpacing(12);
    auto *label = new QLabel(text, parent);
    label->setWordWrap(true);
    row->addWidget(label, 1);
    row->addWidget(toggle);
    return row;
}

QPixmap swatchPixmap(const QColor &color)
{
    QPixmap pixmap(28, 28);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(QRectF(4, 4, 20, 20));
    return pixmap;
}
} // namespace

SettingsPopup::SettingsPopup(QWidget *parent)
    : QWidget(parent)
    , m_palette(theme::palette(QStringLiteral("amber"), true))
{
    setFocusPolicy(Qt::StrongFocus);
    if (parent)
        parent->installEventFilter(this);
    buildUi();
    hide();
}

void SettingsPopup::buildUi()
{
    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("settingscard"));

    auto *scroll = new QScrollArea(m_card);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget(scroll);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(22, 18, 22, 20);
    layout->setSpacing(14);

    // Header with clean X (red hover, still — no spin/morph).
    auto *header = new QHBoxLayout;
    auto *title = new QLabel(tr("Settings"), content);
    title->setObjectName(QStringLiteral("bigtitle"));
    auto *closeButton = new IconButton(IconButton::Icon::Close, content);
    closeButton->setFixedSize(38, 38);
    closeButton->setToolTip(tr("Close settings (Esc)"));
    closeButton->setObjectName(QStringLiteral("settingsClose"));
    connect(closeButton, &QPushButton::clicked, this, &SettingsPopup::hidePopup);
    header->addWidget(title, 1);
    header->addWidget(closeButton);
    layout->addLayout(header);

    // --- Appearance: Dark / Light / Device first -------------------------
    layout->addWidget(sectionLabel(tr("Appearance"), content));
    auto *modeRow = new QHBoxLayout;
    modeRow->setSpacing(8);
    auto *modeGroup = new QButtonGroup(this);
    modeGroup->setExclusive(true);
    const QStringList modeNames = {tr("Dark"), tr("Light"), tr("Device")};
    for (int i = 0; i < 3; ++i) {
        auto *button = new QPushButton(modeNames.at(i), content);
        button->setObjectName(QStringLiteral("segment"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        modeGroup->addButton(button, i);
        m_modeButtons[i] = button;
        modeRow->addWidget(button, 1);
        connect(button, &QPushButton::clicked, this, [this, i] {
            if (m_syncing)
                return;
            m_settings.theme = i == 0 ? ThemeMode::Dark
                               : i == 1 ? ThemeMode::Light
                                        : ThemeMode::System;
            emitChanged();
        });
    }
    layout->addLayout(modeRow);

    // --- Style · Optional: one unseparated list, exactly one selected ---
    layout->addWidget(sectionLabel(tr("Style · Optional"), content));
    auto *styleGrid = new QGridLayout;
    styleGrid->setSpacing(8);
    auto *styleGroup = new QButtonGroup(this);
    styleGroup->setExclusive(true);
    const QVector<theme::StyleDef> defs = theme::styles();
    for (int i = 0; i < defs.size(); ++i) {
        const theme::StyleDef &def = defs.at(i);
        QString label = def.name;
        if (def.isNew)
            label += QStringLiteral("  NEW");
        auto *button = new QPushButton(QIcon(swatchPixmap(def.accent)), label, content);
        button->setObjectName(QStringLiteral("stylecard"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setIconSize(QSize(20, 20));
        const QString id = def.id;
        styleGroup->addButton(button, i);
        m_styleButtons.append(button);
        styleGrid->addWidget(button, i / 3, i % 3);
        connect(button, &QPushButton::clicked, this, [this, id] {
            if (m_syncing)
                return;
            m_settings.styleId = id;
            emitChanged();
        });
    }
    layout->addLayout(styleGrid);

    // --- Viewing ----------------------------------------------------------
    layout->addWidget(sectionLabel(tr("Viewing"), content));
    auto *canvasRow = new QHBoxLayout;
    canvasRow->addWidget(new QLabel(tr("Canvas background"), content), 1);
    m_background = new QComboBox(content);
    m_background->addItems({tr("Dark"), tr("Light"),
                            tr("Checkerboard (transparency)")});
    canvasRow->addWidget(m_background);
    layout->addLayout(canvasRow);
    connect(m_background, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index) {
                if (m_syncing)
                    return;
                m_settings.background = static_cast<CanvasBackground>(index);
                emitChanged();
            });

    auto *wheelRow = new QHBoxLayout;
    wheelRow->addWidget(new QLabel(tr("Mouse wheel"), content), 1);
    m_wheel = new QComboBox(content);
    m_wheel->addItems({tr("Zoom in and out"), tr("Previous / next photo")});
    wheelRow->addWidget(m_wheel);
    layout->addLayout(wheelRow);
    connect(m_wheel, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (m_syncing)
                    return;
                m_settings.wheelZooms = index == 0;
                emitChanged();
            });

    auto *slideshowRow = new QHBoxLayout;
    slideshowRow->addWidget(new QLabel(tr("Slideshow interval"), content), 1);
    m_slideshowSeconds = new QSpinBox(content);
    m_slideshowSeconds->setRange(1, 60);
    m_slideshowSeconds->setSuffix(tr(" seconds"));
    slideshowRow->addWidget(m_slideshowSeconds);
    layout->addLayout(slideshowRow);
    connect(m_slideshowSeconds, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int value) {
                if (m_syncing)
                    return;
                m_settings.slideshowSeconds = value;
                emitChanged();
            });

    m_wrap = new ToggleSwitch(content);
    m_filmstrip = new ToggleSwitch(content);
    m_animations = new ToggleSwitch(content);
    m_rememberWindow = new ToggleSwitch(content);
    layout->addLayout(toggleRow(tr("Wrap around at the first / last photo"),
                                m_wrap, content));
    layout->addLayout(toggleRow(tr("Show the thumbnail filmstrip"),
                                m_filmstrip, content));
    layout->addLayout(toggleRow(tr("Animate photo transitions and buttons"),
                                m_animations, content));
    layout->addLayout(toggleRow(tr("Remember window size and position"),
                                m_rememberWindow, content));
    const auto bindToggle = [this](ToggleSwitch *toggle, bool AppSettings::*field) {
        connect(toggle, &QAbstractButton::toggled, this,
                [this, field](bool on) {
                    if (m_syncing)
                        return;
                    m_settings.*field = on;
                    emitChanged();
                });
    };
    bindToggle(m_wrap, &AppSettings::wrapNavigation);
    bindToggle(m_filmstrip, &AppSettings::showFilmstrip);
    bindToggle(m_animations, &AppSettings::animations);
    bindToggle(m_rememberWindow, &AppSettings::rememberWindow);

    // --- Updates ------------------------------------------------------------
    layout->addWidget(sectionLabel(tr("Updates"), content));
    m_autoCheckUpdates = new ToggleSwitch(content);
    layout->addLayout(toggleRow(tr("Check for updates when ShutterSight starts"),
                                m_autoCheckUpdates, content));
    bindToggle(m_autoCheckUpdates, &AppSettings::autoCheckUpdates);

    m_updateStatus = new QLabel(
        tr("Version %1. Checking asks GitHub for the latest release. If a "
           "newer version exists, ShutterSight downloads the exact build "
           "for this computer, verifies it, updates this copy in place "
           "and restarts — your settings stay.")
            .arg(QCoreApplication::applicationVersion()),
        content);
    m_updateStatus->setObjectName(QStringLiteral("muted"));
    m_updateStatus->setWordWrap(true);
    layout->addWidget(m_updateStatus);

    m_progress = new QProgressBar(content);
    m_progress->setRange(0, 100);
    m_progress->hide();
    layout->addWidget(m_progress);

    auto *updateRow = new QHBoxLayout;
    updateRow->setSpacing(10);
    m_checkButton = new QPushButton(tr("Check for updates"), content);
    m_installButton = new QPushButton(tr("Download and install"), content);
    m_installButton->setObjectName(QStringLiteral("primary"));
    m_installButton->hide();
    updateRow->addWidget(m_checkButton);
    updateRow->addWidget(m_installButton);
    updateRow->addStretch(1);
    layout->addLayout(updateRow);
    connect(m_checkButton, &QPushButton::clicked, this,
            &SettingsPopup::checkUpdatesRequested);
    connect(m_installButton, &QPushButton::clicked, this,
            &SettingsPopup::installUpdateRequested);

    auto *privacy = new QLabel(
        tr("ShutterSight has no accounts, no ads and no tracking — your "
           "photos never leave this device. The only network use is the "
           "update check above. Typeface: Shutter Sans, drawn from "
           "scratch for ShutterSight."),
        content);
    privacy->setObjectName(QStringLiteral("muted"));
    privacy->setWordWrap(true);
    layout->addWidget(privacy);
    layout->addStretch(1);

    scroll->setWidget(content);
    auto *cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->addWidget(scroll);
}

void SettingsPopup::emitChanged()
{
    emit settingsChanged(m_settings);
}

void SettingsPopup::setSettings(const AppSettings &settings,
                                const theme::Palette &palette)
{
    m_settings = settings;
    m_palette = palette;
    syncControls();
    refreshPalette(palette);
}

void SettingsPopup::refreshPalette(const theme::Palette &palette)
{
    m_palette = palette;
    for (ToggleSwitch *toggle :
         {m_wrap, m_filmstrip, m_animations, m_rememberWindow, m_autoCheckUpdates}) {
        if (toggle)
            toggle->setPaletteColors(palette);
    }
    if (auto *closeButton = findChild<IconButton *>(QStringLiteral("settingsClose")))
        closeButton->setPaletteColors(palette);
    update();
}

void SettingsPopup::syncControls()
{
    m_syncing = true;
    const int modeIndex = m_settings.theme == ThemeMode::Dark ? 0
                          : m_settings.theme == ThemeMode::Light ? 1 : 2;
    for (int i = 0; i < 3; ++i)
        m_modeButtons[i]->setChecked(i == modeIndex); // exactly one mode
    const QVector<theme::StyleDef> defs = theme::styles();
    for (int i = 0; i < m_styleButtons.size() && i < defs.size(); ++i)
        m_styleButtons.at(i)->setChecked(defs.at(i).id == m_settings.styleId);
    m_background->setCurrentIndex(static_cast<int>(m_settings.background));
    m_wheel->setCurrentIndex(m_settings.wheelZooms ? 0 : 1);
    m_slideshowSeconds->setValue(m_settings.slideshowSeconds);
    m_wrap->setChecked(m_settings.wrapNavigation);
    m_filmstrip->setChecked(m_settings.showFilmstrip);
    m_animations->setChecked(m_settings.animations);
    m_rememberWindow->setChecked(m_settings.rememberWindow);
    m_autoCheckUpdates->setChecked(m_settings.autoCheckUpdates);
    for (ToggleSwitch *toggle :
         {m_wrap, m_filmstrip, m_animations, m_rememberWindow, m_autoCheckUpdates})
        toggle->snapToState();
    m_syncing = false;
}

void SettingsPopup::layoutCard()
{
    if (!parentWidget())
        return;
    setGeometry(parentWidget()->rect());
    const int cardWidth = qMin(620, qMax(360, width() - 48));
    const int cardHeight = qMin(760, qMax(420, height() - 48));
    m_card->setGeometry((width() - cardWidth) / 2, (height() - cardHeight) / 2,
                        cardWidth, cardHeight);
}

void SettingsPopup::showPopup()
{
    layoutCard();
    show();
    raise();
    setFocus();
    if (m_settings.animations) {
        auto *effect = new QGraphicsOpacityEffect(m_card);
        m_card->setGraphicsEffect(effect);
        auto *fade = new QPropertyAnimation(effect, "opacity", this);
        fade->setDuration(170);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutCubic);
        connect(fade, &QPropertyAnimation::finished, this, [this] {
            m_card->setGraphicsEffect(nullptr);
        });
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void SettingsPopup::hidePopup()
{
    if (!isVisible())
        return;
    hide();
    emit closed();
}

void SettingsPopup::setUpdateStatus(const QString &text, bool busy,
                                    bool canInstall, const QString &installLabel)
{
    m_updateStatus->setText(text);
    m_checkButton->setEnabled(!busy);
    m_installButton->setVisible(canInstall);
    m_installButton->setEnabled(!busy);
    if (!installLabel.isEmpty())
        m_installButton->setText(installLabel);
    if (!busy)
        m_progress->hide();
}

void SettingsPopup::setUpdateProgress(qint64 received, qint64 total)
{
    if (total <= 0) {
        m_progress->hide();
        return;
    }
    m_progress->show();
    m_progress->setValue(int(qBound<qint64>(0LL, received * 100 / total, 100LL)));
}

void SettingsPopup::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0, 0, 0, m_palette.dark ? 150 : 110));
}

void SettingsPopup::mousePressEvent(QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint pos = event->position().toPoint();
#else
    const QPoint pos = event->pos();
#endif
    if (!m_card->geometry().contains(pos))
        hidePopup(); // click outside closes
    QWidget::mousePressEvent(event);
}

void SettingsPopup::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        hidePopup();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

bool SettingsPopup::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize)
        layoutCard();
    return QWidget::eventFilter(watched, event);
}

void SettingsPopup::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutCard();
}

#include "SettingsDialog.moc"
