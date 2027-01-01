#pragma once

#include "Settings.h"
#include "Theme.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QFrame;
class ToggleSwitch;

// Settings exactly like his other apps: one main UI, a small circular
// gear button opens this popup over the app. It is never a tab and never
// a separate window. Close with the X, Escape, or clicking outside the
// card. Every control applies instantly and persists — there is no
// Save/Cancel to forget — and reopening it repeatedly is safe because
// MainWindow owns a single instance and only shows/hides it.
class SettingsPopup : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsPopup(QWidget *parent = nullptr);

    void setSettings(const AppSettings &settings, const theme::Palette &palette);
    void refreshPalette(const theme::Palette &palette);
    AppSettings settings() const { return m_settings; }

    void showPopup();
    void hidePopup();
    bool isPopupVisible() const { return isVisible(); }

    // Update section, driven by MainWindow's UpdateChecker.
    void setUpdateStatus(const QString &text, bool busy, bool canInstall,
                         const QString &installLabel = QString());
    void setUpdateProgress(qint64 received, qint64 total); // total<=0 hides

signals:
    void settingsChanged(const AppSettings &settings);
    void checkUpdatesRequested();
    void installUpdateRequested();
    void closed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void buildUi();
    void syncControls();
    void layoutCard();
    void emitChanged();

    AppSettings m_settings;
    theme::Palette m_palette;
    QFrame *m_card = nullptr;
    QPushButton *m_modeButtons[3] = {nullptr, nullptr, nullptr}; // Dark Light Device
    QVector<QPushButton *> m_styleButtons;
    QComboBox *m_background = nullptr;
    QComboBox *m_wheel = nullptr;
    QSpinBox *m_slideshowSeconds = nullptr;
    ToggleSwitch *m_wrap = nullptr;
    ToggleSwitch *m_filmstrip = nullptr;
    ToggleSwitch *m_animations = nullptr;
    ToggleSwitch *m_rememberWindow = nullptr;
    ToggleSwitch *m_autoCheckUpdates = nullptr;
    QPushButton *m_checkButton = nullptr;
    QPushButton *m_installButton = nullptr;
    QLabel *m_updateStatus = nullptr;
    QProgressBar *m_progress = nullptr;
    bool m_syncing = false;
};
