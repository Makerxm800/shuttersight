#include "MainWindow.h"

#include "ImageCanvas.h"
#include "ImageLibrary.h"
#include "SettingsDialog.h"
#include "Theme.h"
#include "UpdateChecker.h"
#include "ViewMath.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPalette>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QThreadPool>
#include <QRunnable>
#include <functional>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QGuiApplication>
#include <QProcess>
#include <QScreen>
#include <QShowEvent>
#include <QFileInfo>
#include <QDir>

namespace {
constexpr int kThumbnailWidth = 132;
constexpr int kThumbnailHeight = 84;

// Runs a std::function on the thread pool (QThreadPool::start with a
// functor only exists in Qt 6; this keeps the Qt 5.15 x86 build working).
// Paints filmstrip thumbnails: image fills the cell, current photo gets an
// amber border. (The default delegate tints the selected icon blue.)
class FilmstripDelegate : public QStyledItemDelegate
{
public:
    explicit FilmstripDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }
    void setAccent(const QColor &accent) { m_accent = accent; }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QRectF cell = option.rect.adjusted(4, 4, -4, -4);
        const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        const QPixmap pixmap = icon.pixmap(QSize(int(cell.width()) * 2,
                                                 int(cell.height()) * 2));
        if (!pixmap.isNull()) {
            QPainterPath clip;
            clip.addRoundedRect(cell, 7, 7);
            painter->setClipPath(clip);
            // Fill the cell, cropping the overflow (cover, not letterbox).
            const QSizeF scaled = QSizeF(pixmap.size()).scaled(cell.size(), Qt::KeepAspectRatioByExpanding);
            const QRectF target(cell.center().x() - scaled.width() / 2,
                                cell.center().y() - scaled.height() / 2,
                                scaled.width(), scaled.height());
            painter->drawPixmap(target, pixmap, QRectF(pixmap.rect()));
            painter->setClipping(false);
        }
        if (option.state & QStyle::State_Selected) {
            painter->setPen(QPen(m_accent, 2.5));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(cell, 7, 7);
        }
        painter->restore();
    }

private:
    QColor m_accent = QColor(0xf5, 0xa6, 0x23);
};

class FunctionTask : public QRunnable
{
public:
    explicit FunctionTask(std::function<void()> fn) : m_fn(std::move(fn)) {}
    void run() override { m_fn(); }

private:
    std::function<void()> m_fn;
};
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_settings(AppSettings::load())
    , m_palette(theme::palette(m_settings.styleId,
                               theme::resolveDark(m_settings.theme)))
{
    setWindowTitle(QStringLiteral("ShutterSight"));
    setAcceptDrops(true);
    setFocusPolicy(Qt::StrongFocus);
    resize(1180, 780);
    setMinimumSize(720, 520);
    restoreWindowGeometry();

    // Gentle, bounded thumbnail decoding: at most 4 workers, whatever
    // the folder size, so opening a huge folder never swamps the PC.
    m_thumbnailPool = new QThreadPool(this);
    m_thumbnailPool->setMaxThreadCount(4);

    m_updateChecker = new UpdateChecker(this);
    connect(m_updateChecker, &UpdateChecker::finished, this,
            &MainWindow::onUpdateCheckFinished);
    connect(m_updateChecker, &UpdateChecker::downloadProgress, this,
            [this](qint64 received, qint64 total) {
                if (m_settingsPopup)
                    m_settingsPopup->setUpdateProgress(received, total);
                if (total > 0)
                    showStatusMessage(tr("Downloading update… %1%")
                                          .arg(received * 100 / total));
            });
    connect(m_updateChecker, &UpdateChecker::downloadFinished, this,
            &MainWindow::installDownloadedUpdate);
    connect(m_updateChecker, &UpdateChecker::downloadFailed, this,
            [this](const QString &message) {
                showStatusMessage(message);
                if (m_settingsPopup)
                    m_settingsPopup->setUpdateStatus(message, false, true,
                                                     tr("Try again"));
            });

    buildUi();
    buildMenus();
    qApp->installEventFilter(this);
    applySettings();
    updateChrome();

    // Opt-in only (Settings, off by default): a quiet startup check that
    // speaks up solely when a newer release actually exists.
    if (m_settings.autoCheckUpdates)
        QTimer::singleShot(1500, this, [this] { checkForUpdates(true); });
}

MainWindow::~MainWindow()
{
    m_alive->store(false);
    if (m_thumbnailPool)
        m_thumbnailPool->waitForDone(2000);
}

void MainWindow::restoreWindowGeometry()
{
    if (!m_settings.rememberWindow)
        return;
    QSettings store;
    const QByteArray geometry =
        store.value(QStringLiteral("windowGeometry")).toByteArray();
    if (geometry.isEmpty() || !restoreGeometry(geometry))
        return; // corrupt saved geometry: keep the sane default size
    // A geometry saved on a bigger/other monitor (or hand-edited) must
    // not open the app off-screen, tiny, or bigger than the screen —
    // that looks exactly like "it opens then closes".
    const QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;
    const QRect available = screen->availableGeometry();
    QSize size = this->size();
    size.setWidth(qBound(720, size.width(), qMax(720, available.width())));
    size.setHeight(qBound(520, size.height(), qMax(520, available.height())));
    resize(size);
    QRect frame = frameGeometry();
    bool onScreen = false;
    for (const QScreen *candidate : QGuiApplication::screens()) {
        if (candidate->availableGeometry().intersects(frame.adjusted(60, 30, -60, -30)))
            onScreen = true;
    }
    if (!onScreen) {
        move(available.center().x() - width() / 2,
             available.center().y() - height() / 2);
    }
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    if (m_firstShow) {
        m_firstShow = false;
        theme::applyWindowFrame(this, m_palette);
    }
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    // Device mode follows the OS live.
    if (event->type() == QEvent::ThemeChange && !m_themeOverridden
        && m_settings.theme == ThemeMode::System)
        applySettings();
#endif
}

void MainWindow::showStatusMessage(const QString &message)
{
    if (m_statusLabel)
        m_statusLabel->setText(message);
}

IconButton *MainWindow::addToolButton(IconButton::Icon icon, const QString &tip,
                                      const QKeySequence &shortcut)
{
    auto *button = new IconButton(icon, this);
    button->setToolTip(shortcut.isEmpty()
                           ? tip
                           : QStringLiteral("%1  (%2)").arg(tip, shortcut.toString()));
    m_allButtons.append(button);
    return button;
}

