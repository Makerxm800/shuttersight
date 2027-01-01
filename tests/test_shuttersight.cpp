#include "ImageLibrary.h"
#include "MainWindow.h"
#include "Settings.h"
#include "SettingsDialog.h"
#include "Theme.h"
#include "UpdateChecker.h"
#include "ViewMath.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFontDatabase>
#include <QImage>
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
        settings.styleId = QStringLiteral("ocean");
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
        QCOMPARE(loaded.styleId, QStringLiteral("ocean"));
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
    void corruptSettingsFallBack()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dir.path());
        QCoreApplication::setOrganizationName(QStringLiteral("ShutterSightTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ShutterSightTest"));
        QSettings store;
        store.setValue(QStringLiteral("theme"), 99);
        store.setValue(QStringLiteral("background"), -7);
        store.setValue(QStringLiteral("slideshowSeconds"), QStringLiteral("abc"));
        store.setValue(QStringLiteral("styleId"), QStringLiteral("not-a-style"));
        store.setValue(QStringLiteral("wrapNavigation"), QStringLiteral("maybe"));
        store.setValue(QStringLiteral("lastFolder"), QString(9000, QLatin1Char('x')));
        store.sync();

        const AppSettings loaded = AppSettings::load();
        QCOMPARE(loaded.theme, ThemeMode::System);
        QCOMPARE(loaded.background, CanvasBackground::Dark);
        QCOMPARE(loaded.slideshowSeconds, 4);
        QCOMPARE(loaded.styleId, QStringLiteral("amber"));
        QCOMPARE(loaded.wrapNavigation, true);
        QVERIFY(loaded.lastFolder.isEmpty());
        QCOMPARE(AppSettings::sanitizedStyleId(QStringLiteral(" Ocean ")),
                 QStringLiteral("ocean"));
    }

    void everyStyleHasDarkAndLightPalette()
    {
        for (const theme::StyleDef &def : theme::styles()) {
            QVERIFY(AppSettings::knownStyleIds().contains(def.id));
            const theme::Palette dark = theme::palette(def.id, true);
            const theme::Palette light = theme::palette(def.id, false);
            QVERIFY(dark.bg != light.bg);
            // Borders are tinted per style, not one leftover grey.
            QVERIFY(dark.border != light.border);
            QVERIFY(!theme::styleSheet(dark).contains(QStringLiteral("@")));
            QVERIFY(!theme::styleSheet(light).contains(QStringLiteral("@")));
        }
        // Unknown style id resolves to the default instead of crashing.
        QCOMPARE(theme::styleById(QStringLiteral("nope")).id,
                 QStringLiteral("amber"));
    }

    void updateAssetSelectionNeverWrongArch()
    {
        using updatecheck::assetNameFor;
        QCOMPARE(assetNameFor(QStringLiteral("windows"), QStringLiteral("x86_64")),
                 QStringLiteral("ShutterSight-windows-x64.zip"));
        QCOMPARE(assetNameFor(QStringLiteral("windows"), QStringLiteral("i386")),
                 QStringLiteral("ShutterSight-windows-x86.zip"));
        QVERIFY(assetNameFor(QStringLiteral("windows"), QStringLiteral("arm64")).isEmpty());
        QCOMPARE(assetNameFor(QStringLiteral("macos"), QStringLiteral("arm64")),
                 QStringLiteral("ShutterSight-macos.dmg"));
        QCOMPARE(assetNameFor(QStringLiteral("linux"), QStringLiteral("x86_64")),
                 QStringLiteral("ShutterSight-linux-x64.tar.gz"));
        QVERIFY(assetNameFor(QStringLiteral("linux"), QStringLiteral("arm64")).isEmpty());
    }

    void updateResponsePicksExactAsset()
    {
        const QByteArray body =
            "{\"tag_name\":\"v2.1.0\","
            "\"html_url\":\"https://github.com/Makerxm800/shuttersight/releases/tag/v2.1.0\","
            "\"assets\":["
            "{\"name\":\"ShutterSight-windows-x64.zip\",\"size\":100,"
            "\"digest\":\"sha256:abc\","
            "\"browser_download_url\":\"https://github.com/Makerxm800/shuttersight/releases/download/v2.1.0/ShutterSight-windows-x64.zip\"},"
            "{\"name\":\"ShutterSight-windows-x86.zip\",\"size\":90,"
            "\"digest\":\"sha256:def\","
            "\"browser_download_url\":\"https://github.com/Makerxm800/shuttersight/releases/download/v2.1.0/ShutterSight-windows-x86.zip\"}]}";
        const UpdateInfo x86 = updatecheck::evaluateReleaseResponse(
            200, body, QStringLiteral("2.0.1"),
            QStringLiteral("ShutterSight-windows-x86.zip"));
        QCOMPARE(x86.state, UpdateInfo::State::UpdateAvailable);
        QCOMPARE(x86.assetName, QStringLiteral("ShutterSight-windows-x86.zip"));
        QCOMPARE(x86.assetSize, qint64(90));
        QCOMPARE(x86.assetDigest, QStringLiteral("sha256:def"));

        // A tampered download URL is never trusted.
        QByteArray evil = body;
        evil.replace("https://github.com/Makerxm800/shuttersight/releases/download/",
                     "https://example.com/");
        const UpdateInfo guarded = updatecheck::evaluateReleaseResponse(
            200, evil, QStringLiteral("2.0.1"),
            QStringLiteral("ShutterSight-windows-x64.zip"));
        QVERIFY(guarded.assetUrl.isEmpty());
    }

    void digestVerification()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("update.zip"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("shuttersight");
        file.close();
        const QString digest = QStringLiteral("sha256:")
            + QString::fromLatin1(
                  QCryptographicHash::hash(QByteArray("shuttersight"),
                                           QCryptographicHash::Sha256)
                      .toHex());
        QVERIFY(updatecheck::verifyFileDigest(path, digest));
        QVERIFY(!updatecheck::verifyFileDigest(
            path, QStringLiteral("sha256:0000")));
        QVERIFY(updatecheck::verifyFileDigest(path, QString()));
        QVERIFY(!updatecheck::verifyFileDigest(
            path, QStringLiteral("md5:abc")));
    }

    void windowsInstallScriptIsSafe()
    {
        const QString script = updatecheck::windowsInstallScript(
            QStringLiteral("C:/Users/O'Brien/update.zip"),
            QStringLiteral("C:/Apps/ShutterSight"),
            QStringLiteral("ShutterSight.exe"), 4242);
        QVERIFY(script.contains(QStringLiteral("Expand-Archive")));
        QVERIFY(script.contains(QStringLiteral("Wait-Process -Id $pidToWait")));
        QVERIFY(script.contains(QStringLiteral("$pidToWait=4242")));
        // Apostrophe in the path is PowerShell-escaped by doubling.
        QVERIFY(script.contains(QStringLiteral("O''Brien")));
        QVERIFY(script.contains(QStringLiteral("Start-Process")));
    }

    void bundledFontLoads()
    {
        for (const QString &file :
             {QStringLiteral(":/fonts/ShutterSans-Regular.ttf"),
              QStringLiteral(":/fonts/ShutterSans-SemiBold.ttf"),
              QStringLiteral(":/fonts/ShutterSans-Bold.ttf")}) {
            const int id = QFontDatabase::addApplicationFont(file);
            QVERIFY2(id >= 0, qPrintable(file));
            QVERIFY(QFontDatabase::applicationFontFamilies(id)
                        .contains(QStringLiteral("Shutter Sans")));
        }
    }

    void mainWindowSurvivesCorruptAndRapidNav()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dir.path());
        for (int i = 0; i < 3; ++i) {
            QImage image(320, 200, QImage::Format_RGB32);
            image.fill(QColor(40 + i * 60, 80, 120));
            QVERIFY(image.save(dir.filePath(
                QStringLiteral("photo-%1.png").arg(i))));
        }
        QFile corrupt(dir.filePath(QStringLiteral("broken.jpg")));
        QVERIFY(corrupt.open(QIODevice::WriteOnly));
        corrupt.write("this is not a jpeg");
        corrupt.close();

        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // Empty state first, then a folder containing a corrupt file.
        window.openPaths({dir.path()});
        QCOMPARE(window.fileCount(), 4);
        for (int i = 0; i < 24; ++i) {
            QTest::keyClick(&window, Qt::Key_Right);
            QCoreApplication::processEvents();
        }
        for (int i = 0; i < 24; ++i) {
            QTest::keyClick(&window, Qt::Key_Left);
            QCoreApplication::processEvents();
        }
        QVERIFY(window.isVisible());
        // Missing + unsupported paths stay open with a message.
        window.openPaths({dir.filePath(QStringLiteral("missing.png"))});
        QVERIFY(window.isVisible());
        window.openPaths({dir.filePath(QStringLiteral("broken.jpg"))});
        QVERIFY(window.isVisible());
    }

    void settingsPopupReopensAndFullscreenToggles()
    {
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *popup = window.findChild<SettingsPopup *>();
        QVERIFY(popup != nullptr);
        for (int i = 0; i < 5; ++i) {
            window.showSettings();
            QCoreApplication::processEvents();
            QVERIFY(popup->isPopupVisible());
            QTest::keyClick(popup, Qt::Key_Escape);
            QCoreApplication::processEvents();
            QVERIFY(!popup->isPopupVisible());
        }
        QTest::keyClick(&window, Qt::Key_F);
        QCoreApplication::processEvents();
        QTest::keyClick(&window, Qt::Key_Escape);
        QCoreApplication::processEvents();
        QVERIFY(window.isVisible());
        QVERIFY(!window.isFullScreen());
    }

};

QTEST_MAIN(TestShutterSight)
#include "test_shuttersight.moc"
