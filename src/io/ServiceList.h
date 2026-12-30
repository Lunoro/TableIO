#pragma once

#include <QList>
#include <QString>

class Event;

/// One line of the service list: a guest at one table (or still without a table).
struct ServiceListRow {
    int table = 0;        ///< 0 = no table yet
    QList<int> seats;     ///< seat numbers at that table, ascending
    QString room;         ///< "022", "–" without a room
    QString name;         ///< "last name, first name"
    QString nameCard;     ///< what goes on the card on the table
    int persons = 0;      ///< persons in this line: seats at the table, or persons still open

    [[nodiscard]] bool hasTable() const { return table > 0; }
    /// The house is the hundreds digit of the room: "022" -> 0, "436" -> 4; -1 without a room.
    [[nodiscard]] int house() const;

    friend bool operator==(const ServiceListRow &, const ServiceListRow &) = default;
};

/// Figures for the total line at the end of the list.
struct ServiceListTotals {
    int guests = 0;       ///< guest entries (rooms)
    int persons = 0;
    int placedPersons = 0;
    int openPersons = 0;
    int placeholders = 0;
    int tables = 0;       ///< tables with at least one guest

    friend bool operator==(const ServiceListTotals &, const ServiceListTotals &) = default;
};

/**
 * The content of the service list - which name card goes on which table.
 *
 * Every guest appears: first everyone with a seat, then - as a block of its own
 * at the end ("ohne Tisch") - all persons still without one. Both parts are
 * sorted by room number and therefore house by house; guests without a room come
 * last in their part, sorted by name. A guest whose room is split over two tables
 * gets a line for each, sorted by table.
 *
 * How the list ends up on paper lives in ServiceListPdf.
 */
class ServiceList {
public:
    static QList<ServiceListRow> rows(const Event &event);
    static ServiceListTotals totals(const Event &event);
};
