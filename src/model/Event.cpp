#include "Event.h"

#include <QLineF>

#include <algorithm>
#include <limits>

Event::Event(FloorPlan floorPlan, QObject *parent)
    : QObject(parent), m_floorPlan(std::move(floorPlan)) {
}

void Event::setName(const QString &name) {
    if (m_name != name) {
        m_name = name;
        markChanged();
    }
}

void Event::setDate(QDate date) {
    if (m_date != date) {
        m_date = date;
        markChanged();
    }
}

// --- Guests ------------------------------------------------------------------

const Guest *Event::guest(Guest::Id id) const {
    const auto found = std::find_if(m_guests.begin(), m_guests.end(),
                                    [id](const Guest &g) { return g.id() == id; });
    return found == m_guests.end() ? nullptr : &*found;
}

const Guest *Event::guestByRoom(int roomNumber) const {
    if (roomNumber <= 0) {
        return nullptr; // guests without a room cannot be found by room
    }
    const auto found = std::find_if(m_guests.begin(), m_guests.end(),
                                    [roomNumber](const Guest &g) { return g.roomNumber() == roomNumber; });
    return found == m_guests.end() ? nullptr : &*found;
}

Guest::Id Event::addGuest(Guest newGuest) {
    if (newGuest.id() == Guest::InvalidId || guest(newGuest.id()) != nullptr) {
        newGuest.setId(m_nextGuestId);
    }
    m_nextGuestId = qMax(m_nextGuestId, newGuest.id() + 1);
    m_guests.append(newGuest);
    emit guestsChanged();
    markChanged();
    return newGuest.id();
}

bool Event::updateGuest(const Guest &updated) {
    const auto found = std::find_if(m_guests.begin(), m_guests.end(),
                                    [&updated](const Guest &g) { return g.id() == updated.id(); });
    if (found == m_guests.end()) {
        return false;
    }
    if (*found == updated) {
        return true;
    }
    *found = updated;

    // Fewer persons than seats: release the seats assigned last.
    QList<SeatId> seats = seatsOfGuest(updated.id());
    while (seats.size() > updated.personCount()) {
        clearSeat(seats.takeLast());
    }
    emit guestsChanged();
    markChanged();
    return true;
}

bool Event::removeGuest(Guest::Id id) {
    const auto found = std::find_if(m_guests.begin(), m_guests.end(),
                                    [id](const Guest &g) { return g.id() == id; });
    if (found == m_guests.end()) {
        return false;
    }
    for (const SeatId seat : seatsOfGuest(id)) {
        clearSeat(seat);
    }
    m_guests.erase(found);
    emit guestsChanged();
    markChanged();
    return true;
}

MergeSummary Event::mergeGuests(const QList<Guest> &imported, bool updateExisting) {
    MergeSummary summary;
    for (const Guest &incoming : imported) {
        const Guest *existing = guestByRoom(incoming.roomNumber());
        if (existing == nullptr) {
            Guest fresh = incoming;
            fresh.setId(Guest::InvalidId);
            addGuest(fresh);
            ++summary.added;
        } else if (updateExisting) {
            Guest merged = *existing;
            merged.setLastName(incoming.lastName());
            merged.setFirstName(incoming.firstName());
            merged.setPersonCount(incoming.personCount());
            if (merged == *existing) {
                ++summary.skipped;
            } else {
                updateGuest(merged);
                ++summary.updated;
            }
        } else {
            ++summary.skipped;
        }
    }
    return summary;
}

QStringList Event::groups() const {
    QStringList result;
    for (const Guest &g : m_guests) {
        if (!g.group().isEmpty() && !result.contains(g.group())) {
            result.append(g.group());
        }
    }
    result.sort(Qt::CaseInsensitive);
    return result;
}

// --- Seats -------------------------------------------------------------------

SeatOccupancy Event::occupancy(SeatId seat) const {
    return m_occupancy.value(seat);
}

AssignResult Event::assignSeat(SeatId seat, Guest::Id guestId) {
    if (!m_floorPlan.contains(seat)) {
        return AssignResult::UnknownSeat;
    }
    if (guest(guestId) == nullptr) {
        return AssignResult::UnknownGuest;
    }
    const SeatOccupancy current = occupancy(seat);
    if (current.kind == SeatOccupancy::Kind::Guest && current.guestId == guestId) {
        return AssignResult::Ok; // already sitting there
    }
    if (!current.isFree()) {
        return AssignResult::SeatOccupied;
    }
    if (openPersonCount(guestId) <= 0) {
        return AssignResult::GuestFullyPlaced;
    }
    m_occupancy.insert(seat, SeatOccupancy{SeatOccupancy::Kind::Guest, guestId, {}});
    emit seatChanged(seat);
    markChanged();
    return AssignResult::Ok;
}

