#include "Settings.h"

#include <QSettings>

namespace {
ThemeMode themeFromInt(int value)
{
    switch (value) {
    case 1: return ThemeMode::Light;
    case 2: return ThemeMode::Dark;
    default: return ThemeMode::System;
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
} // namespace

AppSettings AppSettings::load()
{
    QSettings store;
    AppSettings s;
    s.theme = themeFromInt(store.value(QStringLiteral("theme"), 0).toInt());
    s.background = backgroundFromInt(store.value(QStringLiteral("background"), 0).toInt());
    s.slideshowSeconds = qBound(1, store.value(QStringLiteral("slideshowSeconds"), 4).toInt(), 60);
    s.wrapNavigation = store.value(QStringLiteral("wrapNavigation"), true).toBool();
    s.showFilmstrip = store.value(QStringLiteral("showFilmstrip"), true).toBool();
    s.animations = store.value(QStringLiteral("animations"), true).toBool();
    s.wheelZooms = store.value(QStringLiteral("wheelZooms"), true).toBool();
    s.rememberWindow = store.value(QStringLiteral("rememberWindow"), true).toBool();
    s.autoCheckUpdates = store.value(QStringLiteral("autoCheckUpdates"), false).toBool();
    s.lastFolder = store.value(QStringLiteral("lastFolder")).toString();
    return s;
}

void AppSettings::save() const
{
    QSettings store;
    store.setValue(QStringLiteral("theme"), static_cast<int>(theme));
    store.setValue(QStringLiteral("background"), static_cast<int>(background));
    store.setValue(QStringLiteral("slideshowSeconds"), slideshowSeconds);
    store.setValue(QStringLiteral("wrapNavigation"), wrapNavigation);
    store.setValue(QStringLiteral("showFilmstrip"), showFilmstrip);
    store.setValue(QStringLiteral("animations"), animations);
    store.setValue(QStringLiteral("wheelZooms"), wheelZooms);
    store.setValue(QStringLiteral("rememberWindow"), rememberWindow);
    store.setValue(QStringLiteral("autoCheckUpdates"), autoCheckUpdates);
    store.setValue(QStringLiteral("lastFolder"), lastFolder);
    store.sync();
}
