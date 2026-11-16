#include "FloorPlan.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

/// Distance between a table edge and the centre of a chair placed next to it.
constexpr qreal SeatGap = 9.0;

/// Centre of slot @p index when @p count slots share a length.
qreal spread(qreal from, qreal length, int count, int index) {
    return from + (index + 0.5) * length / count;
}

} // namespace

// --- Table -------------------------------------------------------------------

Table::Table(int number, TableShape shape, const QRectF &bounds)
    : m_number(number), m_shape(shape), m_bounds(bounds) {
}

Table Table::withSeats(int number, TableShape shape, const QRectF &bounds, int seatCount) {
    Table table(number, shape, bounds);
    if (seatCount <= 0) {
        return table;
    }
    const QPointF centre = bounds.center();

    if (shape == TableShape::Round) {
        // Evenly around the table, clockwise, starting just above the right-hand side.
        const qreal radius = qMax(bounds.width(), bounds.height()) / 2.0 + SeatGap + 4;
        const qreal step = 360.0 / seatCount;
        for (int i = 0; i < seatCount; ++i) {
            const qreal angle = qDegreesToRadians(-step / 2.0 + i * step);
            table.addSeat(i + 1, centre + QPointF(std::cos(angle), std::sin(angle)) * radius);
        }
        return table;
    }

    // Rectangular: chairs along the two long sides, numbered clockwise.
    const int firstSide = (seatCount + 1) / 2;
    const int secondSide = seatCount - firstSide;
    if (bounds.height() >= bounds.width()) {
        // Left side bottom to top, then right side top to bottom.
        for (int i = 0; i < firstSide; ++i) {
            table.addSeat(i + 1, QPointF(bounds.left() - SeatGap,
                                         spread(bounds.top(), bounds.height(), firstSide, firstSide - 1 - i)));
        }
        for (int i = 0; i < secondSide; ++i) {
            table.addSeat(firstSide + i + 1, QPointF(bounds.right() + SeatGap,
                                                     spread(bounds.top(), bounds.height(), secondSide, i)));
        }
    } else {
        // Top side left to right, then bottom side right to left.
        for (int i = 0; i < firstSide; ++i) {
            table.addSeat(i + 1, QPointF(spread(bounds.left(), bounds.width(), firstSide, i),
                                         bounds.top() - SeatGap));
        }
        for (int i = 0; i < secondSide; ++i) {
            table.addSeat(firstSide + i + 1,
                          QPointF(spread(bounds.left(), bounds.width(), secondSide, secondSide - 1 - i),
                                  bounds.bottom() + SeatGap));
        }
    }
    return table;
}

QSizeF Table::suggestedSize(TableShape shape, int seatCount) {
    if (shape == TableShape::Round) {
        const qreal diameter = qMax(50.0, seatCount * 9.0);
        return {diameter, diameter};
    }
    return {34.0, qMax(30.0, (seatCount + 1) / 2 * 15.0)};
}

const Seat *Table::seat(int number) const {
    const auto found = std::find_if(m_seats.begin(), m_seats.end(),
                                    [number](const Seat &seat) { return seat.number == number; });
    return found == m_seats.end() ? nullptr : &*found;
}

int Table::nextSeatNumber() const {
    return m_seats.isEmpty() ? 1 : m_seats.last().number + 1;
}

bool Table::addSeat(int number, QPointF position) {
    if (number <= 0 || seat(number) != nullptr) {
        return false;
    }
    m_seats.append(Seat{number, position});
    sortSeats();
    return true;
}

int Table::addSeat(QPointF position) {
    const int number = nextSeatNumber();
    addSeat(number, position);
    return number;
}

bool Table::removeSeat(int number) {
    return m_seats.removeIf([number](const Seat &seat) { return seat.number == number; }) > 0;
}

bool Table::moveSeat(int number, QPointF position) {
    for (Seat &seat : m_seats) {
        if (seat.number == number) {
            seat.position = position;
            return true;
        }
    }
    return false;
}

bool Table::renumberSeat(int from, int to) {
    if (from == to) {
        return seat(from) != nullptr;
    }
    if (to <= 0 || seat(to) != nullptr) {
        return false;
    }
    for (Seat &seat : m_seats) {
        if (seat.number == from) {
            seat.number = to;
            sortSeats();
            return true;
        }
    }
    return false;
}

void Table::translate(QPointF delta) {
    m_bounds.translate(delta);
    for (Seat &seat : m_seats) {
        seat.position += delta;
    }
}

void Table::rotateClockwise() {
    // With the y axis pointing down, a clockwise quarter turn maps (dx, dy) to (-dy, dx).
    const QPointF centre = m_bounds.center();
    for (Seat &seat : m_seats) {
        const QPointF offset = seat.position - centre;
        seat.position = centre + QPointF(-offset.y(), offset.x());
    }
    const QSizeF turned = m_bounds.size().transposed();
    m_bounds = QRectF(centre.x() - turned.width() / 2, centre.y() - turned.height() / 2,
                      turned.width(), turned.height());
}