bool Event::setPlaceholder(SeatId seat, const QString &note) {
    if (!m_floorPlan.contains(seat)) {
        return false;
    }
    const SeatOccupancy current = occupancy(seat);
    if (current.kind == SeatOccupancy::Kind::Guest) {
        return false; // release first, so no guest loses a seat by accident
    }
    const QString trimmed = note.trimmed();
    if (current.kind == SeatOccupancy::Kind::Placeholder && current.note == trimmed) {
        return true;
    }
    m_occupancy.insert(seat, SeatOccupancy{SeatOccupancy::Kind::Placeholder, Guest::InvalidId, trimmed});
    emit seatChanged(seat);
    markChanged();
    return true;
}

bool Event::releaseSeat(SeatId seat) {
    if (!m_occupancy.contains(seat)) {
        return false;
    }
    clearSeat(seat);
    markChanged();
    return true;
}

int Event::releaseSeatsOfGuest(Guest::Id guestId) {
    const QList<SeatId> seats = seatsOfGuest(guestId);
    for (const SeatId seat : seats) {
        clearSeat(seat);
    }
    if (!seats.isEmpty()) {
        markChanged();
    }
    return static_cast<int>(seats.size());
}

QList<SeatId> Event::seatsOfGuest(Guest::Id guestId) const {
    QList<SeatId> seats;
    for (auto it = m_occupancy.cbegin(); it != m_occupancy.cend(); ++it) {
        if (it->kind == SeatOccupancy::Kind::Guest && it->guestId == guestId) {
            seats.append(it.key());
        }
    }
    std::sort(seats.begin(), seats.end());
    return seats;
}

int Event::openPersonCount(Guest::Id guestId) const {
    const Guest *g = guest(guestId);
    if (g == nullptr) {
        return 0;
    }
    return qMax(0, g->personCount() - static_cast<int>(seatsOfGuest(guestId).size()));
}

PlacementStatus Event::placementStatus(Guest::Id guestId) const {
    const Guest *g = guest(guestId);
    const int placed = static_cast<int>(seatsOfGuest(guestId).size());
    if (g == nullptr || placed == 0) {
        return PlacementStatus::NotPlaced;
    }
    return placed >= g->personCount() ? PlacementStatus::FullyPlaced : PlacementStatus::PartiallyPlaced;
}

QList<SeatId> Event::suggestSeats(SeatId start, int count) const {
    QList<SeatId> chosen;
    const Table *table = m_floorPlan.table(start.table);
    if (count <= 0 || table == nullptr || !m_floorPlan.contains(start) || !occupancy(start).isFree()) {
        return chosen;
    }
    chosen.append(start);

    QList<SeatId> candidates;
    for (const Seat &seat : table->seats()) {
        const SeatId id{table->number(), seat.number};
        if (id != start && occupancy(id).isFree()) {
            candidates.append(id);
        }
    }

    // Grow greedily: always take the candidate closest to any seat chosen so far.
    // This keeps the block contiguous.
    while (chosen.size() < count && !candidates.isEmpty()) {
        qsizetype bestIndex = 0;
        qreal bestDistance = std::numeric_limits<qreal>::max();
        for (qsizetype i = 0; i < candidates.size(); ++i) {
            for (const SeatId picked : std::as_const(chosen)) {
                const qreal distance = QLineF(m_floorPlan.positionOf(candidates.at(i)),
                                              m_floorPlan.positionOf(picked)).length();
                if (distance < bestDistance) {
                    bestDistance = distance;
                    bestIndex = i;
                }
            }
        }
        chosen.append(candidates.takeAt(bestIndex));
    }
    return chosen;
}

// --- Floor plan --------------------------------------------------------------

bool Event::addTable(const Table &table) {
    if (!m_floorPlan.addTable(table)) {
        return false;
    }
    finishFloorPlanEdit();
    return true;
}

bool Event::removeTable(int number) {
    const Table *table = m_floorPlan.table(number);
    if (table == nullptr) {
        return false;
    }
    for (const Seat &seat : table->seats()) {
        clearSeat(SeatId{number, seat.number});
    }
    m_floorPlan.removeTable(number);
    finishFloorPlanEdit();
    return true;
}

bool Event::renumberTable(int from, int to) {
    if (m_floorPlan.table(from) == nullptr || !m_floorPlan.renumberTable(from, to)) {
        return false;
    }
    if (from != to) {
        remapOccupancy([from, to](SeatId seat) { return seat.table == from ? SeatId{to, seat.seat} : seat; });
        finishFloorPlanEdit();
    }
    return true;
}

