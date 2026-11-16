#include "TestFramework.h"
#include "TestSupport.h"

#include "io/EventStorage.h"
#include "io/FloorPlanStorage.h"
#include "io/InhouseListParser.h"
#include "io/ServiceListPdf.h"

#include <QDir>

// Optional: writes a sample event, its service list and a floor plan template
// into a folder, to open them by hand in TableIO or a PDF viewer.
//   TABLEIO_DEMO_DIR=C:/temp/demo  tableio_tests demo_files
TEST(demo_files_are_written) {
    const QString directory = qEnvironmentVariable("TABLEIO_DEMO_DIR");
    if (directory.isEmpty()) {
        return;
    }
    QDir().mkpath(directory);

    Event event(FloorPlanStorage::defaultFloorPlan());
    event.setName(QStringLiteral("Silvester 2026 (Beispiel)"));
    event.setDate(QDate(2026, 12, 31));

    const auto list = InhouseListParser::parseFile(support::samplePdfPath());
    CHECK(list.has_value());
    if (!list) {
        return;
    }
    for (const InhouseEntry &entry : list->entries) {
        if (!entry.isHouseAccount()) {
            event.addGuest(Guest(entry.roomNumber, entry.lastName, entry.firstName, entry.personCount()));
        }
    }
    // Seat the first 30 rooms next to each other, give some a display name
    int placed = 0;
    for (const Guest &original : event.guests()) {
        if (placed % 3 == 0) {
            Guest guest = original;
            guest.setDisplayName(QStringLiteral("Familie %1").arg(guest.lastName()));
            event.updateGuest(guest);
        }
        for (const SeatId start : event.floorPlan().allSeats()) {
            const QList<SeatId> seats = event.suggestSeats(start, original.personCount());
            if (seats.size() == original.personCount()) {
                for (const SeatId seat : seats) {
                    event.assignSeat(seat, original.id());
                }
                break;
            }
        }
        if (++placed == 30) {
            break;
        }
    }
    event.setPlaceholder({704, 1}, QStringLiteral("Band"));

    const QDir target(directory);
    CHECK(EventStorage::save(event, target.filePath(QStringLiteral("beispiel.tableio"))));
    CHECK(FloorPlanStorage::save(event.floorPlan(), target.filePath(QStringLiteral("standard.tableplan"))));
    CHECK(ServiceListPdf::write(event, target.filePath(QStringLiteral("Serviceliste.pdf"))));
}
