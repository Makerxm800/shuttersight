#include "ImageLibrary.h"
#include "Settings.h"
#include "UpdateChecker.h"
#include "ViewMath.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class TestShutterSight : public QObject
{
    Q_OBJECT

private slots:
    void fitScaleFitsInsideViewport()
    {
        // Wide image in a square viewport: width is the limit.
        QCOMPARE(viewmath::fitScale(QSize(2000, 1000), QSize(1000, 1000), 0), 0.5);
        // Tall image: height is the limit.
        QCOMPARE(viewmath::fitScale(QSize(1000, 2000), QSize(1000, 1000), 0), 0.5);
        // Small image scales up to fill.
        QCOMPARE(viewmath::fitScale(QSize(100, 100), QSize(1000, 500), 0), 5.0);
        // Rotated 90 degrees the dimensions swap.
        QCOMPARE(viewmath::fitScale(QSize(2000, 1000), QSize(1000, 1000), 90), 0.5);
        QCOMPARE(viewmath::fitScale(QSize(2000, 500), QSize(1000, 1000), 90), 0.5);
        // Degenerate inputs never divide by zero.
        QCOMPARE(viewmath::fitScale(QSize(), QSize(100, 100), 0), 1.0);
        QCOMPARE(viewmath::fitScale(QSize(100, 100), QSize(), 0), 1.0);
    }

    void clampScaleBounds()
    {
        QCOMPARE(viewmath::clampScale(0.0001), 0.02);
        QCOMPARE(viewmath::clampScale(1000.0), 32.0);
        QCOMPARE(viewmath::clampScale(1.5), 1.5);
    }

    void steppedIndexWrapsAndClamps()
    {
        QCOMPARE(viewmath::steppedIndex(0, 5, 1, true), 1);
        QCOMPARE(viewmath::steppedIndex(4, 5, 1, true), 0);   // wraps forward
        QCOMPARE(viewmath::steppedIndex(0, 5, -1, true), 4);  // wraps backward
        QCOMPARE(viewmath::steppedIndex(4, 5, 1, false), 4);  // stops at end
        QCOMPARE(viewmath::steppedIndex(0, 5, -1, false), 0); // stops at start
        QCOMPARE(viewmath::steppedIndex(-1, 5, 1, true), 0);
        QCOMPARE(viewmath::steppedIndex(0, 0, 1, true), -1);
    }

    void supportedImageDetection()
    {
        QVERIFY(ImageLibrary::isSupportedImage(QStringLiteral("photo.JPG")));
        QVERIFY(ImageLibrary::isSupportedImage(QStringLiteral("/a/b/pic.webp")));
        QVERIFY(ImageLibrary::isSupportedImage(QStringLiteral("anim.gif")));
        QVERIFY(!ImageLibrary::isSupportedImage(QStringLiteral("notes.txt")));
        QVERIFY(!ImageLibrary::isSupportedImage(QStringLiteral("archive.zip")));
        QVERIFY(!ImageLibrary::isSupportedImage(QStringLiteral("noextension")));
    }

    void scanFolderSortsNaturallyAndFilters()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QStringList names = {QStringLiteral("img10.jpg"), QStringLiteral("img2.jpg"),
                                   QStringLiteral("IMG1.png"), QStringLiteral("readme.txt"),
                                   QStringLiteral("photo.webp")};
        for (const QString &name : names) {
            QFile file(dir.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("x");
        }
        QDir(dir.path()).mkdir(QStringLiteral("subfolder.jpg")); // a directory, not a file

        const QStringList found = ImageLibrary::scanFolder(dir.path());
        QCOMPARE(found.size(), 4);
        QCOMPARE(QFileInfo(found.at(0)).fileName(), QStringLiteral("IMG1.png"));
        QCOMPARE(QFileInfo(found.at(1)).fileName(), QStringLiteral("img2.jpg"));
        QCOMPARE(QFileInfo(found.at(2)).fileName(), QStringLiteral("img10.jpg"));
        QCOMPARE(QFileInfo(found.at(3)).fileName(), QStringLiteral("photo.webp"));

        QVERIFY(ImageLibrary::scanFolder(dir.filePath(QStringLiteral("missing"))).isEmpty());
    }

    void settingsRoundTrip()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dir.path());
        QCoreApplication::setOrganizationName(QStringLiteral("ShutterSightTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ShutterSightTest"));

        AppSettings settings;
        settings.theme = ThemeMode::Light;
        settings.background = CanvasBackground::Checkerboard;
        settings.slideshowSeconds = 9;
        settings.wrapNavigation = false;
        settings.showFilmstrip = false;
        settings.animations = false;
        settings.wheelZooms = false;
        settings.rememberWindow = false;
        settings.autoCheckUpdates = true;
        settings.lastFolder = QStringLiteral("/photos");
        settings.save();

        const AppSettings loaded = AppSettings::load();
        QCOMPARE(loaded.theme, ThemeMode::Light);
        QCOMPARE(loaded.background, CanvasBackground::Checkerboard);
        QCOMPARE(loaded.slideshowSeconds, 9);
        QCOMPARE(loaded.wrapNavigation, false);
        QCOMPARE(loaded.showFilmstrip, false);
        QCOMPARE(loaded.animations, false);
        QCOMPARE(loaded.wheelZooms, false);
        QCOMPARE(loaded.rememberWindow, false);
        QCOMPARE(loaded.autoCheckUpdates, true);
        QCOMPARE(loaded.lastFolder, QStringLiteral("/photos"));
    }

    void versionComparison()
    {
        using updatecheck::compareVersions;
        QCOMPARE(compareVersions(QStringLiteral("1.0.0"), QStringLiteral("1.0.0")), 0);
        QCOMPARE(compareVersions(QStringLiteral("v1.0.0"), QStringLiteral("1.0")), 0);
        QVERIFY(compareVersions(QStringLiteral("1.0.1"), QStringLiteral("1.0.0")) > 0);
        QVERIFY(compareVersions(QStringLiteral("1.2.0"), QStringLiteral("1.10.0")) < 0);
        QVERIFY(compareVersions(QStringLiteral("2.0.0"), QStringLiteral("1.9.9")) > 0);
        QVERIFY(compareVersions(QStringLiteral("1.0.0-beta"), QStringLiteral("1.0.0")) < 0);
        QVERIFY(compareVersions(QStringLiteral("1.0.0"), QStringLiteral("1.0.0-beta")) > 0);
        QCOMPARE(compareVersions(QStringLiteral("1.0.0+build5"), QStringLiteral("1.0.0")), 0);
        QVERIFY(updatecheck::isValidVersion(QStringLiteral("v1.2.3")));
        QVERIFY(!updatecheck::isValidVersion(QStringLiteral("latest")));
        QVERIFY(!updatecheck::isValidVersion(QString()));
    }

    void updateResponseParsing()
    {
        using updatecheck::evaluateReleaseResponse;
        const QByteArray newer =
            "{\"tag_name\":\"v1.1.0\","
            "\"html_url\":\"https://github.com/Makerxm800/shuttersight/releases/tag/v1.1.0\"}";
        const UpdateInfo update = evaluateReleaseResponse(200, newer, QStringLiteral("1.0.0"));
        QCOMPARE(update.state, UpdateInfo::State::UpdateAvailable);
        QCOMPARE(update.latestVersion, QStringLiteral("1.1.0"));
        QCOMPARE(update.releaseUrl,
                 QStringLiteral("https://github.com/Makerxm800/shuttersight/releases/tag/v1.1.0"));

        const UpdateInfo current = evaluateReleaseResponse(200, newer, QStringLiteral("1.1.0"));
        QCOMPARE(current.state, UpdateInfo::State::UpToDate);

        // No release published yet: GitHub 404 is a normal state.
        QCOMPARE(evaluateReleaseResponse(404, "{}", QStringLiteral("1.0.0")).state,
                 UpdateInfo::State::NoReleases);
        // Rate limit / offline / garbage never claim an update exists.
        QCOMPARE(evaluateReleaseResponse(403, "{}", QStringLiteral("1.0.0")).state,
                 UpdateInfo::State::Failed);
        QCOMPARE(evaluateReleaseResponse(0, QByteArray(), QStringLiteral("1.0.0")).state,
                 UpdateInfo::State::Failed);
        QCOMPARE(evaluateReleaseResponse(200, "not json", QStringLiteral("1.0.0")).state,
                 UpdateInfo::State::Failed);
        QCOMPARE(evaluateReleaseResponse(200, "{\"tag_name\":\"nightly\"}",
                                         QStringLiteral("1.0.0")).state,
                 UpdateInfo::State::Failed);

        // A tampered html_url never sends the user off-repo.
        const QByteArray evil =
            "{\"tag_name\":\"v9.9.9\",\"html_url\":\"https://example.com/evil\"}";
        const UpdateInfo guarded = evaluateReleaseResponse(200, evil, QStringLiteral("1.0.0"));
        QCOMPARE(guarded.state, UpdateInfo::State::UpdateAvailable);
        QCOMPARE(guarded.releaseUrl, updatecheck::releasesPageUrl());
    }

    void humanFileSizeFormats()
    {
        QVERIFY(!ImageLibrary::humanFileSize(0).isEmpty());
        QVERIFY(ImageLibrary::humanFileSize(5 * 1024 * 1024).contains(QStringLiteral("5")));
    }
};

QTEST_MAIN(TestShutterSight)
#include "test_shuttersight.moc"
