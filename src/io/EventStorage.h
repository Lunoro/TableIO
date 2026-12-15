#pragma once

#include "model/FloorPlan.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <memory>

class Event;

/**
 * Saves and loads an event as a JSON file (*.tableio).
 *
 * The file holds master data, guests, the seat assignment, the event's own
 * floor plan (since format version 2) and the symbols pinned to guests (since
 * version 3).
 *
 * Files of every older version can be read. Those of version 1 have no floor
 * plan; they are laid onto @p fallbackPlan, and seats that do not exist there
 * end up in the warnings.
 */
class EventStorage {
public:
    /// File extension without the dot.
    static QString fileExtension() { return QStringLiteral("tableio"); }
    /// Filter for file dialogs.
    static QString fileFilter() { return QStringLiteral("TableIO-Veranstaltung (*.tableio)"); }

    /// Writes atomically: on failure the previous file stays untouched.
    static bool save(const Event &event, const QString &filePath, QString *error = nullptr);

    /// Loads a file. Returns nullptr on failure and fills @p error.
    static std::unique_ptr<Event> load(const QString &filePath, const FloorPlan &fallbackPlan,
                                       QString *error = nullptr, QStringList *warnings = nullptr);

    // The pure conversion without file access - separate so it can be tested.
    static QByteArray toJson(const Event &event);
    static std::unique_ptr<Event> fromJson(const QByteArray &json, const FloorPlan &fallbackPlan,
                                           QString *error = nullptr, QStringList *warnings = nullptr);
};
