#include "TestFramework.h"
#include "TestSupport.h"

#include "io/FloorPlanStorage.h"

#include <QFile>
#include <QJsonDocument>
#include <QLineF>
#include <QSet>
#include <QTemporaryDir>

namespace {

/// Seat numbers of a table in ascending order.
QList<int> seatNumbers(const Table &table) {
    QList<int> numbers;
    for (const Seat &seat : table.seats()) {
        numbers.append(seat.number);
    }
    return numbers;
}

/// The seat of @p table closest to @p corner (used to check the numbering direction).
int seatNearest(const Table &table, QPointF corner) {
    int best = 0;
    qreal bestDistance = 1e9;
    for (const Seat &seat : table.seats()) {
        const qreal distance = QLineF(seat.position, corner).length();
        if (distance < bestDistance) {
            bestDistance = distance;
            best = seat.number;
        }
    }
    return best;
}

} // namespace

TEST(seat_id_validity_and_text) {
    CHECK(!SeatId{}.isValid());
    CHECK(!(SeatId{203, 0}.isValid()));
    CHECK((SeatId{203, 4}.isValid()));
    CHECK_EQ((SeatId{203, 4}.toString()), QStringLiteral("203/4"));
    CHECK((SeatId{203, 4}) < (SeatId{204, 1})); // first by table, then by seat
    CHECK((SeatId{203, 2}) < (SeatId{203, 4}));
}

TEST(table_seat_numbers_are_unique_and_sorted) {
    Table table(7, TableShape::Rectangle, QRectF(0, 0, 30, 30));
    CHECK(table.addSeat(3, {1, 1}));
    CHECK(table.addSeat(1, {2, 2}));
    CHECK(!table.addSeat(3, {5, 5}));   // taken
    CHECK(!table.addSeat(0, {5, 5}));   // invalid
    CHECK_EQ(table.addSeat(QPointF(9, 9)), 4); // next free number above the highest
    CHECK_EQ(seatNumbers(table), (QList<int>{1, 3, 4}));

    CHECK(table.renumberSeat(4, 2));
    CHECK(!table.renumberSeat(1, 3));    // 3 is taken
    CHECK_EQ(seatNumbers(table), (QList<int>{1, 2, 3}));
    CHECK(table.removeSeat(2));
    CHECK(!table.removeSeat(2));
    CHECK(table.moveSeat(1, {40, 40}));
    CHECK_EQ(table.seat(1)->position, QPointF(40, 40));
}

TEST(table_translate_and_rotate) {
    Table table(1, TableShape::Rectangle, QRectF(0, 0, 20, 40));
    table.addSeat(1, {-9, 30});
    table.translate({100, 50});
    CHECK_EQ(table.bounds(), QRectF(100, 50, 20, 40));
    CHECK_EQ(table.seat(1)->position, QPointF(91, 80));

    // A quarter turn clockwise around the centre (110, 70): tall becomes wide,
    // a seat on the left-hand side moves to the top.
    table.rotateClockwise();
    CHECK_EQ(table.bounds(), QRectF(90, 60, 40, 20));
    CHECK_EQ(table.seat(1)->position, QPointF(100, 51));
    table.rotateClockwise();
    table.rotateClockwise();
    table.rotateClockwise();
    CHECK_EQ(table.bounds(), QRectF(100, 50, 20, 40)); // four turns = back to the start
    CHECK_EQ(table.seat(1)->position, QPointF(91, 80));
}

TEST(table_with_seats_numbers_clockwise) {
    // Tall rectangle: left side bottom to top, then right side top to bottom
    const Table tall = Table::withSeats(5, TableShape::Rectangle, QRectF(0, 0, 30, 60), 6);
    CHECK_EQ(tall.seatCount(), 6);
    CHECK_EQ(seatNearest(tall, {-10, 60}), 1);
    CHECK_EQ(seatNearest(tall, {-10, 0}), 3);
    CHECK_EQ(seatNearest(tall, {40, 0}), 4);
    CHECK_EQ(seatNearest(tall, {40, 60}), 6);

    // Wide rectangle: top side left to right, then bottom side right to left
    const Table wide = Table::withSeats(6, TableShape::Rectangle, QRectF(0, 0, 60, 30), 4);
    CHECK_EQ(seatNearest(wide, {0, -10}), 1);
    CHECK_EQ(seatNearest(wide, {60, -10}), 2);
    CHECK_EQ(seatNearest(wide, {60, 40}), 3);
    CHECK_EQ(seatNearest(wide, {0, 40}), 4);

    // Round: clockwise from just above the right-hand side
    const Table round = Table::withSeats(7, TableShape::Round, QRectF(0, 0, 60, 60), 8);
    CHECK_EQ(seatNearest(round, {100, 15}), 1);
    CHECK_EQ(seatNearest(round, {100, 45}), 2);
    CHECK_EQ(seatNearest(round, {15, -40}), 7);

    // Odd numbers put the extra chair on the first side
    CHECK_EQ(Table::withSeats(8, TableShape::Rectangle, QRectF(0, 0, 30, 60), 5).seatCount(), 5);
}

