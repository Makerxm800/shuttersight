#include "Settings.h"

#include <QSettings>
#include <QVariant>

namespace {
ThemeMode themeFromInt(int value)
{
    switch (value) {
    case 1: return ThemeMode::Light;
    case 2: return ThemeMode::Dark;
    default: return ThemeMode::System; // 0 and anything corrupt
    }
}

CanvasBackground backgroundFromInt(int value)
{
    switch (value) {
    case 1: return CanvasBackground::Light;
    case 2: return CanvasBackground::Checkerboard;
    default: return CanvasBackground::Dark;
    }
}

// A stored value of the wrong type (e.g. a string where a number belongs,
// from a hand-edited registry/config) must not become a wild number.
int intValue(const QSettings &store, const QString &key, int fallback)
{
    const QVariant value = store.value(key, fallback);
    bool ok = false;
    const int result = value.toInt(&ok);
    return ok ? result : fallback;
}

bool boolValue(const QSettings &store, const QString &key, bool fallback)
{
    const QVariant value = store.value(key, fallback);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    if (value.typeId() == QMetaType::Bool)
#else
    if (value.type() == QVariant::Bool)
#endif
        return value.toBool();
    // Accept the 0/1 and "true"/"false" forms QSettings itself writes.
    const QString text = value.toString().trimmed().toLower();
    if (text == QStringLiteral("true") || text == QStringLiteral("1"))
        return true;
    if (text == QStringLiteral("false") || text == QStringLiteral("0"))
        return false;
    return fallback;
}
} // namespace

QStringList AppSettings::knownStyleIds()
{
    return {QStringLiteral("amber"),   QStringLiteral("ocean"),
            QStringLiteral("meadow"),  QStringLiteral("sunset"),
            QStringLiteral("crimson"), QStringLiteral("violet"),
            QStringLiteral("graphite"), QStringLiteral("ice"),
            QStringLiteral("rose")};
}

QString AppSettings::sanitizedStyleId(const QString &id)
{
    const QString clean = id.trimmed().toLower();
    return knownStyleIds().contains(clean) ? clean : QStringLiteral("amber");
}

AppSettings AppSettings::load()
{
    QSettings store;
    AppSettings s;
    s.theme = themeFromInt(intValue(store, QStringLiteral("theme"), 0));
    s.styleId = sanitizedStyleId(store.value(QStringLiteral("styleId")).toString());
    s.background = backgroundFromInt(intValue(store, QStringLiteral("background"), 0));
    s.slideshowSeconds =
        qBound(1, intValue(store, QStringLiteral("slideshowSeconds"), 4), 60);
    s.wrapNavigation = boolValue(store, QStringLiteral("wrapNavigation"), true);
    s.showFilmstrip = boolValue(store, QStringLiteral("showFilmstrip"), true);
    s.animations = boolValue(store, QStringLiteral("animations"), true);
    s.wheelZooms = boolValue(store, QStringLiteral("wheelZooms"), true);
    s.rememberWindow = boolValue(store, QStringLiteral("rememberWindow"), true);
    s.autoCheckUpdates = boolValue(store, QStringLiteral("autoCheckUpdates"), false);
    s.lastFolder = store.value(QStringLiteral("lastFolder")).toString();
    if (s.lastFolder.size() > 4096)
        s.lastFolder.clear();
    return s;
}

void AppSettings::save() const
{
    QSettings store;
    store.setValue(QStringLiteral("theme"), static_cast<int>(theme));
    store.setValue(QStringLiteral("styleId"), sanitizedStyleId(styleId));
    store.setValue(QStringLiteral("background"), static_cast<int>(background));
    store.setValue(QStringLiteral("slideshowSeconds"),
                   qBound(1, slideshowSeconds, 60));
    store.setValue(QStringLiteral("wrapNavigation"), wrapNavigation);
    store.setValue(QStringLiteral("showFilmstrip"), showFilmstrip);
    store.setValue(QStringLiteral("animations"), animations);
    store.setValue(QStringLiteral("wheelZooms"), wheelZooms);
    store.setValue(QStringLiteral("rememberWindow"), rememberWindow);
    store.setValue(QStringLiteral("autoCheckUpdates"), autoCheckUpdates);
    store.setValue(QStringLiteral("lastFolder"), lastFolder);
    store.sync();
}