void MainWindow::buildUi()
{
    // --- Toolbar -----------------------------------------------------------
    auto *toolbar = new QFrame(this);
    m_toolbar = toolbar;
    toolbar->setObjectName(QStringLiteral("toolbar"));
    auto *toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(12, 6, 12, 6);
    toolbarLayout->setSpacing(2);

    auto *openButton = addToolButton(IconButton::Icon::OpenImage, tr("Open image"),
                                     QKeySequence::Open);
    auto *folderButton = addToolButton(IconButton::Icon::OpenFolder, tr("Open folder"));
    m_titleLabel = new QLabel(tr("ShutterSight"), toolbar);
    m_titleLabel->setObjectName(QStringLiteral("title"));
    m_titleLabel->setContentsMargins(10, 0, 10, 0);

    m_prevButton = addToolButton(IconButton::Icon::Previous, tr("Previous photo"),
                                 QKeySequence(Qt::Key_Left));
    m_nextButton = addToolButton(IconButton::Icon::Next, tr("Next photo"),
                                 QKeySequence(Qt::Key_Right));
    m_zoomOutButton = addToolButton(IconButton::Icon::ZoomOut, tr("Zoom out"),
                                    QKeySequence(Qt::Key_Minus));
    m_zoomLabel = new QLabel(QStringLiteral("—"), toolbar);
    m_zoomLabel->setObjectName(QStringLiteral("muted"));
    m_zoomLabel->setFixedWidth(52);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    m_zoomInButton = addToolButton(IconButton::Icon::ZoomIn, tr("Zoom in"),
                                   QKeySequence(Qt::Key_Plus));
    m_fitButton = addToolButton(IconButton::Icon::Fit, tr("Fit to window"),
                                QKeySequence(Qt::Key_0));
    m_rotateLeftButton = addToolButton(IconButton::Icon::RotateLeft, tr("Rotate left"),
                                       QKeySequence(QStringLiteral("Ctrl+L")));
    m_rotateRightButton = addToolButton(IconButton::Icon::RotateRight, tr("Rotate right"),
                                        QKeySequence(QStringLiteral("Ctrl+R")));
    m_flipButton = addToolButton(IconButton::Icon::Flip, tr("Flip horizontally"),
                                 QKeySequence(Qt::Key_H));
    m_slideshowButton = addToolButton(IconButton::Icon::Play, tr("Slideshow"),
                                      QKeySequence(Qt::Key_Space));
    auto *fullscreenButton = addToolButton(IconButton::Icon::Fullscreen, tr("Full screen"),
                                           QKeySequence(Qt::Key_F));
    m_filmstripButton = addToolButton(IconButton::Icon::Filmstrip, tr("Filmstrip"),
                                      QKeySequence(Qt::Key_T));
    m_filmstripButton->setCheckable(true);
    m_infoButton = addToolButton(IconButton::Icon::Info, tr("Photo info"),
                                 QKeySequence(Qt::Key_I));
    m_infoButton->setCheckable(true);
    m_settingsButton = addToolButton(IconButton::Icon::Settings, tr("Settings"));
    m_settingsButton->setCircular(true); // small circular gear, like his other apps
    m_settingsButton->setObjectName(QStringLiteral("settingsGear"));
    auto *settingsButton = m_settingsButton;

    toolbarLayout->addWidget(openButton);
    toolbarLayout->addWidget(folderButton);
    toolbarLayout->addWidget(m_titleLabel, 1);
    toolbarLayout->addWidget(m_prevButton);
    toolbarLayout->addWidget(m_nextButton);
    toolbarLayout->addSpacing(10);
    toolbarLayout->addWidget(m_zoomOutButton);
    toolbarLayout->addWidget(m_zoomLabel);
    toolbarLayout->addWidget(m_zoomInButton);
    toolbarLayout->addWidget(m_fitButton);
    toolbarLayout->addSpacing(10);
    toolbarLayout->addWidget(m_rotateLeftButton);
    toolbarLayout->addWidget(m_rotateRightButton);
    toolbarLayout->addWidget(m_flipButton);
    toolbarLayout->addWidget(m_slideshowButton);
    toolbarLayout->addWidget(fullscreenButton);
    toolbarLayout->addSpacing(10);
    toolbarLayout->addWidget(m_filmstripButton);
    toolbarLayout->addWidget(m_infoButton);
    toolbarLayout->addWidget(settingsButton);

    connect(openButton, &QPushButton::clicked, this, &MainWindow::openImageDialog);
    connect(folderButton, &QPushButton::clicked, this, &MainWindow::openFolderDialog);
    connect(m_prevButton, &QPushButton::clicked, this, [this] { step(-1); });
    connect(m_nextButton, &QPushButton::clicked, this, [this] { step(1); });
    connect(m_zoomInButton, &QPushButton::clicked, this, [this] { m_canvas->zoomIn(); });
    connect(m_zoomOutButton, &QPushButton::clicked, this, [this] { m_canvas->zoomOut(); });
    connect(m_fitButton, &QPushButton::clicked, this, [this] { m_canvas->zoomFit(); });
    connect(m_rotateLeftButton, &QPushButton::clicked, this,
            [this] { m_canvas->rotateBy(-90); });
    connect(m_rotateRightButton, &QPushButton::clicked, this,
            [this] { m_canvas->rotateBy(90); });
    connect(m_flipButton, &QPushButton::clicked, this,
            &MainWindow::flipCurrentImage);
    connect(m_slideshowButton, &QPushButton::clicked, this,
            [this] { setSlideshowRunning(!m_slideshowRunning); });
    connect(fullscreenButton, &QPushButton::clicked, this, &MainWindow::toggleFullscreen);
    connect(m_filmstripButton, &QPushButton::toggled, this, [this](bool checked) {
        m_settings.showFilmstrip = checked;
        m_settings.save();
        applySettings();
    });
    connect(m_infoButton, &QPushButton::toggled, this, &MainWindow::setInfoPanelVisible);
    connect(settingsButton, &QPushButton::clicked, this, &MainWindow::showSettings);

    // --- Canvas + empty state ---------------------------------------------
    m_canvas = new ImageCanvas(this);
    connect(m_canvas, &ImageCanvas::navigateRequested, this, &MainWindow::step);
    connect(m_canvas, &ImageCanvas::zoomChanged, this, &MainWindow::updateChrome);
    connect(m_canvas, &ImageCanvas::filesDropped, this, &MainWindow::openPaths);

    m_emptyState = new QWidget(this);
    auto *emptyLayout = new QVBoxLayout(m_emptyState);
    emptyLayout->setAlignment(Qt::AlignCenter);
    emptyLayout->setSpacing(14);
    auto *logo = new QLabel(m_emptyState);
    logo->setPixmap(QPixmap(QStringLiteral(":/assets/shuttersight.png"))
                        .scaled(96, 96, Qt::KeepAspectRatio,
                                Qt::SmoothTransformation));
    logo->setAlignment(Qt::AlignCenter);
    auto *bigTitle = new QLabel(tr("Your photos, front and center"), m_emptyState);
    bigTitle->setObjectName(QStringLiteral("bigtitle"));
    bigTitle->setAlignment(Qt::AlignCenter);
    auto *subtitle = new QLabel(
        tr("Open an image or a folder — or just drag photos anywhere into this window.\n"
           "Everything stays on your device. No accounts, no tracking, free forever."),
        m_emptyState);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    subtitle->setAlignment(Qt::AlignCenter);
    auto *emptyButtons = new QHBoxLayout;
    emptyButtons->setAlignment(Qt::AlignCenter);
    emptyButtons->setSpacing(12);
    auto *emptyOpen = new QPushButton(tr("Open image"), m_emptyState);
    emptyOpen->setObjectName(QStringLiteral("primary"));
    auto *emptyFolder = new QPushButton(tr("Open folder"), m_emptyState);
    emptyFolder->setObjectName(QStringLiteral("ghost"));
    emptyButtons->addWidget(emptyOpen);
    emptyButtons->addWidget(emptyFolder);
    connect(emptyOpen, &QPushButton::clicked, this, &MainWindow::openImageDialog);
    connect(emptyFolder, &QPushButton::clicked, this, &MainWindow::openFolderDialog);
    emptyLayout->addWidget(logo);
    emptyLayout->addWidget(bigTitle);
    emptyLayout->addWidget(subtitle);
    emptyLayout->addLayout(emptyButtons);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_emptyState);
    m_stack->addWidget(m_canvas);
    m_stack->setCurrentWidget(m_emptyState);

    // --- Info panel ---------------------------------------------------------
    m_infoPanel = new QFrame(this);
    m_infoPanel->setObjectName(QStringLiteral("infopanel"));
    m_infoPanel->setFixedWidth(280);
    auto *infoLayout = new QVBoxLayout(m_infoPanel);
    infoLayout->setContentsMargins(20, 18, 20, 18);
    infoLayout->setSpacing(12);
    auto *infoHeader = new QHBoxLayout;
    auto *infoTitle = new QLabel(tr("Photo info"), m_infoPanel);
    infoTitle->setObjectName(QStringLiteral("title"));
    auto *infoClose = addToolButton(IconButton::Icon::Close, tr("Close photo info"));
    infoClose->setFixedSize(34, 34);
    connect(infoClose, &QPushButton::clicked, this,
            [this] { setInfoPanelVisible(false); });
    infoHeader->addWidget(infoTitle, 1);
    infoHeader->addWidget(infoClose);
    m_infoBody = new QLabel(m_infoPanel);
    m_infoBody->setWordWrap(true);
    m_infoBody->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *copyButton = new QPushButton(tr("Copy image"), m_infoPanel);
    copyButton->setObjectName(QStringLiteral("ghost"));
    auto *revealButton = new QPushButton(tr("Show in folder"), m_infoPanel);
    revealButton->setObjectName(QStringLiteral("ghost"));
    auto *trashButton = new QPushButton(tr("Move to trash"), m_infoPanel);
    trashButton->setObjectName(QStringLiteral("ghost"));
    connect(copyButton, &QPushButton::clicked, this, &MainWindow::copyCurrentImage);
    connect(revealButton, &QPushButton::clicked, this, &MainWindow::revealCurrentImage);
    connect(trashButton, &QPushButton::clicked, this, &MainWindow::trashCurrentImage);
    infoLayout->addLayout(infoHeader);
    infoLayout->addWidget(m_infoBody);
    infoLayout->addStretch(1);
    infoLayout->addWidget(copyButton);
    infoLayout->addWidget(revealButton);
    infoLayout->addWidget(trashButton);
    m_infoPanel->hide();

    // --- Filmstrip ----------------------------------------------------------
    m_filmstrip = new QListWidget(this);
    m_filmstrip->setObjectName(QStringLiteral("filmstrip"));
    m_filmstrip->setViewMode(QListView::IconMode);
    m_filmstrip->setFlow(QListView::LeftToRight);
    m_filmstrip->setWrapping(false);
    m_filmstrip->setIconSize(QSize(kThumbnailWidth, kThumbnailHeight));
    m_filmstrip->setGridSize(QSize(kThumbnailWidth + 14, kThumbnailHeight + 14));
    m_filmstrip->setFixedHeight(kThumbnailHeight + 28);
    m_filmstrip->setItemDelegate(new FilmstripDelegate(m_filmstrip));
    m_filmstrip->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    // No keyboard focus: otherwise the list swallows I/F/+/Space after
    // arrowing through photos and the viewer's shortcuts die.
    m_filmstrip->setFocusPolicy(Qt::NoFocus);
    m_filmstrip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(m_filmstrip, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row != m_index && row < m_files.size()) {
            const int direction = row > m_index ? 1 : -1;
            m_index = row;
            showCurrent(direction);
        }
    });

    // --- Status bar ---------------------------------------------------------
    auto *statusbar = new QFrame(this);
    m_statusbar = statusbar;
    statusbar->setObjectName(QStringLiteral("statusbar"));
    auto *statusLayout = new QHBoxLayout(statusbar);
    statusLayout->setContentsMargins(14, 5, 14, 5);
    m_statusLabel = new QLabel(statusbar);
    m_statusLabel->setObjectName(QStringLiteral("status"));
    statusLayout->addWidget(m_statusLabel, 1);

    // --- Assemble -----------------------------------------------------------
    auto *centerRow = new QHBoxLayout;
    centerRow->setContentsMargins(0, 0, 0, 0);
    centerRow->setSpacing(0);
    centerRow->addWidget(m_stack, 1);
    centerRow->addWidget(m_infoPanel);

    auto *root = new QVBoxLayout;
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(toolbar);
    root->addLayout(centerRow, 1);
    root->addWidget(m_filmstrip);
    root->addWidget(statusbar);

    auto *central = new QWidget(this);
    central->setLayout(root);
    setCentralWidget(central);

    m_slideshowTimer = new QTimer(this);
    connect(m_slideshowTimer, &QTimer::timeout, this, [this] { step(1); });

    // One settings popup instance, shown/hidden over the main UI.
    m_settingsPopup = new SettingsPopup(central);
    m_settingsPopup->setSettings(m_settings, m_palette);
    connect(m_settingsPopup, &SettingsPopup::settingsChanged, this,
            [this](const AppSettings &settings) {
                m_themeOverridden = false;
                m_styleOverride.clear();
                m_settings = settings;
                m_settings.save();
                applySettings();
                updateChrome();
            });
    connect(m_settingsPopup, &SettingsPopup::checkUpdatesRequested, this,
            [this] { checkForUpdates(false); });
    connect(m_settingsPopup, &SettingsPopup::installUpdateRequested, this,
            &MainWindow::startUpdateDownload);
}

