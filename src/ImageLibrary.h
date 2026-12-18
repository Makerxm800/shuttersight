#pragma once

#include <QString>
#include <QStringList>

// Everything about finding the images that belong to a folder. Kept free of
// widgets so it can be unit-tested directly.
class ImageLibrary
{
public:
    // Extensions ShutterSight can open (lower-case, without the dot). The
    // actual decoding is done by Qt, so this list matches the formats the
    // shipped Qt image plugins provide.
    static QStringList supportedExtensions();
    static bool isSupportedImage(const QString &path);

    // All supported images directly inside `folderPath`, sorted the way a
    // person expects (img2 before img10). Hidden files are skipped.
    static QStringList scanFolder(const QString &folderPath);

    // "12.4 MB" style formatting for the info panel.
    static QString humanFileSize(qint64 bytes);
};
