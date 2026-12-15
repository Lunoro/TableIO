#include "TestFramework.h"
#include "TestSupport.h"

using support::smallEvent;

TEST(event_assigns_ids_to_guests) {
    const auto event = smallEvent();
    CHECK_EQ(event->guests().size(), 2);
    CHECK_EQ(event->guests().at(0).id(), 1);
    CHECK_EQ(event->guests().at(1).id(), 2);
    CHECK(event->guest(1) != nullptr);
    CHECK(event->guest(99) == nullptr);
    CHECK_EQ(event->guestByRoom(102)->lastName(), QStringLiteral("Baumann"));
    CHECK(event->guestByRoom(999) == nullptr);
    CHECK(event->guestByRoom(0) == nullptr);
}

TEST(event_keeps_free_preset_id_and_replaces_taken_one) {
    const auto event = smallEvent();
    Guest preset(201, "Claussen", "Clara", 1);
    preset.setId(40);
    CHECK_EQ(event->addGuest(preset), 40);          // a free id is kept (needed when loading)
    CHECK_EQ(event->addGuest(preset), 41);          // the same id again: new id
    CHECK_EQ(event->addGuest(Guest(202, "Dietrich", "Dieter", 1)), 42);
}

TEST(event_assign_seat_enforces_rules) {
    const auto event = smallEvent();
    CHECK_EQ(event->assignSeat({9, 1}, 1), AssignResult::UnknownSeat);
    CHECK_EQ(event->assignSeat({1, 1}, 99), AssignResult::UnknownGuest);

    CHECK_EQ(event->assignSeat({1, 1}, 1), AssignResult::Ok);
    CHECK_EQ(event->assignSeat({1, 1}, 1), AssignResult::Ok);            // already sits there
    CHECK_EQ(event->assignSeat({1, 1}, 2), AssignResult::SeatOccupied);  // seat is taken
    CHECK_EQ(event->assignSeat({1, 2}, 1), AssignResult::Ok);
    CHECK_EQ(event->assignSeat({1, 3}, 1), AssignResult::GuestFullyPlaced); // the room only has 2 persons

    CHECK_EQ(event->seatsOfGuest(1), (QList<SeatId>{{1, 1}, {1, 2}}));
    CHECK_EQ(event->occupancy({1, 1}).guestId, 1);
    CHECK(event->occupancy({1, 3}).isFree());
}

TEST(event_placement_status_and_open_persons) {
    const auto event = smallEvent();
    CHECK_EQ(event->placementStatus(2), PlacementStatus::NotPlaced);
    CHECK_EQ(event->openPersonCount(2), 3);
    event->assignSeat({1, 1}, 2);
    CHECK_EQ(event->placementStatus(2), PlacementStatus::PartiallyPlaced);
    CHECK_EQ(event->openPersonCount(2), 2);
    event->assignSeat({1, 2}, 2);
    event->assignSeat({1, 3}, 2);
    CHECK_EQ(event->placementStatus(2), PlacementStatus::FullyPlaced);
    CHECK_EQ(event->openPersonCount(2), 0);
    CHECK_EQ(event->placementStatus(99), PlacementStatus::NotPlaced);
    CHECK_EQ(event->openPersonCount(99), 0);
}

TEST(event_placeholder_rules) {
    const auto event = smallEvent();
    CHECK(!event->setPlaceholder({9, 9}, "x"));
    CHECK(event->setPlaceholder({1, 1}, "  für Sachsen  "));
    CHECK_EQ(event->occupancy({1, 1}).note, QStringLiteral("für Sachsen")); // note is trimmed
    CHECK(event->occupancy({1, 1}).kind == SeatOccupancy::Kind::Placeholder);
    CHECK_EQ(event->assignSeat({1, 1}, 1), AssignResult::SeatOccupied);

    CHECK(event->setPlaceholder({1, 1}, "neue Notiz"));   // changing the note is allowed
    CHECK_EQ(event->occupancy({1, 1}).note, QStringLiteral("neue Notiz"));

    event->assignSeat({1, 2}, 1);
    CHECK(!event->setPlaceholder({1, 2}, "x"));            // a guest never silently loses a seat
    CHECK_EQ(event->occupancy({1, 2}).guestId, 1);
    CHECK_EQ(event->placeholderCount(), 1);
}

