#include "ServiceList.h"

#include "model/Event.h"

#include <QMap>
#include <QSet>

#include <algorithm>
#include <limits>
#include <utility>

int ServiceListRow::house() const {
    bool ok = false;
    const int number = room.toInt(&ok);
    return ok ? number / 100 : -1;
}

QList<ServiceListRow> ServiceList::rows(const Event &event) {
    // By room (guests without a room last), then by name
    const auto roomKey = [](const Guest &guest) {
        return guest.roomNumber() > 0 ? guest.roomNumber() : std::numeric_limits<int>::max();
    };
    QList<Guest> guests = event.guests();
    std::stable_sort(guests.begin(), guests.end(), [&roomKey](const Guest &a, const Guest &b) {
        const int roomA = roomKey(a);
        const int roomB = roomKey(b);
        return roomA != roomB ? roomA < roomB : a.fullName().localeAwareCompare(b.fullName()) < 0;
    });

    QList<ServiceListRow> seated;
    QList<ServiceListRow> withoutTable;
    for (const Guest &guest : std::as_const(guests)) {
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
