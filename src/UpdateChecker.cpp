#include "UpdateChecker.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QSysInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

namespace updatecheck {

QString releasesPageUrl()
{
    return QStringLiteral("https://github.com/Makerxm800/shuttersight/releases");
}

namespace {

// Splits "v1.2.3-beta.1+build" into core numbers and pre-release text.
// Returns false when the core is not plain dot-separated numbers.
bool parseVersion(const QString &version, QList<int> *core, QString *preRelease)
{
    QString text = version.trimmed();
    if (text.startsWith(QLatin1Char('v')) || text.startsWith(QLatin1Char('V')))
        text.remove(0, 1);

    const int plus = text.indexOf(QLatin1Char('+'));
    if (plus >= 0)
        text.truncate(plus); // build metadata never affects ordering

    QString coreText = text;
    QString pre;
    const int dash = text.indexOf(QLatin1Char('-'));
    if (dash >= 0) {
        coreText = text.left(dash);
        pre = text.mid(dash + 1);
        if (pre.isEmpty())
            return false;
    }
    if (coreText.isEmpty())
        return false;

    QList<int> parts;
    for (const QString &piece : coreText.split(QLatin1Char('.'))) {
        bool ok = false;
        const int value = piece.toInt(&ok);
        if (!ok || value < 0 || piece.isEmpty())
            return false;
        parts.append(value);
    }
    if (core)
        *core = parts;
    if (preRelease)
        *preRelease = pre;
    return true;
}

} // namespace

bool isValidVersion(const QString &version)
{
    return parseVersion(version, nullptr, nullptr);
}

int compareVersions(const QString &a, const QString &b)
{
    QList<int> coreA;
    QList<int> coreB;
    QString preA;
    QString preB;
    const bool okA = parseVersion(a, &coreA, &preA);
    const bool okB = parseVersion(b, &coreB, &preB);
    if (!okA || !okB)
        return okA == okB ? 0 : (okA ? 1 : -1);

    const int count = qMax(coreA.size(), coreB.size());
    for (int i = 0; i < count; ++i) {
        const int va = i < coreA.size() ? coreA.at(i) : 0;
        const int vb = i < coreB.size() ? coreB.at(i) : 0;
        if (va != vb)
            return va < vb ? -1 : 1;
    }

    // Same core: a release beats its own pre-releases (1.0.0 > 1.0.0-beta).
    if (preA.isEmpty() != preB.isEmpty())
        return preA.isEmpty() ? 1 : -1;
    if (preA == preB)
        return 0;
    return preA < preB ? -1 : 1;
}

QString assetNameFor(const QString &os, const QString &arch)
{
    const QString a = arch.toLower();
    if (os == QStringLiteral("windows")) {
        if (a == QStringLiteral("x86_64") || a == QStringLiteral("amd64")
            || a == QStringLiteral("x64"))
            return QStringLiteral("ShutterSight-windows-x64.zip");
        if (a == QStringLiteral("i386") || a == QStringLiteral("i686")
            || a == QStringLiteral("x86"))
            return QStringLiteral("ShutterSight-windows-x86.zip");
        return QString(); // e.g. Windows ARM: no safe asset, say so
    }
    if (os == QStringLiteral("macos"))
        return QStringLiteral("ShutterSight-macos.dmg"); // universal build
    if (os == QStringLiteral("linux")) {
        if (a == QStringLiteral("x86_64") || a == QStringLiteral("amd64"))
            return QStringLiteral("ShutterSight-linux-x64.tar.gz");
        return QString();
    }
    return QString();
}

QString currentAssetName()
{
    // Build architecture, not the host's: a 32-bit build running on
    // 64-bit Windows must update to the 32-bit zip, never the 64-bit one.
    const QString arch = QSysInfo::buildCpuArchitecture();
#if defined(Q_OS_WIN)
    return assetNameFor(QStringLiteral("windows"), arch);
#elif defined(Q_OS_MACOS)
    return assetNameFor(QStringLiteral("macos"), arch);
#elif defined(Q_OS_LINUX)
    return assetNameFor(QStringLiteral("linux"), arch);
#else
    return QString();
#endif
}

bool verifyFileDigest(const QString &path, const QString &digest)
{
    if (digest.isEmpty())
        return true; // GitHub published none; caller still checks size
    const QString prefix = QStringLiteral("sha256:");
    if (!digest.startsWith(prefix))
        return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return false;
    return QString::fromLatin1(hash.result().toHex())
        == digest.mid(prefix.size()).trimmed().toLower();
}

QString windowsInstallScript(const QString &zipPath, const QString &appDir,
                             const QString &exeName, qint64 pid)
{
    const auto quote = [](QString value) {
        return QStringLiteral("'") + value.replace(QLatin1Char('\''),
                                                   QStringLiteral("''"))
            + QStringLiteral("'");
    };
    // Runs hidden after ShutterSight exits: unpack to a staging folder,
    // verify the new exe is really there, copy over this folder (same
    // portable folder, settings untouched), relaunch, clean up. Any
    // failure relaunches the old copy instead of leaving nothing.
    return QString::fromLatin1(R"PS($ErrorActionPreference='Stop'
$zip=%1; $dir=%2; $exe=%3; $pidToWait=%4
try { Wait-Process -Id $pidToWait -Timeout 60 -ErrorAction SilentlyContinue } catch {}
Start-Sleep -Milliseconds 400
$stage=Join-Path $env:TEMP ('shuttersight-update-'+[guid]::NewGuid().ToString('N'))
try {
  Expand-Archive -LiteralPath $zip -DestinationPath $stage -Force
  if (-not (Test-Path -LiteralPath (Join-Path $stage $exe))) { throw 'new exe missing' }
  Copy-Item -Path (Join-Path $stage '*') -Destination $dir -Recurse -Force
} catch {
  Start-Process -FilePath (Join-Path $dir $exe)
  exit 1
} finally {
  Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
  Remove-Item -LiteralPath $zip -Force -ErrorAction SilentlyContinue
}
Start-Process -FilePath (Join-Path $dir $exe)
)PS")
        .arg(quote(zipPath), quote(appDir), quote(exeName))
        .arg(pid);
}

UpdateInfo evaluateReleaseResponse(int httpStatus, const QByteArray &body,
                                   const QString &currentVersion)
{
    return evaluateReleaseResponse(httpStatus, body, currentVersion,
                                   currentAssetName());
}

UpdateInfo evaluateReleaseResponse(int httpStatus, const QByteArray &body,
                                   const QString &currentVersion,
                                   const QString &wantedAsset)
{
    UpdateInfo info;
    info.releaseUrl = releasesPageUrl();

    if (httpStatus == 404) {
        // GitHub answers 404 when a repo has published no release yet.
        // That is a normal state, not an error to scare the user with.
        info.state = UpdateInfo::State::NoReleases;
        return info;
    }
    if (httpStatus != 200) {
        // Offline (0), rate limit (403/429), server trouble (5xx), ...
        info.state = UpdateInfo::State::Failed;
        return info;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isObject()) {
        info.state = UpdateInfo::State::Failed;
        return info;
    }
    const QJsonObject release = doc.object();
    QString tag = release.value(QStringLiteral("tag_name")).toString().trimmed();
    if (!isValidVersion(tag)) {
        info.state = UpdateInfo::State::Failed;
        return info;
    }
    if (tag.startsWith(QLatin1Char('v')) || tag.startsWith(QLatin1Char('V')))
        tag.remove(0, 1);
    info.latestVersion = tag;

    // Only ever open a page on this repo's own releases area; anything
    // unexpected in the response falls back to the releases index.
    const QString htmlUrl = release.value(QStringLiteral("html_url")).toString();
    if (htmlUrl.startsWith(QStringLiteral("https://github.com/Makerxm800/shuttersight/releases/")))
        info.releaseUrl = htmlUrl;

    // Pick exactly this platform/architecture's asset. A download URL is
    // only trusted under this repo's own releases area.
    if (!wantedAsset.isEmpty()) {
        const QJsonArray assets = release.value(QStringLiteral("assets")).toArray();
        for (const QJsonValue &value : assets) {
            const QJsonObject asset = value.toObject();
            if (asset.value(QStringLiteral("name")).toString() != wantedAsset)
                continue;
            const QString url =
                asset.value(QStringLiteral("browser_download_url")).toString();
            if (!url.startsWith(QStringLiteral(
                    "https://github.com/Makerxm800/shuttersight/releases/download/")))
                break;
            info.assetName = wantedAsset;
            info.assetUrl = url;
            info.assetSize = qint64(asset.value(QStringLiteral("size")).toDouble());
            info.assetDigest = asset.value(QStringLiteral("digest")).toString();
            break;
        }
    }

    info.state = compareVersions(tag, currentVersion) > 0
        ? UpdateInfo::State::UpdateAvailable
        : UpdateInfo::State::UpToDate;
    return info;
}

} // namespace updatecheck