TEST(floorplan_lookup) {
    const FloorPlan plan = support::smallFloorPlan();
    CHECK_EQ(plan.tables().size(), 2);
    CHECK_EQ(plan.seatCount(), 6);
    CHECK(plan.table(1) != nullptr);
    CHECK(plan.table(3) == nullptr);
    CHECK(plan.contains({1, 4}));
    CHECK(!plan.contains({1, 5}));
    CHECK(!plan.contains({1, 0}));
    CHECK(!plan.contains({9, 1}));
    CHECK_EQ(plan.positionOf({1, 3}), QPointF(20, 0));
    CHECK_EQ(plan.positionOf({9, 9}), QPointF());
    CHECK_EQ(plan.allSeats().first(), (SeatId{1, 1}));
    CHECK_EQ(plan.allSeats().last(), (SeatId{2, 2}));
    CHECK_EQ(plan.nextTableNumber(), 3);
}

TEST(floorplan_table_edits) {
    FloorPlan plan;
    CHECK(plan.addTable(Table(30, TableShape::Rectangle, {})));
    CHECK(plan.addTable(Table(10, TableShape::Round, {})));
    CHECK(!plan.addTable(Table(10, TableShape::Rectangle, {}))); // duplicate number
    CHECK(!plan.addTable(Table(0, TableShape::Rectangle, {})));
    CHECK_EQ(plan.tables().first().number(), 10);                // kept sorted

    CHECK(plan.renumberTable(30, 5));
    CHECK(!plan.renumberTable(5, 10));                           // 10 exists
    CHECK(!plan.renumberTable(99, 100));
    CHECK_EQ(plan.tables().first().number(), 5);

    const SeatId added = plan.addSeat(5, {1, 2});
    CHECK_EQ(added, (SeatId{5, 1}));
    CHECK(!plan.addSeat(99, {1, 2}).isValid());
    CHECK(plan.renumberSeat(added, 9));
    CHECK(plan.contains({5, 9}));
    CHECK(plan.moveSeat({5, 9}, {7, 7}));
    CHECK_EQ(plan.positionOf({5, 9}), QPointF(7, 7));
    CHECK(plan.removeSeat({5, 9}));
    CHECK(plan.removeTable(5));
    CHECK(!plan.removeTable(5));
}

// --- The default plan ----------------------------------------------------------

TEST(default_floorplan_has_all_tables) {
    const FloorPlan plan = FloorPlanStorage::defaultFloorPlan();
    CHECK_EQ(plan.tables().size(), 27);
    CHECK_EQ(plan.seatCount(), 150);
    CHECK(!plan.areas().isEmpty());

    QSet<QPair<int, int>> positions;
    for (const SeatId seat : plan.allSeats()) {
        const QPointF position = plan.positionOf(seat);
        CHECK(QRectF(QPointF(0, 0), plan.size()).contains(position));
        positions.insert({qRound(position.x()), qRound(position.y())});
    }
    CHECK_EQ(positions.size(), 150);   // no two chairs on top of each other
}

