#include "UpdateChecker.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace {

// TABLEIO_REPOSITORY is "owner/name" on GitHub and comes from the top CMakeLists.txt.
// "latest" leaves out drafts and pre-releases.
const QString LatestReleaseUrl = QStringLiteral("https://api.github.com/repos/" TABLEIO_REPOSITORY "/releases/latest");
const QString DownloadFolderUrl = QStringLiteral("https://github.com/" TABLEIO_REPOSITORY "/releases/download/");
const QString DownloadPageUrl = QStringLiteral("https://github.com/" TABLEIO_REPOSITORY "/releases/latest");

constexpr int TimeoutMs = 10'000;
constexpr int HttpNotFound = 404;

} // namespace

UpdateChecker::UpdateChecker(const QVersionNumber &currentVersion, QObject *parent)
    : QObject(parent),
      m_currentVersion(currentVersion),
      m_releaseUrl(LatestReleaseUrl),
      m_network(new QNetworkAccessManager(this)) {}

QUrl UpdateChecker::downloadPage() {
    return QUrl(DownloadPageUrl);
}

QString UpdateChecker::fileSuffix() {
#if defined(Q_OS_WIN)
    return QStringLiteral("-Setup.exe");
#elif defined(Q_OS_MACOS)
    return QStringLiteral(".dmg");
#else
    return {};
#endif
}

std::optional<UpdateChecker::Release> UpdateChecker::parseRelease(const QByteArray &json, const QString &fileSuffix) {
    const QJsonObject release = QJsonDocument::fromJson(json).object();

    // "tag_name": "v1.2.0"
    QString tag = release.value(QStringLiteral("tag_name")).toString();
    if (tag.startsWith(QLatin1Char('v'))) {
        tag.remove(0, 1);
    }
    qsizetype end = 0;
    const QVersionNumber version = QVersionNumber::fromString(tag, &end);
    if (version.isNull() || end != tag.size()) {
        return std::nullopt; // no version, or something behind it as in "1.2.0-beta"
    }

    // "assets": [{"browser_download_url": "https://github.com/.../TableIO-1.2.0-macOS-arm64.dmg"}, ...]
    for (const QJsonValue &asset : release.value(QStringLiteral("assets")).toArray()) {
        const QString url = asset.toObject().value(QStringLiteral("browser_download_url")).toString();
        // Only ever offer files from TableIO's own releases.
        if (!fileSuffix.isEmpty() && url.startsWith(DownloadFolderUrl) && url.endsWith(fileSuffix)) {
            return Release{version, QUrl(url)};
        }
    }
    return Release{version, downloadPage()};
}

void UpdateChecker::check() {
    if (m_reply != nullptr) {
        return;
    }
    QNetworkRequest request(m_releaseUrl);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TableIO")); // GitHub insists on one
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(TimeoutMs);

    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply.data()] { onFinished(reply); });
}

void UpdateChecker::onFinished(QNetworkReply *reply) {
    reply->deleteLater();
    m_reply = nullptr;

    if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == HttpNotFound) {
        emit upToDate(); // nothing has been released yet
        return;
    }
    if (reply->error() != QNetworkReply::NoError) {
        emit failed(reply->errorString());
        return;
    }
    const std::optional<Release> latest = parseRelease(reply->readAll(), fileSuffix());
    if (!latest) {
        emit failed(QStringLiteral("Die Antwort von GitHub enthält keine Versionsnummer."));
        return;
    }
    // normalized(): without it, 1.1.0 would count as newer than 1.1
    if (latest->version.normalized() > m_currentVersion.normalized()) {
        emit updateAvailable(latest->version, latest->download);
    } else {
        emit upToDate();
    }
}
