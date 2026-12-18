#include "ImageLibrary.h"

#include <QCollator>
#include <algorithm>
#include <QDir>
#include <QFileInfo>
#include <QLocale>

QStringList ImageLibrary::supportedExtensions()
{
    return {QStringLiteral("png"),  QStringLiteral("jpg"), QStringLiteral("jpeg"),
            QStringLiteral("bmp"),  QStringLiteral("gif"), QStringLiteral("webp"),
            QStringLiteral("tif"),  QStringLiteral("tiff"), QStringLiteral("ico"),
            QStringLiteral("svg"),  QStringLiteral("avif"), QStringLiteral("heic"),
            QStringLiteral("heif"), QStringLiteral("jxl"), QStringLiteral("pbm"),
            QStringLiteral("pgm"),  QStringLiteral("ppm"), QStringLiteral("xbm"),
            QStringLiteral("xpm")};
}

bool ImageLibrary::isSupportedImage(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return supportedExtensions().contains(suffix);
}

QStringList ImageLibrary::scanFolder(const QString &folderPath)
{
    QDir dir(folderPath);
    if (!dir.exists())
        return {};

    QStringList filters;
    for (const QString &ext : supportedExtensions())
        filters << QStringLiteral("*.") + ext;

    const QFileInfoList entries = dir.entryInfoList(
        filters, QDir::Files | QDir::Readable | QDir::NoDotAndDotDot, QDir::NoSort);

    QStringList paths;
    paths.reserve(entries.size());
    for (const QFileInfo &entry : entries)
        paths.append(entry.absoluteFilePath());

    // Natural sort: numbers compare by value, case-insensitively, so a
    // camera roll reads in the order it was shot.
    QCollator collator(QLocale::system().name() == QStringLiteral("C")
                           ? QLocale(QLocale::English)
                           : QLocale::system());
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(paths.begin(), paths.end(), [&collator](const QString &a, const QString &b) {
        return collator.compare(QFileInfo(a).fileName(), QFileInfo(b).fileName()) < 0;
    });
    return paths;
}

QString ImageLibrary::humanFileSize(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}
