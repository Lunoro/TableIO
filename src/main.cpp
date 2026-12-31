#include "ui/MainWindow.h"

#include <QApplication>
#include <QFileInfo>
#include <QSettings>

/**
 * Entry point. Starts the staff view and opens the event given on the command
 * line or, failing that, the one used last.
 */
int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    // Organisation and name decide where QSettings stores its values.
    QApplication::setOrganizationName(QStringLiteral("TableIO"));
    QApplication::setApplicationName(QStringLiteral("TableIO"));
    QApplication::setApplicationVersion(QStringLiteral(TABLEIO_VERSION));

    MainWindow window;

    QSettings settings;
    const QString lastFileKey = QStringLiteral("lastFile");
    const QStringList arguments = QApplication::arguments();
    const QString startFile = arguments.size() > 1 ? arguments.at(1) : settings.value(lastFileKey).toString();
    if (!startFile.isEmpty() && QFileInfo::exists(startFile)) {
        window.openFile(startFile);
    }

    // Only record from now on, so that the start itself does not overwrite the entry.
    QObject::connect(&window, &MainWindow::filePathChanged, &window, [&settings, lastFileKey](const QString &path) {
        settings.setValue(lastFileKey, path);
    });

    window.showMaximized();
    window.checkForUpdates();
    return QApplication::exec();
}