void MainWindow::buildMenus()
{
    // Menu bars do not always inherit the stylesheet font, so set the
    // bundled typeface explicitly to keep menus in Shutter Sans too.
    QFont menuFont(QStringLiteral("Shutter Sans"));
    menuFont.setPixelSize(13);
    menuBar()->setFont(menuFont);
    // QAction-based helper so the menus build identically on Qt 5.15
    // (32-bit Windows) and Qt 6.
    auto add = [this](QMenu *menu, const QString &text,
                      const QKeySequence &shortcut, auto &&fn) {
        auto *action = new QAction(text, this);
        if (!shortcut.isEmpty())
            action->setShortcut(shortcut);
        connect(action, &QAction::triggered, this, fn);
        menu->addAction(action);
        return action;
    };

    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    add(fileMenu, tr("&Open image…"), QKeySequence::Open,
        [this] { openImageDialog(); });
    add(fileMenu, tr("Open &folder…"), QKeySequence(QStringLiteral("Ctrl+Shift+O")),
        [this] { openFolderDialog(); });
    fileMenu->addSeparator();
    add(fileMenu, tr("&Copy image"), QKeySequence::Copy,
        [this] { copyCurrentImage(); });
    add(fileMenu, tr("Show in &folder"), QKeySequence(),
        [this] { revealCurrentImage(); });
    add(fileMenu, tr("Move to &trash"), QKeySequence::Delete,
        [this] { trashCurrentImage(); });
    fileMenu->addSeparator();
    add(fileMenu, tr("&Settings…"), QKeySequence::Preferences,
        [this] { showSettings(); });
    add(fileMenu, tr("&Quit"), QKeySequence::Quit,
        [] { QApplication::quit(); });

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    add(viewMenu, tr("&Next photo"), QKeySequence(Qt::Key_Right),
        [this] { step(1); });
    add(viewMenu, tr("&Previous photo"), QKeySequence(Qt::Key_Left),
        [this] { step(-1); });
    viewMenu->addSeparator();
    add(viewMenu, tr("Zoom &in"), QKeySequence(Qt::Key_Plus),
        [this] { m_canvas->zoomIn(); });
    add(viewMenu, tr("Zoom &out"), QKeySequence(Qt::Key_Minus),
        [this] { m_canvas->zoomOut(); });
    add(viewMenu, tr("&Fit to window"), QKeySequence(Qt::Key_0),
        [this] { m_canvas->zoomFit(); });
    add(viewMenu, tr("&Actual size (100%)"), QKeySequence(Qt::Key_1),
        [this] { m_canvas->zoomActualSize(); });
    viewMenu->addSeparator();
    add(viewMenu, tr("Rotate &left"), QKeySequence(QStringLiteral("Ctrl+L")),
        [this] { m_canvas->rotateBy(-90); });
    add(viewMenu, tr("Rotate &right"), QKeySequence(QStringLiteral("Ctrl+R")),
        [this] { m_canvas->rotateBy(90); });
    add(viewMenu, tr("&Flip horizontally"), QKeySequence(Qt::Key_H),
        [this] { flipCurrentImage(); });
    viewMenu->addSeparator();
    add(viewMenu, tr("&Slideshow"), QKeySequence(Qt::Key_Space),
        [this] { setSlideshowRunning(!m_slideshowRunning); });
    add(viewMenu, tr("&Full screen"), QKeySequence(Qt::Key_F),
        [this] { toggleFullscreen(); });

    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    add(helpMenu, tr("Check for &updates…"), QKeySequence(),
        [this] { checkForUpdates(false); });
    add(helpMenu, tr("&About ShutterSight"), QKeySequence(), [this] {
        QMessageBox::about(
            this, tr("About ShutterSight"),
            tr("<b>ShutterSight %1</b> — a free, private photo viewer.<br><br>"
               "Clean and lightweight, with no accounts, no ads and no "
               "tracking. Your photos never leave this device. The only "
               "network use is checking GitHub for a newer release when "
               "you ask (or opted in), and updating this copy in place "
               "when you choose Install.<br><br>"
               "Free for everyone under the MIT license. "
               "Typeface: Shutter Sans, drawn from scratch for ShutterSight.")
                .arg(QApplication::applicationVersion()));
    });
}

