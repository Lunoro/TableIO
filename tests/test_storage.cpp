#include "TestFramework.h"
#include "TestSupport.h"

#include "io/EventStorage.h"

#include <QFile>
#include <QTemporaryDir>

namespace {

/// An event with everything that can be saved.
std::unique_ptr<Event> populatedEvent() {
    auto event = support::smallEvent();
    Guest guest = *event->guest(1);
    guest.setState(QStringLiteral("Thüringen"));
    guest.setDisplayName(QStringLiteral("Familie Albrecht"));
    guest.setGroup(QStringLiteral("Reisegruppe Kranz"));
    event->updateGuest(guest);
    event->assignSeat({1, 1}, 1);
    event->assignSeat({1, 2}, 1);
    event->assignSeat({2, 1}, 2);
    event->setPlaceholder({1, 4}, QStringLiteral("für Sachsen freihalten"));
    return event;
}

} // namespace

TEST(storage_roundtrip_preserves_everything) {
    const auto original = populatedEvent();
    QString error;
    QStringList warnings;
    const auto loaded = EventStorage::fromJson(EventStorage::toJson(*original), support::smallFloorPlan(), &error, &warnings);

    CHECK(loaded != nullptr);
    CHECK(error.isEmpty());
    CHECK(warnings.isEmpty());
    CHECK_EQ(loaded->name(), QStringLiteral("Testabend"));
    CHECK_EQ(loaded->date(), QDate(2026, 12, 31));
    CHECK(loaded->guests() == original->guests());          // including ids, state, display name, group
    CHECK_EQ(loaded->seatsOfGuest(1), (QList<SeatId>{{1, 1}, {1, 2}}));
    CHECK_EQ(loaded->seatsOfGuest(2), (QList<SeatId>{{2, 1}}));
    CHECK(loaded->occupancy({1, 4}).kind == SeatOccupancy::Kind::Placeholder);
    CHECK_EQ(loaded->occupancy({1, 4}).note, QStringLiteral("für Sachsen freihalten"));
    CHECK(!loaded->isModified());                           // freshly loaded counts as saved

    // New guests never get an id that is already used after loading
    CHECK_EQ(loaded->addGuest(Guest(300, "Neu", "", 1)), 3);
}

TEST(storage_saves_and_loads_file_with_umlaut_path) {
    QTemporaryDir directory;
    CHECK(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("Silvester Übersicht.tableio"));

    const auto original = populatedEvent();
    QString error;
    CHECK(EventStorage::save(*original, path, &error));
    CHECK(error.isEmpty());
    CHECK(QFile::exists(path));

    const auto loaded = EventStorage::load(path, support::smallFloorPlan(), &error);
    CHECK(loaded != nullptr);
    CHECK(loaded->guests() == original->guests());
    CHECK_EQ(loaded->placedPersons(), 3);
}

TEST(storage_reports_missing_and_broken_files) {
    QString error;
    CHECK(EventStorage::load(QStringLiteral("Z:/gibt/es/nicht.tableio"), support::smallFloorPlan(), &error) == nullptr);
    CHECK(!error.isEmpty());

    error.clear();
    CHECK(EventStorage::fromJson("das ist kein JSON", support::smallFloorPlan(), &error) == nullptr);
    CHECK(!error.isEmpty());

    error.clear();
    CHECK(EventStorage::fromJson(R"({"format": "etwas-anderes", "version": 1})", support::smallFloorPlan(), &error) == nullptr);
    CHECK(error.contains("keine TableIO"));

    error.clear();
    CHECK(EventStorage::fromJson(R"({"format": "tableio-event", "version": 99})", support::smallFloorPlan(), &error) == nullptr);
    CHECK(error.contains("neueren"));
}

TEST(storage_save_fails_for_unwritable_path) {
    QString error;
    CHECK(!EventStorage::save(*support::smallEvent(), QStringLiteral("Z:/gibt/es/nicht/x.tableio"), &error));
    CHECK(!error.isEmpty());
}

TEST(storage_keeps_the_events_own_floor_plan) {
    // An edited layout (renumbered and moved table, extra chair) is part of the file.
    const auto original = populatedEvent();
    original->renumberTable(2, 20);
    original->moveTable(20, {15, 0});
    original->addSeat(20, {600, 600});

    // The fallback plan must not be used when the file has its own.
    const auto loaded = EventStorage::fromJson(EventStorage::toJson(*original), FloorPlan());
    CHECK(loaded != nullptr);
    if (loaded) {
        CHECK(loaded->floorPlan() == original->floorPlan());
        CHECK_EQ(loaded->seatsOfGuest(2), (QList<SeatId>{{20, 1}}));
    }
}

TEST(storage_reads_version_1_files_onto_the_fallback_plan) {
    // Version 1 had no floor plan in the file. Table 2 is missing in the fallback plan.
    const QByteArray versionOne = R"({"format": "tableio-event", "version": 1, "name": "Alt",
        "guests": [{"id": 1, "room": 101, "lastName": "Albrecht", "persons": 2},
                   {"id": 2, "room": 102, "lastName": "Baumann", "persons": 3}],
        "seats": [{"table": 1, "seat": 1, "guest": 1}, {"table": 1, "seat": 2, "guest": 1},
                  {"table": 2, "seat": 1, "guest": 2}]})";
    FloorPlan smallerPlan;
    smallerPlan.addTable(*support::smallFloorPlan().table(1));

    QStringList warnings;
    const auto loaded = EventStorage::fromJson(versionOne, smallerPlan, nullptr, &warnings);
    CHECK(loaded != nullptr);
    if (!loaded) {
        return;
    }
    CHECK(loaded->floorPlan() == smallerPlan);
    CHECK_EQ(warnings.size(), 1);
    CHECK(warnings.first().contains("2/1"));
    CHECK_EQ(loaded->seatsOfGuest(1).size(), 2);  // the rest is kept
    CHECK(loaded->seatsOfGuest(2).isEmpty());
}

TEST(storage_rejects_broken_floor_plan) {
    const QByteArray broken = R"({"format": "tableio-event", "version": 2,
        "floorPlan": {"format": "tableio-floorplan", "version": 1,
                      "tables": [{"number": 3, "seats": []}, {"number": 3, "seats": []}]}})";
    QString error;
    CHECK(EventStorage::fromJson(broken, support::smallFloorPlan(), &error) == nullptr);
    CHECK(error.contains("3"));
}

TEST(storage_tolerates_missing_optional_fields) {
    const QByteArray minimal = R"({"format": "tableio-event", "version": 1,
        "guests": [{"id": 5, "room": 12, "lastName": "Solo"}]})";
    const auto loaded = EventStorage::fromJson(minimal, support::smallFloorPlan());
    CHECK(loaded != nullptr);
    CHECK_EQ(loaded->guests().size(), 1);
    CHECK_EQ(loaded->guest(5)->personCount(), 1);
    CHECK(loaded->guest(5)->state().isEmpty());
    CHECK(!loaded->date().isValid());
}