TEST(default_floorplan_numbers_chairs_in_order) {
    const FloorPlan plan = FloorPlanStorage::defaultFloorPlan();
    const auto table = [&plan](int number) { return *plan.table(number); };
    const auto corner = [](const Table &t, qreal fx, qreal fy) {
        const QRectF b = t.bounds().adjusted(-15, -15, 15, 15);
        return QPointF(b.left() + fx * b.width(), b.top() + fy * b.height());
    };

    // 201: ten chairs, 1-5 on the left from the bottom up, 6-10 on the right downwards
    CHECK_EQ(table(201).seatCount(), 10);
    CHECK_EQ(seatNearest(table(201), corner(table(201), 0, 1)), 1);
    CHECK_EQ(seatNearest(table(201), corner(table(201), 0, 0)), 5);
    CHECK_EQ(seatNearest(table(201), corner(table(201), 1, 0)), 6);
    CHECK_EQ(seatNearest(table(201), corner(table(201), 1, 1)), 10);

    // 203-206: 1-2 left, 3-4 across the top, 5-6 right
    for (int number : {203, 204, 205, 206}) {
        const Table t = table(number);
        CHECK_EQ(t.seatCount(), 6);
        CHECK_EQ(seatNearest(t, corner(t, 0, 1)), 1);
        CHECK_EQ(seatNearest(t, corner(t, 0.1, 0)), 3);
        CHECK_EQ(seatNearest(t, corner(t, 0.9, 0)), 4);
        CHECK_EQ(seatNearest(t, corner(t, 1, 1)), 6);
    }

    // 207: 5-6 at the bottom, from right to left
    CHECK_EQ(seatNearest(table(207), corner(table(207), 1, 1)), 5);
    CHECK_EQ(seatNearest(table(207), corner(table(207), 0, 1)), 6);

    // 210-213: 1-2 on the right downwards, 3-4 on the left upwards
    for (int number : {210, 211, 212, 213}) {
        const Table t = table(number);
        CHECK_EQ(t.seatCount(), 4);
        CHECK_EQ(seatNearest(t, corner(t, 1, 0)), 1);
        CHECK_EQ(seatNearest(t, corner(t, 0, 0)), 4);
    }

    // Salon: 301-304 have 1-2 on top, 305-308 have 3-4 on top
    CHECK_EQ(seatNearest(table(308), corner(table(308), 0, 0)), 3);
    CHECK_EQ(seatNearest(table(308), corner(table(308), 1, 1)), 1);
    CHECK_EQ(seatNearest(table(301), corner(table(301), 0, 0)), 1);
    CHECK_EQ(seatNearest(table(301), corner(table(301), 0, 1)), 4);

    // Hall: 1 at the upper right, 7 at the upper left
    for (int number : {701, 702, 703, 704, 705, 706}) {
        const Table t = table(number);
        CHECK(t.shape() == TableShape::Round);
        CHECK_EQ(seatNearest(t, corner(t, 1, 0.35)), 1);
        CHECK_EQ(seatNearest(t, corner(t, 0.35, 0)), 7);
        CHECK_EQ(seatNearest(t, corner(t, 0.65, 1)), 3);
    }
}

// --- FloorPlanStorage --------------------------------------------------------

TEST(floorplan_json_roundtrip) {
    const FloorPlan original = FloorPlanStorage::defaultFloorPlan();
    QString error;
    const std::optional<FloorPlan> loaded = FloorPlanStorage::fromJson(FloorPlanStorage::toJson(original), &error);
    CHECK(loaded.has_value());
    CHECK(error.isEmpty());
    if (loaded) {
        CHECK(*loaded == original);
    }
}

TEST(floorplan_template_file_roundtrip) {
    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("Saal Übersicht.tableplan"));
    FloorPlan plan = support::smallFloorPlan();
    plan.addArea(Area{Area::Kind::Title, QRectF(1, 2, 3, 4), QStringLiteral("Küche")});

    QString error;
    CHECK(FloorPlanStorage::save(plan, path, &error));
    const std::optional<FloorPlan> loaded = FloorPlanStorage::load(path, &error);
    CHECK(loaded.has_value());
    if (loaded) {
        CHECK(*loaded == plan);
    }
}

TEST(floorplan_json_rejects_invalid_data) {
    QString error;
    CHECK(!FloorPlanStorage::fromJson(QJsonObject{{"format", "other"}}, &error).has_value());
    CHECK(error.contains("kein TableIO-Tischplan"));

    const QJsonObject duplicateTables = QJsonDocument::fromJson(R"({"format": "tableio-floorplan", "version": 1,
        "tables": [{"number": 4, "seats": []}, {"number": 4, "seats": []}]})").object();
    CHECK(!FloorPlanStorage::fromJson(duplicateTables, &error).has_value());
    CHECK(error.contains("4"));

    const QJsonObject duplicateSeats = QJsonDocument::fromJson(R"({"format": "tableio-floorplan", "version": 1,
        "tables": [{"number": 4, "seats": [{"number": 1}, {"number": 1}]}]})").object();
    CHECK(!FloorPlanStorage::fromJson(duplicateSeats, &error).has_value());
    CHECK(error.contains("Platznummer"));

    CHECK(!FloorPlanStorage::load(QStringLiteral("Z:/does/not/exist.tableplan"), &error).has_value());
}
