#pragma once

#include "Badge.h"

#include <QString>

/// How many of a booking's persons already have a seat.
enum class PlacementStatus { NotPlaced, PartiallyPlaced, FullyPlaced };

/**
 * One entry of the guest list: a room booking with one or more persons.
 *
 * This matches one line of the Protel in-house list. Persons are not stored
 * individually - all that matters is how many seats the room needs.
 */
class Guest {
public:
    using Id = int;
    static constexpr Id InvalidId = 0;

    Guest() = default;
    Guest(int roomNumber, const QString &lastName, const QString &firstName, int personCount);

    [[nodiscard]] Id id() const { return m_id; }
    void setId(Id id) { m_id = id; }

    [[nodiscard]] int roomNumber() const { return m_roomNumber; }
    void setRoomNumber(int roomNumber) { m_roomNumber = roomNumber; }

    [[nodiscard]] const QString &lastName() const { return m_lastName; }
    void setLastName(const QString &lastName) { m_lastName = lastName.trimmed(); }

    [[nodiscard]] const QString &firstName() const { return m_firstName; }
    void setFirstName(const QString &firstName) { m_firstName = firstName.trimmed(); }

    [[nodiscard]] int personCount() const { return m_personCount; }
    void setPersonCount(int personCount) { m_personCount = qMax(1, personCount); }

    /// German federal state (or "Ausland"); empty when unknown.
    [[nodiscard]] const QString &state() const { return m_state; }
    void setState(const QString &state) { m_state = state.trimmed(); }

    /// Free text for the name card, e.g. "Familie Müller".
    [[nodiscard]] const QString &displayName() const { return m_displayName; }
    void setDisplayName(const QString &displayName) { m_displayName = displayName.trimmed(); }

    /// Rooms that want to sit together share the same group name.
    [[nodiscard]] const QString &group() const { return m_group; }
    void setGroup(const QString &group) { m_group = group.trimmed(); }

    /// Symbols pinned to the guest, e.g. a yellow star for a VIP.
    [[nodiscard]] const Badges &badges() const { return m_badges; }
    void setBadges(const Badges &badges) { m_badges = badges; }

    /// Room number with three digits as used in the hotel ("022"); "–" without a room.
    [[nodiscard]] QString roomLabel() const;

    /// "Last name, first name" - how the guest appears in the guest list.
    [[nodiscard]] QString fullName() const;

    /// Text for the name card: the display name, otherwise "first name last name".
    [[nodiscard]] QString nameCardText() const;

    /// Short description for tooltips and dialogs, e.g. "Zimmer 125 – Mertens, Greta".
    [[nodiscard]] QString summary() const;

    /// Case-insensitive search over name, display name, group and room number.
    [[nodiscard]] bool matches(const QString &searchText) const;

    friend bool operator==(const Guest &, const Guest &) = default;

private:
    Id m_id = InvalidId;
    int m_roomNumber = 0;
    QString m_lastName;
    QString m_firstName;
    int m_personCount = 1;
    QString m_state;
    QString m_displayName;
    QString m_group;
    Badges m_badges;
};
