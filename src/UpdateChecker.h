#pragma once

#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

// Honest update check, in the spirit of a good default app: it only ever
// runs when the user asks (or opted in), asks GitHub's official API what
// the latest release is, compares versions, and — if there is something
// newer — opens the release page in the browser. It never downloads or
// installs anything itself, and it sends no data about the user or photos.
struct UpdateInfo
{
    enum class State {
        UpToDate,        // latest release is this version (or older)
        UpdateAvailable, // a newer release exists
        NoReleases,      // repo has published no release yet (HTTP 404)
        Failed,          // offline, rate-limited, bad response, ...
    };

    State state = State::Failed;
    QString latestVersion; // e.g. "1.2.0", without the leading "v"
    QString releaseUrl;    // GitHub release page to open in the browser
};

namespace updatecheck {

// Semver-ish comparison: leading "v" is ignored, missing parts count as 0,
// build metadata ("+...") is ignored, and a pre-release ("-beta") sorts
// before the same release version. Returns <0, 0 or >0.
int compareVersions(const QString &a, const QString &b);

// True when the string parses as a version like "1", "1.2" or "v1.2.3-beta".
bool isValidVersion(const QString &version);

// Turns an api.github.com "latest release" response into an UpdateInfo.
// Pure function of (HTTP status, body, current version) so it is unit
// tested without any network.
UpdateInfo evaluateReleaseResponse(int httpStatus, const QByteArray &body,
                                   const QString &currentVersion);

QString releasesPageUrl();

} // namespace updatecheck

class UpdateChecker : public QObject
{
    Q_OBJECT

public:
    explicit UpdateChecker(QObject *parent = nullptr);

    bool isChecking() const { return m_reply != nullptr; }

public slots:
    // Starts one check against the official GitHub API. No-op while a
    // check is already running. Emits finished() exactly once.
    void checkForUpdates();

signals:
    void finished(const UpdateInfo &info);

private:
    void handleReply();

    QNetworkAccessManager *m_network = nullptr;
    QNetworkReply *m_reply = nullptr;
};