void MainWindow::applyThemeOverride(bool dark)
{
    m_themeOverridden = true;
    m_darkTheme = dark;
    refreshTheme();
}

void MainWindow::applyStyleOverride(const QString &styleId)
{
    m_styleOverride = AppSettings::sanitizedStyleId(styleId);
    refreshTheme();
}

void MainWindow::refreshTheme()
{
    static thread_local bool refreshingTheme = false; if (refreshingTheme) return; refreshingTheme = true; struct RefreshGuard { bool &flag; ~RefreshGuard() { flag = false; } } refreshGuard{refreshingTheme}; m_palette = theme::palette(m_styleOverride.isEmpty()
                                   ? m_settings.styleId
                                   : m_styleOverride,
                               m_darkTheme);
    qApp->setStyleSheet(theme::styleSheet(m_palette));
    for (IconButton *button : m_allButtons) {
        button->setPaletteColors(m_palette);
        button->setAnimationsEnabled(m_settings.animations);
    }
    if (m_canvas)
        m_canvas->setBackgroundMode(m_settings.background, m_palette);
    if (m_filmstrip) {
        if (auto *delegate =
                dynamic_cast<FilmstripDelegate *>(m_filmstrip->itemDelegate()))
            delegate->setAccent(m_palette.accent);
        m_filmstrip->viewport()->update();
    }
    if (m_settingsPopup)
        m_settingsPopup->refreshPalette(m_palette);
    // Outside frame/titlebar follows the theme too. Called before the
    // first show as well (winId creates the native window early), so
    // there is no white titlebar flash over a dark app.
    theme::applyWindowFrame(this, m_palette);
    update();
}

void MainWindow::applySettings()
{
    if (!m_themeOverridden)
        m_darkTheme = theme::resolveDark(m_settings.theme);
    refreshTheme();
    m_canvas->setWheelZooms(m_settings.wheelZooms);
    m_filmstrip->setVisible(m_settings.showFilmstrip && !m_files.isEmpty()
                            && !isFullScreen());
    if (m_filmstripButton->isChecked() != m_settings.showFilmstrip) {
        const QSignalBlocker blocker(m_filmstripButton);
        m_filmstripButton->setChecked(m_settings.showFilmstrip);
    }
    m_slideshowTimer->setInterval(m_settings.slideshowSeconds * 1000);
}

