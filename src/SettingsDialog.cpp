#include "SettingsDialog.h"

#include "UpdateChecker.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(const AppSettings &settings, QWidget *parent)
    : QDialog(parent)
    , m_initial(settings)
{
    setWindowTitle(tr("Settings"));
    setMinimumWidth(420);

    auto *title = new QLabel(tr("Settings"), this);
    title->setObjectName(QStringLiteral("title"));

    m_theme = new QComboBox(this);
    m_theme->addItems({tr("Follow system"), tr("Light"), tr("Dark")});
    m_theme->setCurrentIndex(static_cast<int>(settings.theme));

    m_background = new QComboBox(this);
    m_background->addItems({tr("Dark canvas"), tr("Light canvas"),
                            tr("Checkerboard (shows transparency)")});
    m_background->setCurrentIndex(static_cast<int>(settings.background));

    m_wheel = new QComboBox(this);
    m_wheel->addItems({tr("Zoom in and out"), tr("Previous / next photo")});
    m_wheel->setCurrentIndex(settings.wheelZooms ? 0 : 1);

    m_slideshowSeconds = new QSpinBox(this);
    m_slideshowSeconds->setRange(1, 60);
    m_slideshowSeconds->setSuffix(tr(" seconds"));
    m_slideshowSeconds->setValue(settings.slideshowSeconds);

    m_wrap = new QCheckBox(tr("Wrap around at the first / last photo"), this);
    m_wrap->setChecked(settings.wrapNavigation);

    m_filmstrip = new QCheckBox(tr("Show the thumbnail filmstrip"), this);
    m_filmstrip->setChecked(settings.showFilmstrip);

    m_animations = new QCheckBox(tr("Animate photo transitions"), this);
    m_animations->setChecked(settings.animations);

    m_rememberWindow = new QCheckBox(tr("Remember window size and position"), this);
    m_rememberWindow->setChecked(settings.rememberWindow);

    auto *form = new QFormLayout;
    form->setSpacing(12);
    form->addRow(tr("Theme"), m_theme);
    form->addRow(tr("Canvas"), m_background);
    form->addRow(tr("Mouse wheel"), m_wheel);
    form->addRow(tr("Slideshow interval"), m_slideshowSeconds);

    // --- Updates: manual by default, honest about what happens ----------
    auto *updatesTitle = new QLabel(tr("Updates"), this);
    updatesTitle->setObjectName(QStringLiteral("title"));

    m_autoCheckUpdates = new QCheckBox(
        tr("Check for updates when ShutterSight starts"), this);
    m_autoCheckUpdates->setChecked(settings.autoCheckUpdates);

    m_checkUpdatesButton = new QPushButton(tr("Check for updates"), this);
    m_openReleaseButton = new QPushButton(tr("Open release page"), this);
    m_openReleaseButton->setObjectName(QStringLiteral("primary"));
    m_openReleaseButton->hide();

    m_updateStatus = new QLabel(
        tr("Version %1. Checking asks GitHub for the latest release — "
           "nothing is downloaded or installed for you.")
            .arg(QCoreApplication::applicationVersion()),
        this);
    m_updateStatus->setObjectName(QStringLiteral("muted"));
    m_updateStatus->setWordWrap(true);

    m_updateChecker = new UpdateChecker(this);
    connect(m_checkUpdatesButton, &QPushButton::clicked, this, [this] {
        m_checkUpdatesButton->setEnabled(false);
        m_openReleaseButton->hide();
        m_updateStatus->setText(tr("Checking GitHub for the latest release…"));
        m_updateChecker->checkForUpdates();
    });
    connect(m_updateChecker, &UpdateChecker::finished, this,
            &SettingsDialog::onUpdateCheckFinished);
    connect(m_openReleaseButton, &QPushButton::clicked, this, [this] {
        if (!m_releaseUrl.isEmpty())
            QDesktopServices::openUrl(QUrl(m_releaseUrl));
    });

    auto *updateButtons = new QHBoxLayout;
    updateButtons->setSpacing(10);
    updateButtons->addWidget(m_checkUpdatesButton);
    updateButtons->addWidget(m_openReleaseButton);
    updateButtons->addStretch(1);

    auto *privacy = new QLabel(
        tr("ShutterSight has no accounts, no ads and no tracking — your "
           "photos never leave this device. The only network use is the "
           "update check above, and only when you ask for it."),
        this);
    privacy->setObjectName(QStringLiteral("muted"));
    privacy->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(16);
    layout->addWidget(title);
    layout->addLayout(form);
    layout->addWidget(m_wrap);
    layout->addWidget(m_filmstrip);
    layout->addWidget(m_animations);
    layout->addWidget(m_rememberWindow);
    layout->addWidget(updatesTitle);
    layout->addWidget(m_autoCheckUpdates);
    layout->addLayout(updateButtons);
    layout->addWidget(m_updateStatus);
    layout->addWidget(privacy);
    layout->addWidget(buttons);
}

AppSettings SettingsDialog::settings() const
{
    AppSettings result = m_initial; // keeps lastFolder and anything not shown
    result.theme = static_cast<ThemeMode>(m_theme->currentIndex());
    result.background = static_cast<CanvasBackground>(m_background->currentIndex());
    result.wheelZooms = m_wheel->currentIndex() == 0;
    result.slideshowSeconds = m_slideshowSeconds->value();
    result.wrapNavigation = m_wrap->isChecked();
    result.showFilmstrip = m_filmstrip->isChecked();
    result.animations = m_animations->isChecked();
    result.rememberWindow = m_rememberWindow->isChecked();
    result.autoCheckUpdates = m_autoCheckUpdates->isChecked();
    return result;
}

void SettingsDialog::onUpdateCheckFinished(const UpdateInfo &info)
{
    m_checkUpdatesButton->setEnabled(true);
    m_releaseUrl = info.releaseUrl;
    switch (info.state) {
    case UpdateInfo::State::UpToDate:
        m_updateStatus->setText(
            tr("You're up to date — version %1 is the latest release.")
                .arg(QCoreApplication::applicationVersion()));
        break;
    case UpdateInfo::State::UpdateAvailable:
        m_updateStatus->setText(
            tr("Update available: version %1 (you have %2). Open the release "
               "page to download it — ShutterSight never installs anything "
               "by itself.")
                .arg(info.latestVersion, QCoreApplication::applicationVersion()));
        m_openReleaseButton->show();
        break;
    case UpdateInfo::State::NoReleases:
        m_updateStatus->setText(
            tr("No releases have been published yet, so there is nothing "
               "newer to download. You're on version %1.")
                .arg(QCoreApplication::applicationVersion()));
        break;
    case UpdateInfo::State::Failed:
        m_updateStatus->setText(
            tr("Couldn't check for updates. You may be offline, or GitHub "
               "may be rate-limiting — try again later."));
        break;
    }
}
