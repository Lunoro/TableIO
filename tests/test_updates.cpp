#include "TestFramework.h"
#include "TestSupport.h"

#include "io/UpdateChecker.h"
#include "ui/MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QDesktopServices>
#include <QEventLoop>
#include <QLabel>
#include <QPushButton>
#include <QSslSocket>
#include <QStatusBar>
#include <QTimer>

#include <memory>

using support::child;

namespace {

/// A "server" that needs no network: the answer is part of the address.
QUrl releaseWithTag(const QString &tag) {
    return QUrl(QStringLiteral("data:application/json,{\"tag_name\":\"%1\"}").arg(tag));
}

const QUrl MissingRelease(QStringLiteral("file:///does/not/exist.json"));

/// Asks and waits; returns "update 1.2.0", "up to date" or "failed".
QString answerFor(UpdateChecker &checker) {
    QString answer = QStringLiteral("no answer");
    QEventLoop loop;
    const auto finish = [&](const QString &text) {
        answer = text;
        loop.quit();
    };
    QObject::connect(&checker, &UpdateChecker::updateAvailable, &loop,
                     [&](const QVersionNumber &version) { finish(QStringLiteral("update ") + version.toString()); });
    QObject::connect(&checker, &UpdateChecker::upToDate, &loop, [&] { finish(QStringLiteral("up to date")); });
    QObject::connect(&checker, &UpdateChecker::failed, &loop, [&] { finish(QStringLiteral("failed")); });
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    checker.check();
    loop.exec();
    return answer;
}

QString answerFor(const char *current, const QString &latestTag) {
    UpdateChecker checker(QVersionNumber::fromString(QLatin1String(current)));
    checker.setReleaseUrl(releaseWithTag(latestTag));
    return answerFor(checker);
}

/// Main window that calls itself version 1.1.0 and finds the given release.
struct Fixture {
    std::unique_ptr<MainWindow> window;

    explicit Fixture(const QString &latestTag) {
        QApplication::setApplicationVersion(QStringLiteral("1.1.0"));
        window = std::make_unique<MainWindow>();
        window->updateChecker()->setReleaseUrl(releaseWithTag(latestTag));
        window->show();
    }
    ~Fixture() { QApplication::setApplicationVersion(QString()); }