void MainWindow::showSettings()
{
    if (!m_settingsPopup)
        return;
    AppSettings shown = m_settings;
    if (m_themeOverridden)
        shown.theme = m_darkTheme ? ThemeMode::Dark : ThemeMode::Light;
    if (!m_styleOverride.isEmpty())
        shown.styleId = m_styleOverride;
    m_settingsPopup->setSettings(shown, m_palette);
    m_settingsPopup->showPopup();
}

void MainWindow::flipCurrentImage()
{
    if (m_canvas->hasImage())
        m_canvas->flipHorizontal();
}

void MainWindow::checkForUpdates(bool silent)
{
    if (m_updateChecker->isChecking() || m_updateChecker->isDownloading())
        return;
    m_silentUpdateCheck = silent;
    if (!silent) {
        showStatusMessage(tr("Checking GitHub for the latest release…"));
        if (m_settingsPopup)
            m_settingsPopup->setUpdateStatus(
                tr("Checking GitHub for the latest release…"), true, false);
    }
    m_updateChecker->checkForUpdates();
}

void MainWindow::onUpdateCheckFinished(const UpdateInfo &info)
{
    const bool silent = m_silentUpdateCheck;
    m_silentUpdateCheck = false;
    m_pendingUpdate = info;
    updateChrome();

    switch (info.state) {
    case UpdateInfo::State::UpdateAvailable: {
        const bool canInstall = !info.assetUrl.isEmpty();
        const QString text =
            canInstall
                ? tr("ShutterSight %1 is available — you have %2. Download "
                     "and install updates this copy in place and restarts "
                     "it; your settings stay.")
                      .arg(info.latestVersion,
                           QApplication::applicationVersion())
                : tr("ShutterSight %1 is available — you have %2. There "
                     "is no build for this platform in that release, so "
                     "open the release page to see the downloads.")
                      .arg(info.latestVersion,
                           QApplication::applicationVersion());
        showStatusMessage(text);
        if (m_settingsPopup)
            m_settingsPopup->setUpdateStatus(
                text, false, true,
                canInstall ? tr("Download and install %1").arg(info.latestVersion)
                           : tr("Open release page"));
        if (!m_settingsPopup || !m_settingsPopup->isPopupVisible()) {
            QMessageBox box(this);
            box.setWindowTitle(tr("Update available"));
            box.setText(text);
            QPushButton *installButton = box.addButton(
                canInstall ? tr("Download and install")
                           : tr("Open release page"),
                QMessageBox::AcceptRole);
            box.addButton(tr("Later"), QMessageBox::RejectRole);
            box.exec();
            if (box.clickedButton() == installButton)
                startUpdateDownload();
        }
        break;
    }
    case UpdateInfo::State::UpToDate: {
        const QString text = tr("You're up to date — version %1 is the "
                                "latest release.")
                                 .arg(QApplication::applicationVersion());
        if (!silent) {
            showStatusMessage(text);
            if (m_settingsPopup && m_settingsPopup->isPopupVisible())
                m_settingsPopup->setUpdateStatus(text, false, false);
            else
                QMessageBox::information(this, tr("Check for updates"), text);
        }
        break;
    }
    case UpdateInfo::State::NoReleases: {
        const QString text =
            tr("No releases have been published yet, so there is nothing "
               "newer to download. You're on version %1.")
                .arg(QApplication::applicationVersion());
        if (!silent) {
            showStatusMessage(text);
            if (m_settingsPopup && m_settingsPopup->isPopupVisible())
                m_settingsPopup->setUpdateStatus(text, false, false);
            else
                QMessageBox::information(this, tr("Check for updates"), text);
        }
        break;
    }
    case UpdateInfo::State::Failed: {
        const QString text =
            tr("Couldn't check for updates. You may be offline, or GitHub "
               "may be rate-limiting — try again later.");
        if (!silent) {
            showStatusMessage(text);
            if (m_settingsPopup && m_settingsPopup->isPopupVisible())
                m_settingsPopup->setUpdateStatus(text, false, false);
            else
                QMessageBox::warning(this, tr("Check for updates"), text);
        }
        break;
    }
    }
}

void MainWindow::startUpdateDownload()
{
    if (m_pendingUpdate.state != UpdateInfo::State::UpdateAvailable)
        return;
    if (m_pendingUpdate.assetUrl.isEmpty()) {
        // Honest fallback: no safe asset for this platform/architecture.
        QDesktopServices::openUrl(QUrl(m_pendingUpdate.releaseUrl));
        return;
    }
    showStatusMessage(tr("Downloading ShutterSight %1…")
                          .arg(m_pendingUpdate.latestVersion));
    if (m_settingsPopup)
        m_settingsPopup->setUpdateStatus(
            tr("Downloading ShutterSight %1…").arg(m_pendingUpdate.latestVersion),
            true, true, tr("Downloading…"));
    m_updateChecker->downloadUpdate(m_pendingUpdate);
}

void MainWindow::installDownloadedUpdate(const QString &filePath)
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString exeName = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
    showStatusMessage(tr("Update downloaded and verified — installing…"));
    if (m_settingsPopup)
        m_settingsPopup->setUpdateStatus(
            tr("Update downloaded and verified — installing and "
               "restarting ShutterSight…"),
            true, false);

#if defined(Q_OS_WIN)
    // Portable zip: a hidden helper waits for this process to exit,
    // unpacks over this same folder and relaunches. If this folder is
    // not writable, say so and offer the release page instead.
    if (!QFileInfo(appDir).isWritable()) {
        const QString text =
            tr("The update downloaded, but this folder isn't writable, "
               "so ShutterSight can't update itself in place. Open the "
               "release page and unzip the new version over this folder.");
        showStatusMessage(text);
        if (m_settingsPopup)
            m_settingsPopup->setUpdateStatus(text, false, true,
                                             tr("Open release page"));
        m_pendingUpdate.assetUrl.clear(); // install button -> release page
        return;
    }
    const QString scriptPath =
        QDir::tempPath() + QStringLiteral("/shuttersight-update.ps1");
    QFile script(scriptPath);
    if (!script.open(QIODevice::WriteOnly | QIODevice::Text)) {
        showStatusMessage(tr("Couldn't prepare the update installer. "
                             "Your current version is untouched."));
        return;
    }
    script.write(updatecheck::windowsInstallScript(
                     filePath, appDir, exeName,
                     QCoreApplication::applicationPid())
                     .toUtf8());
    script.close();
    const bool started = QProcess::startDetached(
        QStringLiteral("powershell.exe"),
        {QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"),
         QStringLiteral("Bypass"), QStringLiteral("-WindowStyle"),
         QStringLiteral("Hidden"), QStringLiteral("-File"), scriptPath});
    if (!started) {
        showStatusMessage(tr("Couldn't start the update installer. "
                             "Your current version is untouched."));
        return;
    }
    QApplication::quit();
