#pragma once

#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVersionNumber>

#include <optional>

class QNetworkAccessManager;
class QNetworkReply;

/**
 * Asks GitHub whether there is a newer release of TableIO.
 *
 * Only the question "which release is the latest?" goes out; nothing about the
 * event or its guests is sent. The answer arrives later through exactly one of
 * the three signals - the program keeps running in the meantime.
 *
 * The class downloads and installs nothing. It reports the version and the
 * address of the file for this computer; the main window offers it to the user.
 */
class UpdateChecker : public QObject {
    Q_OBJECT

public:
    struct Release {
        QVersionNumber version;
        /// The file for this computer (Windows: installer, macOS: DMG), or the page
        /// with all files if the release has none for it.
        QUrl download;
    };

    explicit UpdateChecker(const QVersionNumber &currentVersion, QObject *parent = nullptr);

    /// Reads GitHub's description of a release. @p fileSuffix picks the file, e.g. ".dmg".
    [[nodiscard]] static std::optional<Release> parseRelease(const QByteArray &json, const QString &fileSuffix);
    /// How the file for this computer ends: "-Setup.exe", ".dmg", or empty if there is none.
    [[nodiscard]] static QString fileSuffix();
    /// The page with all files of the latest release.
    [[nodiscard]] static QUrl downloadPage();

    [[nodiscard]] const QVersionNumber &currentVersion() const { return m_currentVersion; }
    /// Where to ask instead of GitHub - for the tests.
    void setReleaseUrl(const QUrl &url) { m_releaseUrl = url; }

    /// Starts asking. Does nothing while an earlier question is still open.
    void check();

signals:
    void updateAvailable(const QVersionNumber &version, const QUrl &download);
    void upToDate();
    /// No connection, or an answer that makes no sense.
    void failed(const QString &error);

private:
    void onFinished(QNetworkReply *reply);

    QVersionNumber m_currentVersion;
    QUrl m_releaseUrl;
    QNetworkAccessManager *m_network = nullptr;
    QPointer<QNetworkReply> m_reply;
};
