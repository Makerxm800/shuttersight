#include "UpdateChecker.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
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

UpdateInfo evaluateReleaseResponse(int httpStatus, const QByteArray &body,
                                   const QString &currentVersion)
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
