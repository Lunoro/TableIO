#include "ServiceList.h"

#include "model/Event.h"

#include <QMap>
#include <QSet>

#include <algorithm>
#include <limits>

QList<ServiceListRow> ServiceList::rows(const Event &event) {
    QList<ServiceListRow> seated;
    QList<ServiceListRow> withoutTable;

    for (const Guest &guest : event.guests()) {
        // Seats of this guest grouped by table (QMap keeps the tables sorted).
        QMap<int, QList<int>> seatsByTable;
        for (const SeatId seat : event.seatsOfGuest(guest.id())) {
            seatsByTable[seat.table].append(seat.seat);
        }
        for (auto it = seatsByTable.cbegin(); it != seatsByTable.cend(); ++it) {
            seated.append(ServiceListRow{it.key(), it.value(), guest.roomLabel(), guest.fullName(),
                                         guest.nameCardText(), static_cast<int>(it.value().size())});
        }
        if (const int open = event.openPersonCount(guest.id()); open > 0) {
            withoutTable.append(ServiceListRow{0, {}, guest.roomLabel(), guest.fullName(), guest.nameCardText(), open});
        }
    }

    // With table: by table, then by the first seat
    std::sort(seated.begin(), seated.end(), [](const ServiceListRow &a, const ServiceListRow &b) {
        return a.table != b.table ? a.table < b.table : a.seats.first() < b.seats.first();
    });

    // Without table: by room (guests without a room last), then by name
    const auto roomKey = [](const QString &room) {
        bool ok = false;
        const int number = room.toInt(&ok);
        return ok ? number : std::numeric_limits<int>::max();
    };
    std::sort(withoutTable.begin(), withoutTable.end(), [&roomKey](const ServiceListRow &a, const ServiceListRow &b) {
        const int roomA = roomKey(a.room);
        const int roomB = roomKey(b.room);
        return roomA != roomB ? roomA < roomB : a.name.localeAwareCompare(b.name) < 0;
    });

    return seated + withoutTable;
}

ServiceListTotals ServiceList::totals(const Event &event) {
    ServiceListTotals totals;
    totals.guests = static_cast<int>(event.guests().size());
    totals.persons = event.totalPersons();
    totals.placedPersons = event.placedPersons();
    totals.openPersons = totals.persons - totals.placedPersons;
    totals.placeholders = event.placeholderCount();

    QSet<int> tables;
    for (const Guest &guest : event.guests()) {
        for (const SeatId seat : event.seatsOfGuest(guest.id())) {
            tables.insert(seat.table);
        }
    }
    totals.tables = static_cast<int>(tables.size());
    return totals;
}
