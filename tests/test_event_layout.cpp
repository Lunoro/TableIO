#include "TestFramework.h"
#include "TestSupport.h"

using support::smallEvent;

TEST(event_add_and_remove_table) {
    const auto event = smallEvent();
    int layoutChanges = 0;
    QObject::connect(event.get(), &Event::floorPlanChanged, [&layoutChanges] { ++layoutChanges; });

    CHECK(event->addTable(Table::withSeats(5, TableShape::Round, QRectF(100, 100, 60, 60), 6)));
    CHECK(!event->addTable(Table(5, TableShape::Rectangle, {})));   // number taken
    CHECK_EQ(event->floorPlan().seatCount(), 12);
    CHECK_EQ(layoutChanges, 1);
    CHECK(event->isModified());

    event->assignSeat({5, 1}, 1);
    event->setPlaceholder({5, 2}, "Band");
    CHECK(event->removeTable(5));
    CHECK(!event->removeTable(5));
    CHECK(event->seatsOfGuest(1).isEmpty());   // the guest's seat is released
    CHECK_EQ(event->placeholderCount(), 0);
    CHECK_EQ(event->freeSeatCount(), 6);
}

TEST(event_renumber_table_moves_occupancy) {
    const auto event = smallEvent();
    event->assignSeat({1, 1}, 1);
    event->assignSeat({1, 2}, 1);
    event->setPlaceholder({1, 4}, "Technik");

    CHECK(event->renumberTable(1, 7));
    CHECK(!event->renumberTable(7, 2));        // 2 exists
    CHECK(!event->renumberTable(99, 100));
    CHECK(event->floorPlan().table(1) == nullptr);
    CHECK_EQ(event->seatsOfGuest(1), (QList<SeatId>{{7, 1}, {7, 2}}));
    CHECK_EQ(event->occupancy({7, 4}).note, QStringLiteral("Technik"));
    CHECK(event->occupancy({1, 1}).isFree());
}

TEST(event_renumber_seat_moves_occupancy) {
    const auto event = smallEvent();
    event->assignSeat({1, 3}, 2);
    CHECK(event->renumberSeat({1, 3}, 9));
    CHECK(!event->renumberSeat({1, 9}, 1));    // 1 exists at that table
    CHECK(!event->renumberSeat({1, 3}, 5));    // seat 3 no longer exists
    CHECK_EQ(event->seatsOfGuest(2), (QList<SeatId>{{1, 9}}));
    CHECK(event->floorPlan().contains({1, 9}));
    CHECK(!event->floorPlan().contains({1, 3}));
}

TEST(event_add_move_and_remove_seat) {
    const auto event = smallEvent();
    const SeatId added = event->addSeat(2, {520, 500});
    CHECK_EQ(added, (SeatId{2, 3}));
    CHECK(!event->addSeat(99, {0, 0}).isValid());

    CHECK(event->moveSeat(added, {530, 505}));
    CHECK_EQ(event->floorPlan().positionOf(added), QPointF(530, 505));

    event->assignSeat(added, 1);
    CHECK(event->removeSeat(added));
    CHECK(!event->removeSeat(added));
    CHECK(event->seatsOfGuest(1).isEmpty());
}

TEST(event_move_and_rotate_table_keep_occupancy) {
    const auto event = smallEvent();
    event->assignSeat({1, 1}, 1);
    const QPointF before = event->floorPlan().positionOf({1, 1});
    CHECK(event->moveTable(1, {100, 0}));
    CHECK_EQ(event->floorPlan().positionOf({1, 1}), before + QPointF(100, 0));
    CHECK(event->rotateTable(1));
    CHECK(!event->rotateTable(42));
    CHECK_EQ(event->seatsOfGuest(1), (QList<SeatId>{{1, 1}}));
}

TEST(event_set_floor_plan_drops_missing_seats) {
    const auto event = smallEvent();
    event->assignSeat({1, 1}, 1);
    event->assignSeat({2, 1}, 2);
    event->setPlaceholder({2, 2}, "x");

    FloorPlan onlyFirstTable;
    onlyFirstTable.addTable(*support::smallFloorPlan().table(1));
    CHECK_EQ(event->setFloorPlan(onlyFirstTable), 2);   // 2/1 and 2/2 are gone
    CHECK_EQ(event->seatsOfGuest(1), (QList<SeatId>{{1, 1}}));
    CHECK(event->seatsOfGuest(2).isEmpty());
    CHECK_EQ(event->placeholderCount(), 0);
    CHECK_EQ(event->floorPlan().tables().size(), 1);
}
