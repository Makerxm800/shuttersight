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
#include <QScrollBar>
#include <QSettings>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QThreadPool>
#include <QRunnable>
#include <functional>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace {
constexpr int kThumbnailWidth = 132;
constexpr int kThumbnailHeight = 84;

// Thumbnails are decoded on demand: this many rows either side of the
// current photo are loaded, thumbnails further away than this are dropped
// again (bounding memory on folders with tens of thousands of images), and
// at most this many decodes may sit in the thread-pool queue at once.
constexpr int kThumbnailWindow = 24;
constexpr int kThumbnailKeepRadius = 100;
constexpr int kMaxPendingThumbnails = 256;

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
            painter->setPen(QPen(QColor(0xf5, 0xa6, 0x23), 2.5));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(cell, 7, 7);
        }
        painter->restore();
    }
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
{
    setWindowTitle(QStringLiteral("ShutterSight"));
    setAcceptDrops(true);
    resize(1180, 780);
    setMinimumSize(720, 520);

    if (m_settings.rememberWindow) {
        QSettings store;
        const QByteArray geometry = store.value(QStringLiteral("windowGeometry")).toByteArray();
        if (!geometry.isEmpty())
            restoreGeometry(geometry);
    }

    m_updateChecker = new UpdateChecker(this);
    connect(m_updateChecker, &UpdateChecker::finished, this,
            &MainWindow::onUpdateCheckFinished);

    buildUi();
    buildMenus();
    applySettings();
    updateChrome();

    // Opt-in only (Settings, off by default): a quiet startup check that
    // speaks up solely when a newer release actually exists.
    if (m_settings.autoCheckUpdates)
        QTimer::singleShot(1500, this, [this] { checkForUpdates(true); });
}

MainWindow::~MainWindow() = default;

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
    auto *settingsButton = addToolButton(IconButton::Icon::Settings, tr("Settings"));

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
    auto *infoTitle = new QLabel(tr("Photo info"), m_infoPanel);
    infoTitle->setObjectName(QStringLiteral("title"));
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
    infoLayout->addWidget(infoTitle);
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
    m_filmstrip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(m_filmstrip, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row != m_index && row < m_files.size()) {
            const int direction = row > m_index ? 1 : -1;
            m_index = row;
            showCurrent(direction);
        }
    });
    // Scrolling the filmstrip decodes the thumbnails that scroll into view.
    connect(m_filmstrip->horizontalScrollBar(), &QScrollBar::valueChanged, this,
            [this](int value) {
                const int grid = kThumbnailWidth + 14;
                loadThumbnailsAround(value / grid);
            });

    // --- Status bar ---------------------------------------------------------
    auto *statusbar = new QFrame(this);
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
        [this] { m_canvas->flipHorizontal(); });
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
               "network use is checking GitHub for a newer release, and "
               "only when you ask.<br><br>"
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

void MainWindow::refreshTheme()
{
    qApp->setStyleSheet(theme::styleSheet(m_darkTheme));
    for (IconButton *button : m_allButtons)
        button->setDarkTheme(m_darkTheme);
    m_canvas->setBackgroundMode(m_settings.background, m_darkTheme);
}

void MainWindow::applySettings()
{
    if (!m_themeOverridden)
        m_darkTheme = theme::resolveDark(m_settings.theme);
    refreshTheme();
    m_canvas->setWheelZooms(m_settings.wheelZooms);
    m_filmstrip->setVisible(m_settings.showFilmstrip && !m_files.isEmpty());
    if (m_filmstripButton->isChecked() != m_settings.showFilmstrip) {
        const QSignalBlocker blocker(m_filmstripButton);
        m_filmstripButton->setChecked(m_settings.showFilmstrip);
    }
    m_slideshowTimer->setInterval(m_settings.slideshowSeconds * 1000);
}

void MainWindow::showSettings()
{
    SettingsDialog dialog(m_settings, this);
    if (dialog.exec() == QDialog::Accepted) {
        m_settings = dialog.settings();
        m_settings.save();
        applySettings();
        updateChrome();
    }
}

void MainWindow::checkForUpdates(bool silent)
{
    if (m_updateChecker->isChecking())
        return;
    m_silentUpdateCheck = silent;
    if (!silent)
        m_statusLabel->setText(tr("Checking GitHub for the latest release…"));
    m_updateChecker->checkForUpdates();
}

