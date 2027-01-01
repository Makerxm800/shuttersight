#include "MainWindow.h"
#include "Settings.h"
#include "Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QTimer>

namespace {

// ShutterSight ships its own original font, Shutter Sans, drawn from
// scratch for this app (assets/fonts/LICENSE.txt; source in
// tools/make_shutter_sans.py), so it looks identical on Windows, macOS
// and Linux instead of inheriting the OS default such as Segoe UI.
//
// Startup must never depend on it: if a font file fails to load (bad
// resource, a platform font stack rejecting it), the app falls back to
// the system font and opens normally. A font problem must never be an
// open-then-close crash.
bool installBundledFont()
{
    const QStringList files = {QStringLiteral(":/fonts/ShutterSans-Regular.ttf"),
                               QStringLiteral(":/fonts/ShutterSans-SemiBold.ttf"),
                               QStringLiteral(":/fonts/ShutterSans-Bold.ttf")};
    QString family;
    for (const QString &file : files) {
        const int id = QFontDatabase::addApplicationFont(file);
        if (id < 0)
            continue;
        const QStringList families = QFontDatabase::applicationFontFamilies(id);
        if (!families.isEmpty() && family.isEmpty())
            family = families.first();
    }
    if (family.isEmpty())
        return false; // keep the platform font; the app still opens

    // Fallbacks only cover glyphs Shutter Sans lacks (other scripts).
    QFont::insertSubstitutions(
        family,
        {QStringLiteral("Noto Sans"), QStringLiteral("DejaVu Sans"),
         QStringLiteral("Liberation Sans"), QStringLiteral("Arial"),
         QStringLiteral("sans-serif")});

    QFont font(family);
    const int pointSize = QApplication::font().pointSize();
    font.setPointSize(pointSize > 0 ? pointSize : 10);
    QApplication::setFont(font);
    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("ShutterSight"));
    QApplication::setApplicationName(QStringLiteral("ShutterSight"));
    QApplication::setApplicationVersion(QStringLiteral("2.1.0"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/shuttersight.png")));
    installBundledFont();

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("ShutterSight — a free, private photo viewer."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(
        QStringLiteral("image-or-folder"),
        QStringLiteral("Image or folder to open (what file associations pass in)."),
        QStringLiteral("[image-or-folder]"));

    // Harness used by CI/tests to capture real screenshots and to prove
    // the packaged app starts and stays open.
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"),
        QStringLiteral("Save a PNG of the window to <path> and exit."),
        QStringLiteral("path"));
    const QCommandLineOption themeOption(
        QStringLiteral("theme"),
        QStringLiteral("Force dark, light or device theme."),
        QStringLiteral("dark|light|device"));
    const QCommandLineOption styleOption(QStringLiteral("app-style"),
                                         QStringLiteral("Force a style id."),
                                         QStringLiteral("id"));
    const QCommandLineOption infoOption(QStringLiteral("show-info"),
                                        QStringLiteral("Open with the info panel visible."));
    const QCommandLineOption settingsOption(QStringLiteral("show-settings"),
                                            QStringLiteral("Open with Settings visible."));
    const QCommandLineOption smokeOption(
        QStringLiteral("smoke-test"),
        QStringLiteral("Show the window, exercise startup, exit 0 if alive."));
    parser.addOption(screenshotOption);
    parser.addOption(themeOption);
    parser.addOption(styleOption);
    parser.addOption(infoOption);
    parser.addOption(settingsOption);
    parser.addOption(smokeOption);
    parser.process(app);

    MainWindow window;
    if (parser.isSet(styleOption))
        window.applyStyleOverride(parser.value(styleOption));
    if (parser.isSet(themeOption)) {
        const QString value = parser.value(themeOption).toLower();
        if (value == QStringLiteral("dark"))
            window.applyThemeOverride(true);
        else if (value == QStringLiteral("light"))
            window.applyThemeOverride(false);
        // "device" (or anything else) keeps the saved/system choice
    }
    if (!parser.positionalArguments().isEmpty())
        window.openPaths(parser.positionalArguments());
    if (parser.isSet(infoOption))
        window.setInfoPanelVisible(true);
    window.show();

    if (parser.isSet(settingsOption))
        QTimer::singleShot(300, &window, &MainWindow::showSettings);

    if (parser.isSet(smokeOption)) {
        // Startup regression gate: the window must come up and the
        // event loop must keep running (the reported failure was the
        // exe opening then closing immediately).
        QTimer::singleShot(900, &app, [&app, &window] {
            app.exit(window.isVisible() ? 0 : 1);
        });
    }

    if (parser.isSet(screenshotOption)) {
        const QString path = parser.value(screenshotOption);
        QTimer::singleShot(1800, &app, [&app, &window, path] {
            const bool saved = window.grab().save(path, "PNG");
            app.exit(saved ? 0 : 1);
        });
    }

    return app.exec();
}