#elif defined(Q_OS_MACOS)
    // A .dmg cannot silently replace an unsigned app bundle; open it and
    // say plainly what to do instead of pretending.
    const QString text =
        tr("The update disk image downloaded. Open it and drag "
           "ShutterSight to Applications to finish — macOS doesn't let "
           "an unsigned app replace itself silently.");
    showStatusMessage(text);
    if (m_settingsPopup)
        m_settingsPopup->setUpdateStatus(text, false, false);
    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
#else
    // Linux tar.gz: unpack to staging, verify the binary, copy over this
    // folder (replacing a running binary by rename is safe on Linux),
    // then relaunch. Unwritable folder -> honest message.
    if (!QFileInfo(appDir).isWritable()) {
        const QString text =
            tr("The update downloaded to %1, but this folder isn't "
               "writable, so ShutterSight can't update itself in place.")
                .arg(filePath);
        showStatusMessage(text);
        if (m_settingsPopup)
            m_settingsPopup->setUpdateStatus(text, false, false);
        return;
    }
    const QString stage = QDir::tempPath() + QStringLiteral("/shuttersight-update-stage");
    QDir(stage).removeRecursively();
    QDir().mkpath(stage);
    QProcess tar;
    tar.start(QStringLiteral("tar"),
              {QStringLiteral("-xzf"), filePath, QStringLiteral("-C"), stage});
    if (!tar.waitForFinished(60000) || tar.exitCode() != 0
        || !QFileInfo::exists(stage + QLatin1Char('/') + exeName)) {
        showStatusMessage(tr("The update package couldn't be unpacked. "
                             "Your current version is untouched."));
        return;
    }
    const QDir stageDir(stage);
    for (const QFileInfo &entry :
         stageDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString target = appDir + QLatin1Char('/') + entry.fileName();
        if (entry.isDir()) {
            QDir(target).removeRecursively();
            QDir().rename(entry.absoluteFilePath(), target);
        } else {
            QFile::remove(target + QStringLiteral(".old"));
            QFile::rename(target, target + QStringLiteral(".old"));
            if (!QFile::rename(entry.absoluteFilePath(), target)
                && !QFile::copy(entry.absoluteFilePath(), target)) {
                QFile::rename(target + QStringLiteral(".old"), target);
                showStatusMessage(tr("Couldn't replace %1 during the "
                                     "update. Your current version is "
                                     "still here.")
                                      .arg(entry.fileName()));
                return;
            }
            QFile::remove(target + QStringLiteral(".old"));
        }
    }
    QFile::setPermissions(appDir + QLatin1Char('/') + exeName,
                          QFile::permissions(appDir + QLatin1Char('/') + exeName)
                              | QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther);
    QProcess::startDetached(appDir + QLatin1Char('/') + exeName, {});
    QApplication::quit();
#endif
}

void MainWindow::setInfoPanelVisible(bool visible)
{
    m_infoPanel->setVisible(visible);
    if (m_infoButton->isChecked() != visible) {
        const QSignalBlocker blocker(m_infoButton);
        m_infoButton->setChecked(visible);
    }
    if (visible)
        updateInfoPanel();
}

QString MainWindow::currentPath() const
{
    return (m_index >= 0 && m_index < m_files.size()) ? m_files.at(m_index) : QString();
}

void MainWindow::openImageDialog()
{
    QString filter = tr("Images") + QStringLiteral(" (");
    for (const QString &ext : ImageLibrary::supportedExtensions())
        filter += QStringLiteral("*.") + ext + QLatin1Char(' ');
    filter += QStringLiteral(");;") + tr("All files") + QStringLiteral(" (*)");

    const QString start = QFileInfo(m_settings.lastFolder).isDir()
        ? m_settings.lastFolder
        : QDir::homePath();
    const QStringList picked = QFileDialog::getOpenFileNames(
        this, tr("Open image"), start, filter);
    if (!picked.isEmpty())
        openPaths(picked);
}

void MainWindow::openFolderDialog()
{
    const QString start = QFileInfo(m_settings.lastFolder).isDir()
        ? m_settings.lastFolder
        : QDir::homePath();
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Open folder"), start);
    if (!folder.isEmpty())
        openPaths({folder});
}

void MainWindow::openPaths(const QStringList &paths)
{
    if (paths.isEmpty())
        return;

    // A dropped folder, or a single file: browse the whole folder, like a
    // default viewer does when you double-click one photo.
    if (paths.size() == 1) {
        const QFileInfo info(paths.first());
        if (info.isDir()) {
            loadFolder(info.absoluteFilePath(), QString());
            return;
        }
        if (info.isFile()) {
            if (!ImageLibrary::isSupportedImage(info.absoluteFilePath())) {
                showStatusMessage(tr("“%1” is not an image ShutterSight can open.")
                                      .arg(info.fileName()));
                m_stack->setCurrentWidget(m_emptyState);
                return;
            }
            loadFolder(info.absolutePath(), info.absoluteFilePath());
            return;
        }
        showStatusMessage(tr("“%1” doesn't exist anymore.")
                              .arg(info.fileName()));
        m_stack->setCurrentWidget(m_emptyState);
        return;
    }

    // Several files at once: show exactly those, in natural order.
    QStringList images;
    for (const QString &path : paths) {
        const QFileInfo info(path);
        if (info.isDir())
            images += ImageLibrary::scanFolder(info.absoluteFilePath());
        else if (info.isFile() && ImageLibrary::isSupportedImage(path))
            images.append(info.absoluteFilePath());
    }
    images.removeDuplicates();
    if (images.isEmpty()) {
        showStatusMessage(tr("None of those files are images ShutterSight can open."));
        return;
    }
    m_files = images;
    m_index = 0;
    m_settings.lastFolder = QFileInfo(images.first()).absolutePath();
    m_settings.save();
    rebuildFilmstrip();
    showCurrent(0);
}

void MainWindow::loadFolder(const QString &folder, const QString &focusFile)
{
    const QStringList images = ImageLibrary::scanFolder(folder);
    if (images.isEmpty()) {
        showStatusMessage(tr("“%1” doesn't contain any images ShutterSight can open.")
                              .arg(QFileInfo(folder).fileName()));
        m_stack->setCurrentWidget(m_emptyState);
        return;
    }
    m_files = images;
    m_index = focusFile.isEmpty() ? 0 : qMax(0, images.indexOf(focusFile));
    m_settings.lastFolder = folder;
    m_settings.save();
    rebuildFilmstrip();
    showCurrent(0);
}

