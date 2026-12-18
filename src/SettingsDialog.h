#pragma once

#include "Settings.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class UpdateChecker;
struct UpdateInfo;

// Modal preferences. Every control maps to a real, persisted AppSettings
// field — no decorative options.
class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(const AppSettings &settings, QWidget *parent = nullptr);

    AppSettings settings() const;

private:
    void onUpdateCheckFinished(const UpdateInfo &info);

    QComboBox *m_theme = nullptr;
    QComboBox *m_background = nullptr;
    QComboBox *m_wheel = nullptr;
    QSpinBox *m_slideshowSeconds = nullptr;
    QCheckBox *m_wrap = nullptr;
    QCheckBox *m_filmstrip = nullptr;
    QCheckBox *m_animations = nullptr;
    QCheckBox *m_rememberWindow = nullptr;
    QCheckBox *m_autoCheckUpdates = nullptr;
    QPushButton *m_checkUpdatesButton = nullptr;
    QPushButton *m_openReleaseButton = nullptr;
    QLabel *m_updateStatus = nullptr;
    UpdateChecker *m_updateChecker = nullptr;
    QString m_releaseUrl;
    AppSettings m_initial;
};
