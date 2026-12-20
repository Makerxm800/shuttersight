#pragma once

#include "IconButton.h"
#include "Settings.h"

#include <QMainWindow>
#include <QSet>
#include <QStringList>

class IconButton;
class ImageCanvas;
class QLabel;
class QListWidget;
class QFrame;
class QStackedWidget;
class QTimer;
class UpdateChecker;
struct UpdateInfo;

// One window, like the viewer people already know: a slim toolbar on top,
// the photo big in the middle, a filmstrip of thumbnails along the bottom,
// and an info panel that slides in from the right. ShutterSight's own look,
// the familiar experience.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Open a file (its whole folder becomes browsable), a folder, or a list
    // of dropped/picked files. Used by the command line, drag-and-drop and
    // the open dialogs alike, so every entry point behaves the same.
    void openPaths(const QStringList &paths);
    void showSettings();
    void setInfoPanelVisible(bool visible);
    void applyThemeOverride(bool dark); // used by the screenshot harness

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void buildUi();
    void buildMenus();
    IconButton *addToolButton(IconButton::Icon icon, const QString &tip,
                              const QKeySequence &shortcut = QKeySequence());
    void applySettings();
    void refreshTheme();

    void openImageDialog();
    void openFolderDialog();
    void loadFolder(const QString &folder, const QString &focusFile);
    void showCurrent(int direction);
    void step(int delta);
    void rebuildFilmstrip();
    // Decodes filmstrip thumbnails only for the rows around the current
    // photo, so opening a folder with thousands of images never stalls the
    // window (queueing one decode per file froze ShutterSight on big
    // folders such as Downloads).
    void loadThumbnailsAround(int centerRow);
    void updateChrome();
    void updateInfoPanel();
    void setSlideshowRunning(bool running);
    void toggleFullscreen();
    void checkForUpdates(bool silent);
    void onUpdateCheckFinished(const UpdateInfo &info);
    void copyCurrentImage();
    void trashCurrentImage();
    void revealCurrentImage();
    QString currentPath() const;

    AppSettings m_settings;
    bool m_darkTheme = true;
    bool m_themeOverridden = false;

    QStringList m_files;
    int m_index = -1;
    int m_filmstripGeneration = 0;
    // Rows whose thumbnail is already handled (loaded, or failed for good)
    // and rows with a decode currently queued or running.
    QSet<int> m_thumbnailsLoaded;
    QSet<int> m_thumbnailsPending;

    ImageCanvas *m_canvas = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_emptyState = nullptr;
    QListWidget *m_filmstrip = nullptr;
    QFrame *m_infoPanel = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QLabel *m_infoBody = nullptr;
    QTimer *m_slideshowTimer = nullptr;
    bool m_slideshowRunning = false;
    UpdateChecker *m_updateChecker = nullptr;
    bool m_silentUpdateCheck = false;

    IconButton *m_prevButton = nullptr;
    IconButton *m_nextButton = nullptr;
    IconButton *m_zoomInButton = nullptr;
    IconButton *m_zoomOutButton = nullptr;
    IconButton *m_fitButton = nullptr;
    IconButton *m_rotateLeftButton = nullptr;
    IconButton *m_rotateRightButton = nullptr;
    IconButton *m_slideshowButton = nullptr;
    IconButton *m_infoButton = nullptr;
    IconButton *m_filmstripButton = nullptr;
    QList<IconButton *> m_allButtons;
};
