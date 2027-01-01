#pragma once

#include <QString>
#include <QStringList>

// Order is the persisted format from v2.0.1 (System=0, Light=1, Dark=2);
// the UI presents them Dark / Light / Device. Do not reorder.
enum class ThemeMode { System, Light, Dark };
enum class CanvasBackground { Dark, Light, Checkerboard };

// Every user-facing preference, persisted with QSettings (registry on
// Windows, plist on macOS, ~/.config on Linux). Nothing leaves the device.
// load() validates every value: corrupt or hand-edited settings (bad enum
// numbers, out-of-range numbers, unknown style ids, wrong types) fall
// back to safe defaults instead of crashing or opening off-screen.
struct AppSettings
{
    ThemeMode theme = ThemeMode::System;
    QString styleId = QStringLiteral("amber"); // see theme::styles()
    CanvasBackground background = CanvasBackground::Dark;
    int slideshowSeconds = 4;
    bool wrapNavigation = true;
    bool showFilmstrip = true;
    bool animations = true;
    bool wheelZooms = true;       // false: the wheel steps through the folder
    bool rememberWindow = true;   // restore size/position on launch
    bool autoCheckUpdates = false; // opt-in only; manual check is the default
    QString lastFolder;

    static AppSettings load();
    void save() const;

    // Style ids this build knows; anything else in stored settings is
    // treated as corrupt and replaced with the default style.
    static QStringList knownStyleIds();
    static QString sanitizedStyleId(const QString &id);
};