void MainWindow::showCurrent(int direction)
{
    const QString path = currentPath();
    if (path.isEmpty())
        return;
    QString error;
    if (!m_canvas->showImage(path, direction, m_settings.animations, &error)) {
        m_stack->setCurrentWidget(m_canvas);
        m_canvas->showError(tr("“%1” could not be opened.\n\n%2\n\n"
                               "Use ← / → to move to another photo.")
                                .arg(QFileInfo(path).fileName(), error));
        {
            const QSignalBlocker blocker(m_filmstrip);
            m_filmstrip->setCurrentRow(m_index);
        }
        updateChrome();
        updateInfoPanel();
        showStatusMessage(tr("“%1” could not be decoded — it may be corrupt.")
                              .arg(QFileInfo(path).fileName()));
        return;
    }
    m_stack->setCurrentWidget(m_canvas);
    {
        const QSignalBlocker blocker(m_filmstrip);
        m_filmstrip->setCurrentRow(m_index);
    }
    if (QListWidgetItem *item = m_filmstrip->item(m_index))
        m_filmstrip->scrollToItem(item, QAbstractItemView::EnsureVisible);
    updateChrome();
    updateInfoPanel();
}

void MainWindow::step(int delta)
{
    if (m_files.isEmpty())
        return;
    const int next = viewmath::steppedIndex(m_index, int(m_files.size()), delta,
                                            m_settings.wrapNavigation);
    if (next < 0 || next == m_index)
        return;
    m_index = next;
    showCurrent(delta > 0 ? 1 : -1);
}

void MainWindow::rebuildFilmstrip()
{
    m_filmstripGeneration->fetch_add(1);
    const QSignalBlocker blocker(m_filmstrip);
    m_filmstrip->clear();
    for (const QString &path : m_files) {
        auto *item = new QListWidgetItem(m_filmstrip);
        item->setToolTip(QFileInfo(path).fileName());
        item->setSizeHint(QSize(kThumbnailWidth + 8, kThumbnailHeight + 8));
    }
    applySettings();
    loadThumbnails();
}

void MainWindow::loadThumbnails()
{
    // Decode thumbnails off the UI thread so opening a big folder never
    // freezes the window. QImage is safe on a worker thread; QPixmap is
    // GUI-thread only — creating it in the pool (the old code) is a
    // documented crash/glitch source on Windows. A generation counter
    // drops stale results and an alive flag stops workers touching a
    // closed window.
    const int generation = m_filmstripGeneration->load();
    const auto generationPtr = m_filmstripGeneration;
    const QStringList files = m_files;
    const auto alive = m_alive;
    for (int row = 0; row < files.size(); ++row) {
        const QString path = files.at(row);
        m_thumbnailPool->start(new FunctionTask([this, path, row, generation, generationPtr, alive] {
            if (!alive->load() || generation != generationPtr->load())
                return;
            QImageReader reader(path);
            reader.setAutoTransform(true);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            reader.setAllocationLimit(128);
#endif
            const QSize original = reader.size();
            if (original.isValid()) {
                const QSize scaled = original.scaled(
                    kThumbnailWidth * 2, kThumbnailHeight * 2,
                    Qt::KeepAspectRatio);
                reader.setScaledSize(scaled);
            }
            const QImage image = reader.read();
            if (image.isNull() || !alive->load())
                return;
            QMetaObject::invokeMethod(
                qApp,
                [this, image, row, generation, generationPtr, alive] {
                    if (!alive->load() || generation != generationPtr->load())
                        return;
                    if (QListWidgetItem *item = m_filmstrip->item(row))
                        item->setIcon(QIcon(QPixmap::fromImage(image)));
                },
                Qt::QueuedConnection);
        }));
    }
}

void MainWindow::updateChrome()
{
    const bool hasImage = !currentPath().isEmpty() && m_canvas->hasImage();
    m_prevButton->setEnabled(m_files.size() > 1);
    m_nextButton->setEnabled(m_files.size() > 1);
    m_zoomInButton->setEnabled(hasImage);
    m_zoomOutButton->setEnabled(hasImage);
    m_fitButton->setEnabled(hasImage);
    m_rotateLeftButton->setEnabled(hasImage);
    m_rotateRightButton->setEnabled(hasImage);
    m_flipButton->setEnabled(hasImage);
    m_slideshowButton->setEnabled(m_files.size() > 1);

    if (hasImage) {
        const QFileInfo info(currentPath());
        m_titleLabel->setText(info.fileName());
        setWindowTitle(QStringLiteral("%1 — ShutterSight").arg(info.fileName()));
        m_zoomLabel->setText(
            QStringLiteral("%1%").arg(qRound(m_canvas->scalePercent())));
        m_statusLabel->setText(
            tr("%1 of %2   ·   %3 × %4   ·   %5")
                .arg(m_index + 1)
                .arg(m_files.size())
                .arg(m_canvas->imageSize().width())
                .arg(m_canvas->imageSize().height())
                .arg(ImageLibrary::humanFileSize(info.size())));
    } else if (!currentPath().isEmpty()) {
        const QFileInfo info(currentPath());
        m_titleLabel->setText(info.fileName());
        setWindowTitle(QStringLiteral("%1 — ShutterSight").arg(info.fileName()));
        m_zoomLabel->setText(QStringLiteral("—"));
        m_statusLabel->setText(
            tr("%1 of %2   ·   could not be decoded")
                .arg(m_index + 1)
                .arg(m_files.size()));
    } else {
        m_titleLabel->setText(tr("ShutterSight"));
        setWindowTitle(QStringLiteral("ShutterSight"));
        m_zoomLabel->setText(QStringLiteral("—"));
        m_statusLabel->setText(
            tr("Open an image or drop photos into the window to get started."));
    }
}

void MainWindow::updateInfoPanel()
{
    const QString path = currentPath();
    if (path.isEmpty()) {
        m_infoBody->setText(tr("No photo selected."));
        return;
    }
    const QFileInfo info(path);
    QImageReader reader(path);
    const QByteArray format = reader.format();
    const QStringList lines = {
        QStringLiteral("<b>%1</b>").arg(info.fileName().toHtmlEscaped()),
        QString(),
        tr("Dimensions: %1 × %2 px")
            .arg(m_canvas->imageSize().width())
            .arg(m_canvas->imageSize().height()),
        tr("Format: %1").arg(QString::fromLatin1(format).toUpper()),
        tr("File size: %1").arg(ImageLibrary::humanFileSize(info.size())),
        tr("Modified: %1").arg(info.lastModified().toString(Qt::TextDate)),
        QString(),
        QStringLiteral("<font color=\"#9aa1ab\">%1</font>")
            .arg(info.absoluteFilePath().toHtmlEscaped()),
    };
    m_infoBody->setText(lines.join(QStringLiteral("<br>")));
}

