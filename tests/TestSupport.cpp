#include "TestSupport.h"

#include <QApplication>
#include <QAbstractButton>
#include <QDir>
#include <QInputDialog>
#include <QMessageBox>
#include <QTimer>

namespace support {

FloorPlan smallFloorPlan() {
    FloorPlan plan;
    Table first(1, TableShape::Rectangle, QRectF(0, 10, 40, 20));
    for (int i = 0; i < 4; ++i) {
        first.addSeat(QPointF(i * 10.0, 0));
    }
    Table second(2, TableShape::Rectangle, QRectF(495, 510, 20, 20));
    second.addSeat(QPointF(500, 500));
    second.addSeat(QPointF(510, 500));
    plan.addTable(first);
    plan.addTable(second);
    return plan;
}

std::unique_ptr<Event> smallEvent() {
    auto event = std::make_unique<Event>(smallFloorPlan());
    event->setName(QStringLiteral("Testabend"));
    event->setDate(QDate(2026, 12, 31));
    event->addGuest(Guest(101, QStringLiteral("Albrecht"), QStringLiteral("Anna"), 2));
    event->addGuest(Guest(102, QStringLiteral("Baumann"), QStringLiteral("Bernd"), 3));
    event->setModified(false);
    return event;
}

QString samplePdfPath() {
    return QDir(QStringLiteral(TABLEIO_SAMPLES_DIR)).filePath(QStringLiteral("inhouse-sample.pdf"));
}

namespace {

void pollForModal(std::function<void(QWidget *)> action, std::function<bool(QWidget *)> accept, int attemptsLeft,
                  int delayMs) {
    // The timer fires inside the dialog's event loop once exec() runs. If the
    // dialog is not open yet (it may be opened by a queued call), try again.
    QTimer::singleShot(delayMs, qApp, [action = std::move(action), accept = std::move(accept), attemptsLeft]() mutable {
        QWidget *dialog = QApplication::activeModalWidget();
        if (dialog != nullptr && (!accept || accept(dialog))) {
            action(dialog);
        } else if (attemptsLeft > 0) {
            pollForModal(std::move(action), std::move(accept), attemptsLeft - 1, 10);
        } else {
            qWarning("Test helper: the expected dialog never opened");
        }
    });
}

} // namespace

void whenModalOpens(std::function<void(QWidget *)> action, std::function<bool(QWidget *)> accept) {
    pollForModal(std::move(action), std::move(accept), 300, 0);
}

void clickMessageBoxButton(const QString &text) {
    whenModalOpens(
        [text](QWidget *modal) {
            for (QAbstractButton *button : static_cast<QMessageBox *>(modal)->buttons()) {
                if (button->text() == text) {
                    button->click();
                    return;
                }
            }
            qWarning("Test helper: message box has no button '%s'", qPrintable(text));
            modal->close();
        },
        [](QWidget *modal) { return qobject_cast<QMessageBox *>(modal) != nullptr; });
}

void answerNumber(int value) {
    whenModalOpens(
        [value](QWidget *modal) {
            auto *dialog = static_cast<QInputDialog *>(modal);
            dialog->setIntValue(value);
            dialog->accept();
        },
        [](QWidget *modal) { return qobject_cast<QInputDialog *>(modal) != nullptr; });
}

} // namespace support
