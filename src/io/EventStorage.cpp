#include "EventStorage.h"

#include "FloorPlanStorage.h"
#include "model/Event.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace {

const QLatin1String FormatName("tableio-event");
constexpr int FormatVersion = 2;

void setError(QString *error, const QString &message) {
    if (error != nullptr) {
        *error = message;
    }
}

QJsonObject guestToJson(const Guest &guest) {
    QJsonObject object{
        {QStringLiteral("id"), guest.id()},
        {QStringLiteral("room"), guest.roomNumber()},
        {QStringLiteral("lastName"), guest.lastName()},
        {QStringLiteral("firstName"), guest.firstName()},
        {QStringLiteral("persons"), guest.personCount()},
    };
    // Optional fields are only written when set - keeps the file readable.
    if (!guest.state().isEmpty()) {
        object.insert(QStringLiteral("state"), guest.state());
    }
    if (!guest.displayName().isEmpty()) {
        object.insert(QStringLiteral("displayName"), guest.displayName());
    }
    if (!guest.group().isEmpty()) {
        object.insert(QStringLiteral("group"), guest.group());
    }
    return object;
}

Guest guestFromJson(const QJsonObject &object) {
    Guest guest(object.value(QStringLiteral("room")).toInt(),
                object.value(QStringLiteral("lastName")).toString(),
                object.value(QStringLiteral("firstName")).toString(),
                object.value(QStringLiteral("persons")).toInt(1));
    guest.setId(object.value(QStringLiteral("id")).toInt());
    guest.setState(object.value(QStringLiteral("state")).toString());
    guest.setDisplayName(object.value(QStringLiteral("displayName")).toString());
    guest.setGroup(object.value(QStringLiteral("group")).toString());
    return guest;
}

} // namespace

QByteArray EventStorage::toJson(const Event &event) {
    QJsonArray guests;
    for (const Guest &guest : event.guests()) {
        guests.append(guestToJson(guest));
    }

    QJsonArray seats;
    for (const SeatId seat : event.floorPlan().allSeats()) {
        const SeatOccupancy occupancy = event.occupancy(seat);
        if (occupancy.isFree()) {
            continue;
        }
        QJsonObject entry{{QStringLiteral("table"), seat.table}, {QStringLiteral("seat"), seat.seat}};
        if (occupancy.kind == SeatOccupancy::Kind::Guest) {
            entry.insert(QStringLiteral("guest"), occupancy.guestId);
        } else {
            entry.insert(QStringLiteral("placeholder"), occupancy.note);
        }
        seats.append(entry);
    }

    const QJsonObject root{
        {QStringLiteral("format"), FormatName},
        {QStringLiteral("version"), FormatVersion},
        {QStringLiteral("name"), event.name()},
        {QStringLiteral("date"), event.date().toString(Qt::ISODate)},
        {QStringLiteral("floorPlan"), FloorPlanStorage::toJson(event.floorPlan())},
        {QStringLiteral("guests"), guests},
        {QStringLiteral("seats"), seats},
    };
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

std::unique_ptr<Event> EventStorage::fromJson(const QByteArray &json, const FloorPlan &fallbackPlan,
                                              QString *error, QStringList *warnings) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(error, QStringLiteral("Die Datei ist keine gültige TableIO-Datei (%1).")
                            .arg(parseError.errorString()));
        return nullptr;
    }
    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("format")).toString() != FormatName) {
        setError(error, QStringLiteral("Die Datei ist keine TableIO-Veranstaltung."));
        return nullptr;
    }
    if (root.value(QStringLiteral("version")).toInt() > FormatVersion) {
        setError(error, QStringLiteral("Die Datei stammt aus einer neueren TableIO-Version."));
        return nullptr;
    }

    // Version 1 files carry no floor plan of their own.
    FloorPlan floorPlan = fallbackPlan;
    if (root.contains(QStringLiteral("floorPlan"))) {
        const std::optional<FloorPlan> stored = FloorPlanStorage::fromJson(root.value(QStringLiteral("floorPlan")).toObject(), error);
        if (!stored) {
            return nullptr;
        }
        floorPlan = *stored;
    }

    auto event = std::make_unique<Event>(floorPlan);
    event->setName(root.value(QStringLiteral("name")).toString());
    event->setDate(QDate::fromString(root.value(QStringLiteral("date")).toString(), Qt::ISODate));

    for (const QJsonValue &value : root.value(QStringLiteral("guests")).toArray()) {
        event->addGuest(guestFromJson(value.toObject()));
    }

    QStringList skipped;
    for (const QJsonValue &value : root.value(QStringLiteral("seats")).toArray()) {
        const QJsonObject entry = value.toObject();
        const SeatId seat{entry.value(QStringLiteral("table")).toInt(), entry.value(QStringLiteral("seat")).toInt()};
        bool ok = false;
        if (entry.contains(QStringLiteral("guest"))) {
            ok = event->assignSeat(seat, entry.value(QStringLiteral("guest")).toInt()) == AssignResult::Ok;
        } else {
            ok = event->setPlaceholder(seat, entry.value(QStringLiteral("placeholder")).toString());
        }
        if (!ok) {
            skipped.append(seat.toString());
        }
    }
    if (!skipped.isEmpty() && warnings != nullptr) {
        warnings->append(QStringLiteral("Diese Plätze konnten nicht wiederhergestellt werden: %1")
                             .arg(skipped.join(QStringLiteral(", "))));
    }

    event->setModified(false); // freshly loaded = unchanged
    return event;
}

bool EventStorage::save(const Event &event, const QString &filePath, QString *error) {
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QStringLiteral("Die Datei konnte nicht geschrieben werden: %1").arg(file.errorString()));
        return false;
    }
    file.write(toJson(event));
    if (!file.commit()) {
        setError(error, QStringLiteral("Die Datei konnte nicht geschrieben werden: %1").arg(file.errorString()));
        return false;
    }
    return true;
}

std::unique_ptr<Event> EventStorage::load(const QString &filePath, const FloorPlan &fallbackPlan,
                                          QString *error, QStringList *warnings) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Die Datei konnte nicht geöffnet werden: %1").arg(file.errorString()));
        return nullptr;
    }
    return fromJson(file.readAll(), fallbackPlan, error, warnings);
}