UpdateChecker::UpdateChecker(QObject *parent)
    : QObject(parent)
{
}

void UpdateChecker::checkForUpdates()
{
    if (m_reply)
        return;
    if (!m_network)
        m_network = new QNetworkAccessManager(this);

    QNetworkRequest request(
        QUrl(QStringLiteral("https://api.github.com/repos/Makerxm800/shuttersight/releases/latest")));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("ShutterSight/%1").arg(QCoreApplication::applicationVersion()));
    // Never follow a redirect somewhere unexpected with the user's click.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    m_reply = m_network->get(request);

    // A stuck connection must end in an honest "couldn't check", not a
    // spinner forever.
    auto *timeout = new QTimer(m_reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, m_reply, &QNetworkReply::abort);
    timeout->start(15000);

    connect(m_reply, &QNetworkReply::finished, this, &UpdateChecker::handleReply);
}

void UpdateChecker::handleReply()
{
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    if (!reply)
        return;

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    const UpdateInfo info = updatecheck::evaluateReleaseResponse(
        status, body, QCoreApplication::applicationVersion());
    reply->deleteLater();
    emit finished(info);
}

void UpdateChecker::downloadUpdate(const UpdateInfo &info)
{
    if (m_downloadReply)
        return;
    if (info.assetUrl.isEmpty() || info.assetName.isEmpty()) {
        emit downloadFailed(
            tr("There is no download for this platform in the latest release."));
        return;
    }
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    m_pendingDownload = info;

    QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath();
    dir += QStringLiteral("/ShutterSight-update");
    QDir().mkpath(dir);
    m_downloadPath = dir + QLatin1Char('/') + info.assetName;
    QFile::remove(m_downloadPath);

    QNetworkRequest request{QUrl(info.assetUrl)};
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("ShutterSight/%1")
                          .arg(QCoreApplication::applicationVersion()));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    m_downloadReply = m_network->get(request);
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this,
            &UpdateChecker::downloadProgress);
    connect(m_downloadReply, &QNetworkReply::finished, this,
            &UpdateChecker::handleDownloadFinished);
}