TEST(event_release_seats) {
    const auto event = smallEvent();
    event->assignSeat({1, 1}, 2);
    event->assignSeat({1, 2}, 2);
    event->setPlaceholder({2, 1}, "");

    CHECK(event->releaseSeat({1, 1}));
    CHECK(!event->releaseSeat({1, 1}));   // was already free
    CHECK(event->releaseSeat({2, 1}));    // placeholder
    CHECK_EQ(event->seatsOfGuest(2), (QList<SeatId>{{1, 2}}));

    event->assignSeat({1, 3}, 2);
    CHECK_EQ(event->releaseSeatsOfGuest(2), 2);
    CHECK_EQ(event->releaseSeatsOfGuest(2), 0);
    CHECK_EQ(event->freeSeatCount(), 6);
}

TEST(event_update_guest_releases_surplus_seats) {
    const auto event = smallEvent();
    event->assignSeat({1, 1}, 2);
    event->assignSeat({1, 2}, 2);
    event->assignSeat({2, 1}, 2);

    Guest smaller = *event->guest(2);
    smaller.setPersonCount(1);
    smaller.setState("Sachsen");
    CHECK(event->updateGuest(smaller));
    CHECK_EQ(event->guest(2)->state(), QStringLiteral("Sachsen"));
    CHECK_EQ(event->seatsOfGuest(2), (QList<SeatId>{{1, 1}})); // the seats at the end are dropped

    Guest unknown(1, "X", "Y", 1);
    unknown.setId(77);
    CHECK(!event->updateGuest(unknown));
}

TEST(event_remove_guest_frees_seats) {
    const auto event = smallEvent();
    event->assignSeat({1, 1}, 1);
    event->assignSeat({1, 2}, 1);
    CHECK(event->removeGuest(1));
    CHECK(!event->removeGuest(1));
    CHECK(event->guest(1) == nullptr);
    CHECK(event->occupancy({1, 1}).isFree());
    CHECK(event->occupancy({1, 2}).isFree());
    CHECK_EQ(event->guests().size(), 1);
}

TEST(event_statistics) {
    const auto event = smallEvent();
    CHECK_EQ(event->totalPersons(), 5);
    CHECK_EQ(event->placedPersons(), 0);
    CHECK_EQ(event->freeSeatCount(), 6);
    event->assignSeat({1, 1}, 1);
    event->setPlaceholder({2, 2}, "");
    CHECK_EQ(event->placedPersons(), 1);
    CHECK_EQ(event->placeholderCount(), 1);
    CHECK_EQ(event->freeSeatCount(), 4);
}

// --- Neighbouring seats ------------------------------------------------------

TEST(event_suggests_adjacent_seats) {
    const auto event = smallEvent();
    // Table 1 is a row: start somewhere, then the closest ones
    CHECK_EQ(event->suggestSeats({1, 1}, 3), (QList<SeatId>{{1, 1}, {1, 2}, {1, 3}}));
    CHECK_EQ(event->suggestSeats({1, 4}, 2), (QList<SeatId>{{1, 4}, {1, 3}}));
    CHECK_EQ(event->suggestSeats({1, 2}, 1), (QList<SeatId>{{1, 2}}));
}

TEST(event_suggestion_skips_occupied_seats_and_stays_at_table) {
    const auto event = smallEvent();
    event->setPlaceholder({1, 2}, "");
    // 1/2 is blocked -> the next free seat is 1/3
    CHECK_EQ(event->suggestSeats({1, 1}, 2), (QList<SeatId>{{1, 1}, {1, 3}}));
    // More persons than free seats at the table: the list is shorter, other tables stay untouched
    CHECK_EQ(event->suggestSeats({2, 1}, 5), (QList<SeatId>{{2, 1}, {2, 2}}));
}