bool Event::moveTable(int number, QPointF delta) {
    if (!m_floorPlan.moveTable(number, delta)) {
        return false;
    }
    if (!delta.isNull()) {
        finishFloorPlanEdit();
    }
    return true;
}

bool Event::rotateTable(int number) {
    if (!m_floorPlan.rotateTable(number)) {
        return false;
    }
    finishFloorPlanEdit();
    return true;
}

SeatId Event::addSeat(int tableNumber, QPointF position) {
    const SeatId seat = m_floorPlan.addSeat(tableNumber, position);
    if (seat.isValid()) {
        finishFloorPlanEdit();
    }
    return seat;
}

bool Event::removeSeat(SeatId seat) {
    if (!m_floorPlan.contains(seat)) {
        return false;
    }
    clearSeat(seat);
    m_floorPlan.removeSeat(seat);
    finishFloorPlanEdit();
    return true;
}

bool Event::moveSeat(SeatId seat, QPointF position) {
    if (!m_floorPlan.moveSeat(seat, position)) {
        return false;
    }
    finishFloorPlanEdit();
    return true;
}

bool Event::renumberSeat(SeatId seat, int newNumber) {
    if (!m_floorPlan.contains(seat) || !m_floorPlan.renumberSeat(seat, newNumber)) {
        return false;
    }
    if (seat.seat != newNumber) {
        const SeatId target{seat.table, newNumber};
        remapOccupancy([seat, target](SeatId id) { return id == seat ? target : id; });
        finishFloorPlanEdit();
    }
    return true;
}

int Event::addArea(const Area &area) {
    const int index = m_floorPlan.addArea(area);
    finishFloorPlanEdit();
    return index;
}

bool Event::removeArea(int index) {
    if (!m_floorPlan.removeArea(index)) {
        return false;
    }
    finishFloorPlanEdit();
    return true;
}

bool Event::setAreaBounds(int index, const QRectF &bounds) {
    if (index < 0 || index >= m_floorPlan.areas().size() || m_floorPlan.areas().at(index).bounds == bounds) {
        return false;
    }
    if (!m_floorPlan.setAreaBounds(index, bounds)) {
        return false;
    }
    finishFloorPlanEdit();
    return true;
}

bool Event::setAreaText(int index, const QString &text) {
    if (index < 0 || index >= m_floorPlan.areas().size() || m_floorPlan.areas().at(index).text == text) {
        return false;
    }
    m_floorPlan.setAreaText(index, text);
    finishFloorPlanEdit();
    return true;
}

int Event::clearFloorPlan() {
    FloorPlan empty;
    empty.setSize(m_floorPlan.size());
    return setFloorPlan(empty);
}

int Event::setFloorPlan(const FloorPlan &floorPlan) {
    m_floorPlan = floorPlan;
    const QList<SeatId> occupied = m_occupancy.keys();
    int dropped = 0;
    for (const SeatId seat : occupied) {
        if (!m_floorPlan.contains(seat)) {
            clearSeat(seat);
            ++dropped;
        }
    }
    finishFloorPlanEdit();
    return dropped;
}

template <typename Remap>
void Event::remapOccupancy(Remap remap) {
    QHash<SeatId, SeatOccupancy> remapped;
    for (auto it = m_occupancy.cbegin(); it != m_occupancy.cend(); ++it) {
        remapped.insert(remap(it.key()), it.value());
    }
    m_occupancy = remapped;
}

void Event::finishFloorPlanEdit() {
    emit floorPlanChanged();
    markChanged();
}

// --- Statistics --------------------------------------------------------------

int Event::totalPersons() const {
    int total = 0;
    for (const Guest &g : m_guests) {
        total += g.personCount();
    }
    return total;
}

int Event::placedPersons() const {
    int placed = 0;
    for (const SeatOccupancy &occupancy : m_occupancy) {
        if (occupancy.kind == SeatOccupancy::Kind::Guest) {
            ++placed;
        }
    }
    return placed;
}

int Event::placeholderCount() const {
    int placeholders = 0;
    for (const SeatOccupancy &occupancy : m_occupancy) {
        if (occupancy.kind == SeatOccupancy::Kind::Placeholder) {
            ++placeholders;
        }
    }
    return placeholders;
}

int Event::freeSeatCount() const {
    return m_floorPlan.seatCount() - static_cast<int>(m_occupancy.size());
}

void Event::setModified(bool modified) {
    if (m_modified != modified) {
        m_modified = modified;
        emit modifiedChanged(modified);
    }
}

void Event::markChanged() {
    setModified(true);
    emit changed();
}

void Event::clearSeat(SeatId seat) {
    if (m_occupancy.remove(seat)) {
        emit seatChanged(seat);
    }
}