void UpdateChecker::cancelDownload()
{
    if (m_downloadReply)
        m_downloadReply->abort();
}

void UpdateChecker::handleDownloadFinished()
{
    QNetworkReply *reply = m_downloadReply;
    m_downloadReply = nullptr;
    if (!reply)
        return;
    const QByteArray body = reply->readAll();
    const QNetworkReply::NetworkError error = reply->error();
    reply->deleteLater();

    if (error != QNetworkReply::NoError) {
        QFile::remove(m_downloadPath);
        emit downloadFailed(error == QNetworkReply::OperationCanceledError
                                ? tr("Download cancelled.")
                                : tr("The update download failed. Your current "
                                     "version is untouched — try again later."));
        return;
    }
    if (m_pendingDownload.assetSize > 0
        && body.size() != m_pendingDownload.assetSize) {
        QFile::remove(m_downloadPath);
        emit downloadFailed(tr("The update download was incomplete, so it "
                               "was discarded. Your current version is "
                               "untouched."));
        return;
    }
    QFile file(m_downloadPath);
    if (!file.open(QIODevice::WriteOnly) || file.write(body) != body.size()) {
        file.close();
        QFile::remove(m_downloadPath);
        emit downloadFailed(tr("Couldn't save the update download on this "
                               "device. Your current version is untouched."));
        return;
    }
    file.close();
    if (!updatecheck::verifyFileDigest(m_downloadPath, m_pendingDownload.assetDigest)) {
        QFile::remove(m_downloadPath);
        emit downloadFailed(tr("The update download didn't match GitHub's "
                               "checksum, so it was discarded. Your current "
                               "version is untouched."));
        return;
    }
    emit downloadFinished(m_downloadPath);
}