TEST(event_suggestion_is_empty_for_invalid_start) {
    const auto event = smallEvent();
    event->assignSeat({1, 1}, 1);
    CHECK(event->suggestSeats({1, 1}, 2).isEmpty());  // start seat occupied
    CHECK(event->suggestSeats({9, 1}, 2).isEmpty());  // table does not exist
    CHECK(event->suggestSeats({1, 2}, 0).isEmpty());
}

// --- Merging an import ------------------------------------------------------

TEST(event_merge_adds_updates_and_skips) {
    const auto event = smallEvent();
    Guest existing = *event->guest(1);
    existing.setState("Bayern");
    existing.setDisplayName("Familie Albrecht");
    existing.setBadges({{BadgeSymbol::Star, BadgeColour::Yellow}});
    event->updateGuest(existing);
    event->assignSeat({1, 1}, 1);

    const QList<Guest> imported = {
        Guest(101, "Albrecht-Neu", "Anna", 2), // existing room, new name
        Guest(102, "Baumann", "Bernd", 3),     // unchanged
        Guest(103, "Claussen", "Clara", 2),    // new
    };
    const MergeSummary summary = event->mergeGuests(imported, true);
    CHECK_EQ(summary.added, 1);
    CHECK_EQ(summary.updated, 1);
    CHECK_EQ(summary.skipped, 1);

    const Guest *updated = event->guestByRoom(101);
    CHECK_EQ(updated->lastName(), QStringLiteral("Albrecht-Neu"));
    CHECK_EQ(updated->state(), QStringLiteral("Bayern"));                  // own details stay
    CHECK_EQ(updated->displayName(), QStringLiteral("Familie Albrecht"));
    CHECK(updated->badges() == existing.badges());
    CHECK_EQ(event->seatsOfGuest(updated->id()), (QList<SeatId>{{1, 1}})); // and so does the seat
    CHECK(event->guestByRoom(103) != nullptr);
}

TEST(event_merge_without_update_keeps_existing_guests) {
    const auto event = smallEvent();
    const MergeSummary summary = event->mergeGuests({Guest(101, "Anders", "Anna", 4)}, false);
    CHECK_EQ(summary.skipped, 1);
    CHECK_EQ(summary.updated, 0);
    CHECK_EQ(event->guestByRoom(101)->lastName(), QStringLiteral("Albrecht"));
    CHECK_EQ(event->guestByRoom(101)->personCount(), 2);
}

TEST(event_groups_are_sorted_and_unique) {
    const auto event = smallEvent();
    for (const char *group : {"Kranz", "", "Abel", "Kranz"}) {
        Guest guest(0, "Gast", "", 1);
        guest.setGroup(group);
        event->addGuest(guest);
    }
    CHECK_EQ(event->groups(), (QStringList{"Abel", "Kranz"}));
}

// --- Signals and modification state -----------------------------------------

TEST(event_emits_signals_and_tracks_modification) {
    const auto event = smallEvent();
    int guestsChanged = 0;
    int changed = 0;
    QList<SeatId> seatsChanged;
    QObject::connect(event.get(), &Event::guestsChanged, [&guestsChanged] { ++guestsChanged; });
    QObject::connect(event.get(), &Event::changed, [&changed] { ++changed; });
    QObject::connect(event.get(), &Event::seatChanged, [&seatsChanged](SeatId seat) { seatsChanged.append(seat); });

    CHECK(!event->isModified());
    event->assignSeat({1, 1}, 1);
    CHECK(event->isModified());
    CHECK_EQ(seatsChanged, (QList<SeatId>{{1, 1}}));
    CHECK_EQ(changed, 1);

    event->setModified(false);
    event->assignSeat({1, 1}, 1);        // changes nothing -> no signal, not "modified"
    event->setName(event->name());
    CHECK(!event->isModified());
    CHECK_EQ(changed, 1);

    event->addGuest(Guest(300, "Neu", "", 1));
    CHECK_EQ(guestsChanged, 1);
    event->removeGuest(1);               // releases 1/1
    CHECK_EQ(guestsChanged, 2);
    CHECK_EQ(seatsChanged.size(), 2);
    CHECK(event->isModified());
}
