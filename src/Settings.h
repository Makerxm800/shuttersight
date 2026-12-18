#pragma once

#include <QString>

enum class ThemeMode { System, Light, Dark };
enum class CanvasBackground { Dark, Light, Checkerboard };

// Every user-facing preference, persisted with QSettings (registry on
// Windows, plist on macOS, ~/.config on Linux). Nothing leaves the device.
struct AppSettings
{
    ThemeMode theme = ThemeMode::System;
    CanvasBackground background = CanvasBackground::Dark;
    int slideshowSeconds = 4;
    bool wrapNavigation = true;
    bool showFilmstrip = true;
    bool animations = true;
    bool wheelZooms = true;      // false: the wheel steps through the folder
    bool rememberWindow = true;  // restore size/position on launch
    bool autoCheckUpdates = false; // opt-in only; manual check is the default
    QString lastFolder;

    static AppSettings load();
    void save() const;
};
