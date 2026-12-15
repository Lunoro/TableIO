#pragma once

#include "FloorPlan.h"
#include "Guest.h"
#include "SeatId.h"

#include <QDate>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

/// What occupies a single seat.
struct SeatOccupancy {
    enum class Kind { Free, Guest, Placeholder };

    Kind kind = Kind::Free;
    Guest::Id guestId = Guest::InvalidId; ///< only for Kind::Guest
    QString note;                         ///< internal note, only for Kind::Placeholder

    [[nodiscard]] bool isFree() const { return kind == Kind::Free; }
};

/// Result of Event::assignSeat - tells why an assignment failed.
enum class AssignResult { Ok, UnknownSeat, UnknownGuest, SeatOccupied, GuestFullyPlaced };

/// Summary of an import (see Event::mergeGuests).
struct MergeSummary {
    int added = 0;
    int updated = 0;
    int skipped = 0;
};

/**
 * One event: guest list, floor plan and the seat assignment.
 *
 * Event is the only place where data changes. It enforces every rule (a seat
 * holds at most one guest, a room gets at most as many seats as persons, a
 * renumbered table keeps its guests). The UI only listens to the signals and
 * redraws - so the staff view and the TV view can never show different states.
 */
class Event : public QObject {
    Q_OBJECT

public:
    explicit Event(FloorPlan floorPlan, QObject *parent = nullptr);

    // --- Master data ------------------------------------------------------------
    [[nodiscard]] const QString &name() const { return m_name; }
    void setName(const QString &name);
    [[nodiscard]] QDate date() const { return m_date; }
    void setDate(QDate date);

    // --- Guests -------------------------------------------------------------------
    [[nodiscard]] const QList<Guest> &guests() const { return m_guests; }
    [[nodiscard]] const Guest *guest(Guest::Id id) const;
    [[nodiscard]] const Guest *guestByRoom(int roomNumber) const;

    /// Adds the guest and returns its id. A preset id that is still free is kept
    /// (needed when loading); otherwise a new one is assigned.
    Guest::Id addGuest(Guest guest);

    /// Replaces the guest with the same id. If the room now has fewer persons
    /// than seats, the surplus seats are released.
    bool updateGuest(const Guest &guest);

    /// Removes the guest and releases its seats.
    bool removeGuest(Guest::Id id);

    /**
     * Takes over an imported list. Rooms that already exist are updated
     * (name and person count - state, display name, group, symbols and seats
     * stay) when @p updateExisting is set, otherwise skipped.
     */
    MergeSummary mergeGuests(const QList<Guest> &imported, bool updateExisting);

    /// All group names in use, sorted and without duplicates.
    [[nodiscard]] QStringList groups() const;

    // --- Seats --------------------------------------------------------------------
    [[nodiscard]] SeatOccupancy occupancy(SeatId seat) const;
    AssignResult assignSeat(SeatId seat, Guest::Id guestId);

    /// Blocks a free seat or changes the note of a placeholder.
    bool setPlaceholder(SeatId seat, const QString &note);
    bool releaseSeat(SeatId seat);
    int releaseSeatsOfGuest(Guest::Id guestId);

    /// Seats of the guest, sorted by table and seat number.
    [[nodiscard]] QList<SeatId> seatsOfGuest(Guest::Id guestId) const;

    /// How many of the guest's persons have no seat yet.
    [[nodiscard]] int openPersonCount(Guest::Id guestId) const;
    [[nodiscard]] PlacementStatus placementStatus(Guest::Id guestId) const;

    /**
     * Suggests up to @p count adjacent free seats at the table of @p start.
     * The first suggestion is @p start itself; after that always the free seat
     * closest to the ones already chosen. If the table has too few free seats
     * the list is shorter.
     */
    [[nodiscard]] QList<SeatId> suggestSeats(SeatId start, int count) const;

    // --- Floor plan -----------------------------------------------------------------
    [[nodiscard]] const FloorPlan &floorPlan() const { return m_floorPlan; }

    bool addTable(const Table &table);
    /// Removes the table; its seats are released.
    bool removeTable(int number);
    /// Gives the table a new number; guests and placeholders move along.
    bool renumberTable(int from, int to);
    bool moveTable(int number, QPointF delta);
    bool rotateTable(int number);
    SeatId addSeat(int tableNumber, QPointF position);
    /// Removes the seat; a guest or placeholder on it is released.
    bool removeSeat(SeatId seat);
    bool moveSeat(SeatId seat, QPointF position);
    /// Gives the seat a new number at its table; the occupancy moves along.
    bool renumberSeat(SeatId seat, int newNumber);

    /// Background areas (rooms, buffets, labels …), addressed by their index in FloorPlan::areas().
    int addArea(const Area &area);
    bool removeArea(int index);
    bool setAreaBounds(int index, const QRectF &bounds);
    bool setAreaText(int index, const QString &text);

    /// Removes every table and area, e.g. to draw a completely different venue.
    /// All seat assignments are released; returns how many.
    int clearFloorPlan();

    /// Replaces the whole layout, e.g. with a template. Occupancies of seats that
    /// do not exist in the new plan are dropped; returns how many.
    int setFloorPlan(const FloorPlan &floorPlan);

    // --- Statistics -----------------------------------------------------------------
    [[nodiscard]] int totalPersons() const;
    [[nodiscard]] int placedPersons() const;
    [[nodiscard]] int placeholderCount() const;
    [[nodiscard]] int freeSeatCount() const;

    /// true as soon as anything changed since the last save.
    [[nodiscard]] bool isModified() const { return m_modified; }
    void setModified(bool modified);

signals:
    /// The guest list changed (added, edited, removed).
    void guestsChanged();
    /// The occupancy of this seat changed.
    void seatChanged(SeatId seat);
    /// Tables or seats were added, removed, moved or renumbered.
    void floorPlanChanged();
    /// Anything changed - for progress, window title and autosave.
    void changed();
    void modifiedChanged(bool modified);

private:
    void markChanged();
    void clearSeat(SeatId seat);
    /// Moves occupancies whose seat id is changed by @p remap.
    template <typename Remap>
    void remapOccupancy(Remap remap);
    void finishFloorPlanEdit();

    QString m_name;
    QDate m_date;
    FloorPlan m_floorPlan;
    QList<Guest> m_guests;
    QHash<SeatId, SeatOccupancy> m_occupancy; // only contains occupied seats
    Guest::Id m_nextGuestId = 1;
    bool m_modified = false;
};