    /// Runs a check to its end.
    void check() const {
        const QAction *action = child<QAction>(*window, "actionCheckForUpdates");
        window->checkForUpdates();
        CHECK(!action->isEnabled());
        for (int i = 0; i < 500 && !action->isEnabled(); ++i) {
            QApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        CHECK(action->isEnabled());
        CHECK(QApplication::activeModalWidget() == nullptr); // the result never interrupts the work
    }
    [[nodiscard]] QLabel *label() const { return child<QLabel>(*window, "versionLabel"); }
    [[nodiscard]] QPushButton *button() const { return child<QPushButton>(*window, "updateButton"); }
};

/// Catches the address that would have been opened in the browser.
class BrowserStub : public QObject {
    Q_OBJECT
public:
    BrowserStub() { QDesktopServices::setUrlHandler(QStringLiteral("https"), this, "open"); }
    ~BrowserStub() override { QDesktopServices::unsetUrlHandler(QStringLiteral("https")); }
    QUrl opened;
public slots:
    void open(const QUrl &url) { opened = url; }
};

} // namespace

// --- UpdateChecker -----------------------------------------------------------

TEST(update_version_is_read_from_the_release) {
    const auto version = [](const char *json) {
        const auto release = UpdateChecker::parseRelease(json, QStringLiteral(".dmg"));
        return release ? release->version.toString() : QStringLiteral("none");
    };
    CHECK_EQ(version(R"({"tag_name": "v1.2.0", "name": "TableIO 1.2"})"), QStringLiteral("1.2.0"));
    CHECK_EQ(version(R"({"tag_name": "1.10"})"), QStringLiteral("1.10"));
    CHECK_EQ(version(R"({"tag_name": "v1.2.0-beta"})"), QStringLiteral("none"));
    CHECK_EQ(version(R"({"tag_name": "latest"})"), QStringLiteral("none"));
    CHECK_EQ(version(R"({"message": "API rate limit exceeded"})"), QStringLiteral("none"));
    CHECK_EQ(version("<html>Bitte im Hotel-WLAN anmelden</html>"), QStringLiteral("none"));
    CHECK_EQ(version(""), QStringLiteral("none"));
}

TEST(update_picks_the_file_for_this_computer) {
    const QString folder = UpdateChecker::downloadPage().toString().replace("/latest", "/download/v1.2.0/");
    const auto json = [](const QStringList &urls) {
        QStringList assets;
        for (const QString &url : urls) {
            assets.append(QStringLiteral("{\"browser_download_url\":\"%1\"}").arg(url));
        }
        return QStringLiteral("{\"tag_name\":\"v1.2.0\",\"assets\":[%1]}").arg(assets.join(',')).toUtf8();
    };
    const QString zip = folder + "TableIO-1.2.0-Windows-x64.zip";
    const QString setup = folder + "TableIO-1.2.0-Windows-x64-Setup.exe";
    const QString dmg = folder + "TableIO-1.2.0-macOS-arm64.dmg";
    const auto download = [&](const QStringList &urls, const char *suffix) {
        return UpdateChecker::parseRelease(json(urls), QString::fromLatin1(suffix))->download.toString();
    };
    CHECK_EQ(download({zip, setup, dmg}, "-Setup.exe"), setup);
    CHECK_EQ(download({zip, setup, dmg}, ".dmg"), dmg);

    // Nothing suitable: the page with all files. Files from elsewhere are never offered.
    const QString page = UpdateChecker::downloadPage().toString();
    CHECK_EQ(download({}, ".dmg"), page);
    CHECK_EQ(download({zip}, "-Setup.exe"), page);
    CHECK_EQ(download({zip, setup, dmg}, ""), page);
    CHECK_EQ(download({"https://example.com/TableIO-1.2.0-macOS-arm64.dmg"}, ".dmg"), page);
}

TEST(update_only_a_higher_version_counts) {
    CHECK_EQ(answerFor("1.1.0", "v1.1.1"), QStringLiteral("update 1.1.1"));
    CHECK_EQ(answerFor("1.9.0", "v1.10.0"), QStringLiteral("update 1.10.0")); // as numbers, not as text
    CHECK_EQ(answerFor("1.1.0", "v1.1.0"), QStringLiteral("up to date"));
    CHECK_EQ(answerFor("1.1.0", "v1.0.0"), QStringLiteral("up to date"));
    CHECK_EQ(answerFor("1.1", "v1.1.0"), QStringLiteral("up to date"));
}

TEST(update_reports_a_failure) {
    CHECK_EQ(answerFor("1.1.0", "nonsense"), QStringLiteral("failed"));

    UpdateChecker checker(QVersionNumber(1, 1, 0));
    checker.setReleaseUrl(MissingRelease);
    CHECK_EQ(answerFor(checker), QStringLiteral("failed"));
    // A failure must not block the next attempt
    checker.setReleaseUrl(releaseWithTag("v2.0.0"));
    CHECK_EQ(answerFor(checker), QStringLiteral("update 2.0.0"));
}

/// Without the TLS plugin next to the program every check would fail - silently.
TEST(update_https_is_available) {
    CHECK(QSslSocket::supportsSsl());
    CHECK_EQ(UpdateChecker::downloadPage().scheme(), QStringLiteral("https"));
}

// --- Bottom right in the main window -----------------------------------------

TEST(update_button_starts_the_download) {
    BrowserStub browser;
    const Fixture fixture("v1.2.0");
    CHECK(!fixture.button()->isVisible());
    fixture.check();
    CHECK(fixture.button()->isVisible());
    CHECK(!fixture.label()->isVisible());
    CHECK_EQ(fixture.button()->text(), QStringLiteral("Version 1.2.0 herunterladen"));

    fixture.button()->click();
    CHECK_EQ(browser.opened, UpdateChecker::downloadPage()); // this release lists no files
    CHECK(fixture.window->statusBar()->currentMessage().contains(QStringLiteral("Download")));

    // Losing the connection later on does not take the offer away.
    fixture.window->updateChecker()->setReleaseUrl(MissingRelease);
    fixture.check();
    CHECK(fixture.button()->isVisible());
}

TEST(update_label_shows_the_state) {
    const Fixture fixture("v1.1.0");
    CHECK_EQ(fixture.label()->text(), QStringLiteral("TableIO 1.1.0"));
    fixture.check();
    CHECK_EQ(fixture.label()->text(), QStringLiteral("TableIO 1.1.0 – aktuell"));

    fixture.window->updateChecker()->setReleaseUrl(MissingRelease);
    fixture.check();
    CHECK(fixture.label()->text().contains(QStringLiteral("nicht möglich")));
    CHECK(!fixture.label()->toolTip().isEmpty());
    CHECK(!fixture.button()->isVisible());
}

/// It sits in the bottom right corner of the window, also while a message is shown.
TEST(update_state_is_at_the_bottom_right) {
    const Fixture fixture("v1.2.0");
    fixture.window->resize(1400, 800);
    fixture.check();
    fixture.window->statusBar()->showMessage(QStringLiteral("Gespeichert"));
    QApplication::processEvents();
    const QPoint centre = fixture.button()->mapTo(fixture.window.get(), fixture.button()->rect().center());
    CHECK(fixture.button()->isVisible());
    CHECK(centre.x() > fixture.window->width() * 3 / 4);
    CHECK(centre.y() > fixture.window->height() - 60);
}

#include "test_updates.moc"
