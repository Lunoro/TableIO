#pragma once

#include "SeatId.h"

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>

/// A single chair. The position is its centre in plan coordinates.
struct Seat {
    int number = 0;
    QPointF position;

    friend bool operator==(const Seat &, const Seat &) = default;
};

enum class TableShape { Rectangle, Round };

/// A table with its chairs. Seat numbers are unique per table and kept in ascending order.
class Table {
public:
    Table() = default;
    Table(int number, TableShape shape, const QRectF &bounds);

    /// Creates a table and arranges @p seatCount chairs around it, numbered clockwise.
    static Table withSeats(int number, TableShape shape, const QRectF &bounds, int seatCount);
    /// A reasonable table size for a new table with @p seatCount chairs.
    static QSizeF suggestedSize(TableShape shape, int seatCount);

    [[nodiscard]] int number() const { return m_number; }
    void setNumber(int number) { m_number = number; }
    [[nodiscard]] TableShape shape() const { return m_shape; }
    [[nodiscard]] const QRectF &bounds() const { return m_bounds; }

    [[nodiscard]] const QList<Seat> &seats() const { return m_seats; }
    [[nodiscard]] int seatCount() const { return static_cast<int>(m_seats.size()); }
    [[nodiscard]] const Seat *seat(int number) const;
    /// The smallest unused seat number above all existing ones.
    [[nodiscard]] int nextSeatNumber() const;

    /// Adds a chair with the given number; fails if the number is invalid or taken.
    bool addSeat(int number, QPointF position);
    /// Adds a chair with the next free number and returns that number.
    int addSeat(QPointF position);
    bool removeSeat(int number);
    bool moveSeat(int number, QPointF position);
    bool renumberSeat(int from, int to);

    /// Moves the table together with its chairs.
    void translate(QPointF delta);
    /// Turns the table and its chairs by 90° clockwise around the table centre.
    void rotateClockwise();

    friend bool operator==(const Table &, const Table &) = default;

private:
    void sortSeats();

    int m_number = 0;
    TableShape m_shape = TableShape::Rectangle;
    QRectF m_bounds;
    QList<Seat> m_seats;
};

/// A static background element: a room, a buffet, a label …
struct Area {
    enum class Kind { Room, Title, Terrace, DanceFloor, Service, Fixture, Bar, Divider, Text };

    Kind kind = Kind::Room;
    QRectF bounds;
    QString text;

    friend bool operator==(const Area &, const Area &) = default;
};

/**
 * The layout of the venue: background areas, tables and the position of every chair.
 *
 * The plan knows nothing about guests - who sits where is managed by Event.
 * All edits that may break a seat assignment (renumbering, removing) must go
 * through Event, which keeps both in sync.
 */
class FloorPlan {
public:
    [[nodiscard]] QSizeF size() const { return m_size; }
    void setSize(QSizeF size) { m_size = size; }

    /// Background areas in drawing order (later ones lie on top). They are addressed by index.
    [[nodiscard]] const QList<Area> &areas() const { return m_areas; }
    /// Adds an area on top of all others and returns its index.
    int addArea(const Area &area);
    bool removeArea(int index);
    bool setAreaBounds(int index, const QRectF &bounds);
    bool setAreaText(int index, const QString &text);

    /// Removes all tables and areas; the size stays.
    void clear();

    [[nodiscard]] const QList<Table> &tables() const { return m_tables; } // sorted by number
    [[nodiscard]] const Table *table(int number) const;
    [[nodiscard]] int nextTableNumber() const;

    /// Adds a table; fails if its number is invalid or already used.
    bool addTable(const Table &table);
    bool removeTable(int number);
    bool renumberTable(int from, int to);
    bool moveTable(int number, QPointF delta);
    bool rotateTable(int number);

    /// Adds a chair to a table; returns an invalid id if the table does not exist.
    SeatId addSeat(int tableNumber, QPointF position);
    bool removeSeat(SeatId seat);
    bool moveSeat(SeatId seat, QPointF position);
    bool renumberSeat(SeatId seat, int newNumber);

    [[nodiscard]] bool contains(SeatId seat) const;
    [[nodiscard]] int seatCount() const;
    /// All seats, sorted by table and seat number.
    [[nodiscard]] QList<SeatId> allSeats() const;
    /// Position of the seat; (0, 0) if it does not exist.
    [[nodiscard]] QPointF positionOf(SeatId seat) const;

    friend bool operator==(const FloorPlan &, const FloorPlan &) = default;

private:
    Table *mutableTable(int number);
    void sortTables();

    QSizeF m_size{1420, 820};
    QList<Area> m_areas;
    QList<Table> m_tables;
};
