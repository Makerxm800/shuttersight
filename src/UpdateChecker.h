#pragma once

#include <QObject>
#include <QString>

// Update check + silent in-place update, the same system as his other
// apps: ask GitHub's official API for the latest release, download the
// exact asset for this platform/architecture (never a wrong-arch
// fallback), verify size and SHA-256 digest when GitHub provides one,
// show progress, then replace this copy in place and relaunch — a
// portable zip stays a portable folder, settings survive. Where a
// silent replace is not possible (macOS disk image, unwritable folder)
// it says so plainly and offers the release page instead of faking it.
struct UpdateInfo
{
    enum class State {
        UpToDate,        // latest release is this version (or older)
        UpdateAvailable, // a newer release exists
        NoReleases,      // repo has published no release yet (HTTP 404)
        Failed,          // offline, rate-limited, bad response, ...
    };

    State state = State::Failed;
    QString latestVersion; // e.g. "2.1.0", without the leading "v"
    QString releaseUrl;    // GitHub release page (fallback route)
    QString assetName;     // exact asset for this platform/arch, if any
    QString assetUrl;      // download URL for that asset
    qint64 assetSize = 0;
    QString assetDigest;   // "sha256:<hex>" when GitHub provides it
};

namespace updatecheck {

// Semver-ish comparison: leading "v" is ignored, missing parts count as 0,
// build metadata ("+...") is ignored, and a pre-release ("-beta") sorts
// before the same release version. Returns <0, 0 or >0.
int compareVersions(const QString &a, const QString &b);
bool isValidVersion(const QString &version);

// The one asset this build may install. `os` is "windows"/"macos"/"linux",
// `arch` the architecture this binary was built for ("x86_64"/"i386"/...).
// Empty when there is no safe asset for that combination — the caller
// must then say so honestly, never substitute another architecture.
QString assetNameFor(const QString &os, const QString &arch);
QString currentAssetName(); // assetNameFor(this platform, build arch)

// Turns an api.github.com "latest release" response into an UpdateInfo,
// picking only `wantedAsset` from the release assets and only trusting
// download URLs under this repo's own releases area. Pure function, unit
// tested without any network.
UpdateInfo evaluateReleaseResponse(int httpStatus, const QByteArray &body,
                                   const QString &currentVersion,
                                   const QString &wantedAsset);
UpdateInfo evaluateReleaseResponse(int httpStatus, const QByteArray &body,
                                   const QString &currentVersion);

QString releasesPageUrl();

// SHA-256 check for a downloaded file. An empty digest means GitHub did
// not publish one; size is still checked by the caller.
bool verifyFileDigest(const QString &path, const QString &digest);

// The Windows helper that waits for this process to exit, unpacks the
// downloaded zip over the app folder and relaunches. Pure string builder
// so the exact script is unit-tested (paths are single-quote escaped).
QString windowsInstallScript(const QString &zipPath, const QString &appDir,
                             const QString &exeName, qint64 pid);

} // namespace updatecheck

class QNetworkAccessManager;
class QNetworkReply;

class UpdateChecker : public QObject
{
    Q_OBJECT

public:
    explicit UpdateChecker(QObject *parent = nullptr);

    bool isChecking() const { return m_reply != nullptr; }
    bool isDownloading() const { return m_downloadReply != nullptr; }

public slots:
    void checkForUpdates();
    // Download the asset from a previous UpdateAvailable result.
    // Emits downloadProgress, then downloadFinished(path) on success or
    // downloadFailed(message). The working copy is untouched until the
    // caller installs from the verified file.
    void downloadUpdate(const UpdateInfo &info);
    void cancelDownload();

signals:
    void finished(const UpdateInfo &info);
    void downloadProgress(qint64 received, qint64 total);
    void downloadFinished(const QString &filePath);
    void downloadFailed(const QString &message);

private:
    void handleReply();
    void handleDownloadFinished();

    QNetworkAccessManager *m_network = nullptr;
    QNetworkReply *m_reply = nullptr;
    QNetworkReply *m_downloadReply = nullptr;
    UpdateInfo m_pendingDownload;
    QString m_downloadPath;
};