void MainWindow::onUpdateCheckFinished(const UpdateInfo &info)
{
    const bool silent = m_silentUpdateCheck;
    m_silentUpdateCheck = false;
    updateChrome();

    switch (info.state) {
    case UpdateInfo::State::UpdateAvailable: {
        QMessageBox box(this);
        box.setWindowTitle(tr("Update available"));
        box.setText(tr("ShutterSight %1 is available — you have %2.")
                        .arg(info.latestVersion, QApplication::applicationVersion()));
        box.setInformativeText(
            tr("Open the release page to download it. ShutterSight never "
               "downloads or installs anything by itself."));
        QPushButton *openButton =
            box.addButton(tr("Open release page"), QMessageBox::AcceptRole);
        box.addButton(tr("Later"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == openButton)
            QDesktopServices::openUrl(QUrl(info.releaseUrl));
        break;
    }
    case UpdateInfo::State::UpToDate:
        if (!silent)
            QMessageBox::information(
                this, tr("Check for updates"),
                tr("You're up to date — version %1 is the latest release.")
                    .arg(QApplication::applicationVersion()));
        break;
    case UpdateInfo::State::NoReleases:
        if (!silent)
            QMessageBox::information(
                this, tr("Check for updates"),
                tr("No releases have been published yet, so there is "
                   "nothing newer to download. You're on version %1.")
                    .arg(QApplication::applicationVersion()));
        break;
    case UpdateInfo::State::Failed:
        if (!silent)
            QMessageBox::warning(
                this, tr("Check for updates"),
                tr("Couldn't check for updates. You may be offline, or "
                   "GitHub may be rate-limiting — try again later."));
        break;
    }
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

    const QString start = m_settings.lastFolder.isEmpty()
        ? QDir::homePath()
        : m_settings.lastFolder;
    const QStringList picked = QFileDialog::getOpenFileNames(
        this, tr("Open image"), start, filter);
    if (!picked.isEmpty())
        openPaths(picked);
}

void MainWindow::openFolderDialog()
{
    const QString start = m_settings.lastFolder.isEmpty()
        ? QDir::homePath()
        : m_settings.lastFolder;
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
                QMessageBox::warning(
                    this, tr("Can't open that file"),
                    tr("“%1” is not an image ShutterSight can open.")
                        .arg(info.fileName()));
                return;
            }
            loadFolder(info.absolutePath(), info.absoluteFilePath());
            return;
        }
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
        QMessageBox::warning(this, tr("No images found"),
                             tr("None of those files are images ShutterSight can open."));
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
        QMessageBox::information(
            this, tr("No images here"),
            tr("“%1” doesn't contain any images ShutterSight can open.")
                .arg(QFileInfo(folder).fileName()));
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
        QMessageBox::warning(this, tr("Can't display this image"),
                             tr("“%1” could not be decoded.\n\n%2")
                                 .arg(QFileInfo(path).fileName(), error));
        return;
    }
    m_stack->setCurrentWidget(m_canvas);
    {
        const QSignalBlocker blocker(m_filmstrip);
        m_filmstrip->setCurrentRow(m_index);
    }
    if (QListWidgetItem *item = m_filmstrip->item(m_index))
        m_filmstrip->scrollToItem(item, QAbstractItemView::EnsureVisible);
    // The photo moved, so the window of decoded thumbnails moves with it.
    loadThumbnailsAround(m_index);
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
    ++m_filmstripGeneration;
    m_filmstrip->clear();
    for (const QString &path : m_files) {
        auto *item = new QListWidgetItem(m_filmstrip);
        item->setToolTip(QFileInfo(path).fileName());
        item->setSizeHint(QSize(kThumbnailWidth + 8, kThumbnailHeight + 8));
    }
    applySettings();
    loadThumbnailsAround(m_index);
}

void MainWindow::loadThumbnailsAround(int centerRow)
{
    if (m_files.isEmpty())
        return;

    const int count = int(m_files.size());
    const int center = qBound(0, centerRow, count - 1);

    // Drop icons that are far behind or ahead of the photo being viewed, so
    // browsing a huge folder for a long time cannot pile up pixmaps without
    // bound; they are decoded again when scrolled back to.
    const int keepFirst = qMax(0, center - kThumbnailKeepRadius);
    const int keepLast = qMin(count - 1, center + kThumbnailKeepRadius);
    const QList<int> alreadyLoaded = m_thumbnailsLoaded.values();
    for (int row : alreadyLoaded) {
        if (row < keepFirst || row > keepLast) {
            if (QListWidgetItem *item = m_filmstrip->item(row))
                item->setIcon(QIcon());
            m_thumbnailsLoaded.remove(row);
        }
    }

    const int first = qMax(0, center - kThumbnailWindow);
    const int last = qMin(count - 1, center + kThumbnailWindow);
    const int generation = m_filmstripGeneration;

    // Decode off the UI thread so scrolling never freezes the window. A
    // generation counter drops results from a folder that was replaced.
    for (int row = first; row <= last; ++row) {
        if (m_thumbnailsLoaded.contains(row) || m_thumbnailsPending.contains(row))
            continue;
        // Never let a fast scrollbar drag build an unbounded queue: the
        // remaining rows are picked up by the next window change.
        if (m_thumbnailsPending.size() >= kMaxPendingThumbnails)
            break;

        m_thumbnailsPending.insert(row);
        const QString path = m_files.at(row);
        QThreadPool::globalInstance()->start(new FunctionTask([this, path, row, generation] {
            QImageReader reader(path);
            reader.setAutoTransform(true);
            const QSize original = reader.size();
            if (original.isValid()) {
                QSize scaled = original.scaled(kThumbnailWidth * 2, kThumbnailHeight * 2,
                                               Qt::KeepAspectRatio);
                reader.setScaledSize(scaled);
            }
            const QImage image = reader.read();
            // Build the QPixmap on the GUI thread only: QPixmap is a GUI
            // class and making one on a pool thread corrupts/crashes the
            // paint engine on Windows. QImages are implicitly shared and
            // safe to hand between threads.
            QMetaObject::invokeMethod(
                this,
                [this, image, row, generation] {
                    if (generation != m_filmstripGeneration)
                        return; // folder was replaced; its sets were reset
                    m_thumbnailsPending.remove(row);
                    // Remember failures too, so a broken file is not
                    // decoded again on every pass of the window.
                    m_thumbnailsLoaded.insert(row);
                    if (image.isNull() || row < 0 || row >= m_files.size())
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

void MainWindow::toggleFullscreen()
{
    if (isFullScreen())
        showNormal();
    else
        showFullScreen();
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

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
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
        toggleFullscreen();
        break;
    case Qt::Key_Escape:
        if (isFullScreen())
            showNormal();
        else if (m_slideshowRunning)
            setSlideshowRunning(false);
        break;
    case Qt::Key_Space:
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
    default:
        QMainWindow::keyPressEvent(event);
        return;
    }
    event->accept();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    setSlideshowRunning(false);
    if (m_settings.rememberWindow) {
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
