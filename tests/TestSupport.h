#pragma once

#include "model/Event.h"
#include "model/FloorPlan.h"

#include <QDebug>
#include <QString>
#include <QWidget>

#include <functional>
#include <memory>

// Printing our own types in CHECK_EQ failure messages
inline QDebug operator<<(QDebug debug, SeatId seat) {
    return debug << seat.toString();
}
inline QDebug operator<<(QDebug debug, AssignResult result) {
    return debug << static_cast<int>(result);
}
inline QDebug operator<<(QDebug debug, PlacementStatus status) {
    return debug << static_cast<int>(status);
}

namespace support {

/**
 * Small plan for model tests:
 *   table 1: 4 seats in a row (x = 0, 10, 20, 30)
 *   table 2: 2 seats, far away
 */
FloorPlan smallFloorPlan();

/// Event on smallFloorPlan() with two guests: room 101 (2 persons), room 102 (3 persons).
std::unique_ptr<Event> smallEvent();

/// Path of the invented sample list in samples/.
QString samplePdfPath();

/**
 * Runs @p action as soon as a modal dialog is open (for testing exec() dialogs).
 * With @p accept only a dialog for which it returns true counts - so several
 * handlers can wait for different dialogs at the same time. Gives up after ~3 s.
 */
void whenModalOpens(std::function<void(QWidget *dialog)> action,
                    std::function<bool(QWidget *dialog)> accept = {});

/// Clicks the button with this text in the next QMessageBox.
void clickMessageBoxButton(const QString &text);

/// Answers the next QInputDialog::getInt() with @p value.
void answerNumber(int value);

/// Fetches a widget by its object name; aborts if it does not exist.
template <typename T>
T *child(QObject &parent, const char *name) {
    T *widget = parent.findChild<T *>(QString::fromLatin1(name));
    if (widget == nullptr) {
        qFatal("Widget '%s' not found", name);
    }
    return widget;
}

} // namespace support
