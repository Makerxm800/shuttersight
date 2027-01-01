#pragma once

#include "IconButton.h"
#include "Settings.h"
#include "Theme.h"
#include "UpdateChecker.h"

#include <QMainWindow>
#include <QStringList>
#include <memory>
#include <atomic>

class IconButton;
class ImageCanvas;
class QLabel;
class QListWidget;
class QFrame;
class QStackedWidget;
class QThreadPool;
class QTimer;
class SettingsPopup;
struct UpdateInfo;

// One window, ShutterSight's own original design: a slim toolbar on top
// (circular gear at the right opens Settings as a popup over the app),
// the photo big in the middle, a thumbnail filmstrip along the bottom,
// and an info panel that slides in from the right. A photo viewer as it
// is — open, browse, zoom, rotate, slideshow, fullscreen — well made.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Open a file (its whole folder becomes browsable), a folder, or a
    // list of dropped/picked files. Every entry point — command line /
    // file association, drag-and-drop, dialogs — behaves the same, and
    // a missing/corrupt/unsupported path shows a clear message in the
    // window instead of a modal dialog or a crash.
    void openPaths(const QStringList &paths);
    void showSettings();
    void setInfoPanelVisible(bool visible);
    void applyThemeOverride(bool dark); // screenshot harness
    void applyStyleOverride(const QString &styleId); // screenshot harness
    int fileCount() const { return int(m_files.size()); }
    int currentIndex() const { return m_index; }

protected:
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void buildUi();
    void buildMenus();
    IconButton *addToolButton(IconButton::Icon icon, const QString &tip,
                              const QKeySequence &shortcut = QKeySequence());
    void applySettings();
    void refreshTheme();
    void restoreWindowGeometry();

    void openImageDialog();
    void openFolderDialog();
    void loadFolder(const QString &folder, const QString &focusFile);
    void showCurrent(int direction);
    void step(int delta);
    void rebuildFilmstrip();
    void loadThumbnails();
    void updateChrome();
    void updateInfoPanel();
    void setSlideshowRunning(bool running);
    void toggleFullscreen();
    void setFullscreenChrome(bool fullscreen);
    void checkForUpdates(bool silent);
    void onUpdateCheckFinished(const UpdateInfo &info);
    void startUpdateDownload();
    void installDownloadedUpdate(const QString &filePath);
    void copyCurrentImage();
    void trashCurrentImage();
    void revealCurrentImage();
    void flipCurrentImage();
    QString currentPath() const;
    void showStatusMessage(const QString &message);
    bool handleViewerKey(int key);

    AppSettings m_settings;
    theme::Palette m_palette;
    bool m_darkTheme = true;
    bool m_themeOverridden = false;
    QString m_styleOverride; // harness only; never persisted
    bool m_firstShow = true;
    bool m_wasMaximized = false;

    QStringList m_files;
    int m_index = -1;
    std::shared_ptr<std::atomic<int>> m_filmstripGeneration =
        std::make_shared<std::atomic<int>>(0);
    // Thumbnail workers check this before touching anything: closing the
    // window while thumbnails decode must never use a dead MainWindow.
    std::shared_ptr<std::atomic<bool>> m_alive =
        std::make_shared<std::atomic<bool>>(true);
    QThreadPool *m_thumbnailPool = nullptr;

    ImageCanvas *m_canvas = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_emptyState = nullptr;
    QListWidget *m_filmstrip = nullptr;
    QFrame *m_infoPanel = nullptr;
    QFrame *m_toolbar = nullptr;
    QFrame *m_statusbar = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QLabel *m_infoBody = nullptr;
    QTimer *m_slideshowTimer = nullptr;
    bool m_slideshowRunning = false;
    UpdateChecker *m_updateChecker = nullptr;
    bool m_silentUpdateCheck = false;
    UpdateInfo m_pendingUpdate;
    SettingsPopup *m_settingsPopup = nullptr;

    IconButton *m_prevButton = nullptr;
    IconButton *m_nextButton = nullptr;
    IconButton *m_zoomInButton = nullptr;
    IconButton *m_zoomOutButton = nullptr;
    IconButton *m_fitButton = nullptr;
    IconButton *m_rotateLeftButton = nullptr;
    IconButton *m_rotateRightButton = nullptr;
    IconButton *m_flipButton = nullptr;
    IconButton *m_slideshowButton = nullptr;
    IconButton *m_infoButton = nullptr;
    IconButton *m_filmstripButton = nullptr;
    IconButton *m_settingsButton = nullptr;
    QList<IconButton *> m_allButtons;
};
