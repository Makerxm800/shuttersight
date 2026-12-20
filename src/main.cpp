#include "MainWindow.h"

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
void installBundledFont()
{
    const QStringList files = {QStringLiteral(":/fonts/ShutterSans-Regular.ttf"),
                               QStringLiteral(":/fonts/ShutterSans-SemiBold.ttf"),
                               QStringLiteral(":/fonts/ShutterSans-Bold.ttf")};
    QString family = QStringLiteral("Shutter Sans");
    for (const QString &file : files) {
        const int id = QFontDatabase::addApplicationFont(file);
        if (id >= 0) {
            const QStringList families =
                QFontDatabase::applicationFontFamilies(id);
            if (!families.isEmpty())
                family = families.first();
        }
    }

    // Fallbacks only cover glyphs Shutter Sans lacks (other scripts); they are
    // deliberately not the Windows UI font.
    QFont::insertSubstitutions(
        family,
        {QStringLiteral("Noto Sans"), QStringLiteral("DejaVu Sans"),
         QStringLiteral("Liberation Sans"), QStringLiteral("Arial"),
         QStringLiteral("sans-serif")});

    QFont font(family);
    font.setPointSize(QApplication::font().pointSize());
    QApplication::setFont(font);
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("ShutterSight"));
    QApplication::setApplicationName(QStringLiteral("ShutterSight"));
    QApplication::setApplicationVersion(QStringLiteral("2.0.0"));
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

    // Harness used by CI to capture real screenshots of the running app.
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"),
        QStringLiteral("Save a PNG of the window to <path> and exit."),
        QStringLiteral("path"));
    const QCommandLineOption themeOption(QStringLiteral("theme"),
                                         QStringLiteral("Force light or dark theme."),
                                         QStringLiteral("light|dark"));
    const QCommandLineOption infoOption(QStringLiteral("show-info"),
                                        QStringLiteral("Open with the info panel visible."));
    const QCommandLineOption settingsOption(QStringLiteral("show-settings"),
                                            QStringLiteral("Open with Settings visible."));
    parser.addOption(screenshotOption);
    parser.addOption(themeOption);
    parser.addOption(infoOption);
    parser.addOption(settingsOption);
    parser.process(app);

    MainWindow window;
    if (parser.isSet(themeOption))
        window.applyThemeOverride(parser.value(themeOption) == QStringLiteral("dark"));
    if (!parser.positionalArguments().isEmpty())
        window.openPaths(parser.positionalArguments());
    if (parser.isSet(infoOption))
        window.setInfoPanelVisible(true);
    window.show();

    if (parser.isSet(settingsOption))
        QTimer::singleShot(300, &window, &MainWindow::showSettings);

    if (parser.isSet(screenshotOption)) {
        const QString path = parser.value(screenshotOption);
        // Give thumbnails and transitions time to settle before grabbing.
        QTimer::singleShot(1800, &app, [&app, &window, path] {
            QWidget *target = QApplication::activeModalWidget();
            const bool saved = (target ? target->grab() : window.grab()).save(path, "PNG");
            app.exit(saved ? 0 : 1);
        });
    }

    return app.exec();
}