void Table::sortSeats() {
    std::sort(m_seats.begin(), m_seats.end(), [](const Seat &a, const Seat &b) { return a.number < b.number; });
}

// --- FloorPlan ---------------------------------------------------------------

int FloorPlan::addArea(const Area &area) {
    m_areas.append(area);
    return static_cast<int>(m_areas.size()) - 1;
}

bool FloorPlan::removeArea(int index) {
    if (index < 0 || index >= m_areas.size()) {
        return false;
    }
    m_areas.removeAt(index);
    return true;
}

bool FloorPlan::setAreaBounds(int index, const QRectF &bounds) {
    if (index < 0 || index >= m_areas.size() || bounds.width() <= 0 || bounds.height() <= 0) {
        return false;
    }
    m_areas[index].bounds = bounds;
    return true;
}

bool FloorPlan::setAreaText(int index, const QString &text) {
    if (index < 0 || index >= m_areas.size()) {
        return false;
    }
    m_areas[index].text = text;
    return true;
}

void FloorPlan::clear() {
    m_areas.clear();
    m_tables.clear();
}

const Table *FloorPlan::table(int number) const {
    const auto found = std::find_if(m_tables.begin(), m_tables.end(),
                                    [number](const Table &t) { return t.number() == number; });
    return found == m_tables.end() ? nullptr : &*found;
}

Table *FloorPlan::mutableTable(int number) {
    const auto found = std::find_if(m_tables.begin(), m_tables.end(),
                                    [number](const Table &t) { return t.number() == number; });
    return found == m_tables.end() ? nullptr : &*found;
}

int FloorPlan::nextTableNumber() const {
    int highest = 0;
    for (const Table &t : m_tables) {
        highest = qMax(highest, t.number());
    }
    return highest + 1;
}

bool FloorPlan::addTable(const Table &table) {
    if (table.number() <= 0 || this->table(table.number()) != nullptr) {
        return false;
    }
    m_tables.append(table);
    sortTables();
    return true;
}

bool FloorPlan::removeTable(int number) {
    return m_tables.removeIf([number](const Table &t) { return t.number() == number; }) > 0;
}

bool FloorPlan::renumberTable(int from, int to) {
    Table *t = mutableTable(from);
    if (t == nullptr) {
        return false;
    }
    if (from == to) {
        return true;
    }
    if (to <= 0 || table(to) != nullptr) {
        return false;
    }
    t->setNumber(to);
    sortTables();
    return true;
}

bool FloorPlan::moveTable(int number, QPointF delta) {
    Table *t = mutableTable(number);
    if (t == nullptr) {
        return false;
    }
    t->translate(delta);
    return true;
}

bool FloorPlan::rotateTable(int number) {
    Table *t = mutableTable(number);
    if (t == nullptr) {
        return false;
    }
    t->rotateClockwise();
    return true;
}

SeatId FloorPlan::addSeat(int tableNumber, QPointF position) {
    Table *t = mutableTable(tableNumber);
    if (t == nullptr) {
        return {};
    }
    return SeatId{tableNumber, t->addSeat(position)};
}

bool FloorPlan::removeSeat(SeatId seat) {
    Table *t = mutableTable(seat.table);
    return t != nullptr && t->removeSeat(seat.seat);
}

bool FloorPlan::moveSeat(SeatId seat, QPointF position) {
    Table *t = mutableTable(seat.table);
    return t != nullptr && t->moveSeat(seat.seat, position);
}

bool FloorPlan::renumberSeat(SeatId seat, int newNumber) {
    Table *t = mutableTable(seat.table);
    return t != nullptr && t->renumberSeat(seat.seat, newNumber);
}

bool FloorPlan::contains(SeatId seat) const {
    const Table *t = table(seat.table);
    return t != nullptr && t->seat(seat.seat) != nullptr;
}

int FloorPlan::seatCount() const {
    int count = 0;
    for (const Table &t : m_tables) {
        count += t.seatCount();
    }
    return count;
}

QList<SeatId> FloorPlan::allSeats() const {
    QList<SeatId> seats;
    for (const Table &t : m_tables) {
        for (const Seat &seat : t.seats()) {
            seats.append(SeatId{t.number(), seat.number});
        }
    }
    return seats;
}

QPointF FloorPlan::positionOf(SeatId seat) const {
    const Table *t = table(seat.table);
    const Seat *s = t ? t->seat(seat.seat) : nullptr;
    return s ? s->position : QPointF();
}

void FloorPlan::sortTables() {
    std::sort(m_tables.begin(), m_tables.end(), [](const Table &a, const Table &b) { return a.number() < b.number(); });
}