void MainWindow::setSlideshowRunning(bool running)
{
    if (running && m_files.size() < 2)
        return;
    m_slideshowRunning = running;
    m_slideshowButton->setIconKind(running ? IconButton::Icon::Pause
                                           : IconButton::Icon::Play);
    m_slideshowButton->setToolTip(running ? tr("Pause slideshow")
                                          : tr("Slideshow"));
    if (running)
        m_slideshowTimer->start();
    else
        m_slideshowTimer->stop();
}

void MainWindow::setFullscreenChrome(bool fullscreen)
{
    if (m_toolbar)
        m_toolbar->setVisible(!fullscreen);
    if (m_statusbar)
        m_statusbar->setVisible(!fullscreen);
    if (menuBar())
        menuBar()->setVisible(!fullscreen);
    if (m_filmstrip)
        m_filmstrip->setVisible(!fullscreen && m_settings.showFilmstrip
                                && !m_files.isEmpty());
    if (fullscreen && m_settingsPopup)
        m_settingsPopup->hidePopup();
}

void MainWindow::toggleFullscreen()
{
    if (isFullScreen()) {
        setFullscreenChrome(false);
        if (m_wasMaximized)
            showMaximized();
        else
            showNormal();
    } else {
        m_wasMaximized = isMaximized();
        setFullscreenChrome(true);
        showFullScreen();
    }
}

void MainWindow::copyCurrentImage()
{
    if (m_canvas->hasImage())
        QApplication::clipboard()->setPixmap(m_canvas->currentPixmap());
}

void MainWindow::revealCurrentImage()
{
    const QString path = currentPath();
    if (path.isEmpty())
        return;
    QDesktopServices::openUrl(
        QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void MainWindow::trashCurrentImage()
{
    const QString path = currentPath();
    if (path.isEmpty())
        return;
    const auto answer = QMessageBox::question(
        this, tr("Move to trash"),
        tr("Move “%1” to the trash?").arg(QFileInfo(path).fileName()));
    if (answer != QMessageBox::Yes)
        return;
    if (!QFile::moveToTrash(path)) {
        QMessageBox::warning(this, tr("Couldn't move to trash"),
                             tr("The file could not be moved to the trash."));
        return;
    }
    if (m_index < 0 || m_index >= m_files.size())
        return;
    m_files.removeAt(m_index);
    rebuildFilmstrip();
    if (m_files.isEmpty()) {
        m_index = -1;
        m_canvas->clearImage();
        m_stack->setCurrentWidget(m_emptyState);
        setSlideshowRunning(false);
        applySettings();
        updateChrome();
        updateInfoPanel();
        return;
    }
    m_index = qMin(m_index, int(m_files.size()) - 1);
    showCurrent(1);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // Viewer shortcuts must work no matter which child widget has focus
    // (filmstrip, canvas, a toolbar button). Without this, arrowing
    // through photos left focus in the filmstrip list and I/F/+/Space
    // were swallowed as list type-ahead — shortcuts that "sometimes"
    // work read as glitches. Text inputs keep their keys.
    if (event->type() == QEvent::KeyPress && isActiveWindow()) {
        QWidget *focus = QApplication::focusWidget();
        const bool textInput = focus
            && (focus->inherits("QLineEdit") || focus->inherits("QComboBox")
                || focus->inherits("QSpinBox")
                || focus->inherits("QAbstractSpinBox"));
        if (!textInput) {
            auto *keyEvent = static_cast<QKeyEvent *>(event);
            if (handleViewerKey(keyEvent->key())) {
                keyEvent->accept();
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (handleViewerKey(event->key())) {
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

bool MainWindow::handleViewerKey(int key)
{
    // While Settings is open, only Escape belongs to the viewer; arrows
    // and letters must not change the photo behind the popup.
    if (m_settingsPopup && m_settingsPopup->isPopupVisible()
        && key != Qt::Key_Escape)
        return false;
    switch (key) {
    case Qt::Key_Left:
        step(-1);
        break;
    case Qt::Key_Right:
        step(1);
        break;
    case Qt::Key_Home:
        if (!m_files.isEmpty()) {
            m_index = 0;
            showCurrent(-1);
        }
        break;
    case Qt::Key_End:
        if (!m_files.isEmpty()) {
            m_index = int(m_files.size()) - 1;
            showCurrent(1);
        }
        break;
    case Qt::Key_Plus:
    case Qt::Key_Equal:
        m_canvas->zoomIn();
        break;
    case Qt::Key_Minus:
        m_canvas->zoomOut();
        break;
    case Qt::Key_0:
        m_canvas->zoomFit();
        break;
    case Qt::Key_1:
        m_canvas->zoomActualSize();
        break;
    case Qt::Key_F:
    case Qt::Key_F11:
        if (m_settingsPopup && m_settingsPopup->isPopupVisible())
            return false;
        toggleFullscreen();
        break;
    case Qt::Key_Escape:
        if (m_settingsPopup && m_settingsPopup->isPopupVisible())
            m_settingsPopup->hidePopup();
        else if (isFullScreen())
            toggleFullscreen();
        else if (m_slideshowRunning)
            setSlideshowRunning(false);
        else
            return false;
        break;
    case Qt::Key_Space:
        if (m_settingsPopup && m_settingsPopup->isPopupVisible())
            return false;
        if (m_canvas->isAnimated())
            m_canvas->toggleAnimationPlayback();
        else
            setSlideshowRunning(!m_slideshowRunning);
        break;
    case Qt::Key_I:
        setInfoPanelVisible(!m_infoPanel->isVisible());
        break;
    case Qt::Key_T:
        m_filmstripButton->setChecked(!m_filmstripButton->isChecked());
        break;
    case Qt::Key_H:
        flipCurrentImage();
        break;
    default:
        return false;
    }
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    setSlideshowRunning(false);
    m_filmstripGeneration->fetch_add(1);
    if (m_settings.rememberWindow && !isFullScreen()) {
        QSettings store;
        store.setValue(QStringLiteral("windowGeometry"), saveGeometry());
        store.sync();
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    if (!paths.isEmpty()) {
        openPaths(paths);
        event->acceptProposedAction();
    }
}
