#include "TestFramework.h"
#include "TestSupport.h"

#include "io/FloorPlanStorage.h"
#include "io/InhouseListParser.h"
#include "io/PdfTextExtractor.h"
#include "io/ServiceList.h"
#include "io/ServiceListPdf.h"

#include <QBuffer>
#include <QFile>
#include <QTemporaryDir>

// Printing a row in CHECK_EQ failure messages
inline QDebug operator<<(QDebug debug, const ServiceListRow &row) {
    QDebugStateSaver saver(debug);
    return debug.nospace() << "{" << row.table << ", " << row.seats << ", " << row.room << ", " << row.name << ", "
                           << row.nameCard << ", " << row.persons << "}";
}

namespace {

/// Event on the small plan: 101 at table 2, 102 split over tables 1 and 2 with one person open,
/// 103 without any seat, plus a placeholder.
std::unique_ptr<Event> seatedEvent() {
    auto event = support::smallEvent();
    Guest albrecht = *event->guest(1);
    albrecht.setDisplayName(QStringLiteral("Familie Albrecht"));
    event->updateGuest(albrecht);
    event->addGuest(Guest(103, "Claussen", "Clara", 2));
    event->addGuest(Guest(0, "Kabarett", "", 1));             // no room

    event->assignSeat({2, 1}, 1);
    event->assignSeat({2, 2}, 1);
    event->assignSeat({1, 3}, 2);
    event->assignSeat({1, 1}, 2);
    event->setPlaceholder({1, 4}, QStringLiteral("Technik"));
    return event;
}

/// Text lines of a PDF file, read back with our own importer.
QStringList pdfLines(const QString &path) {
    const std::optional<QStringList> lines = PdfTextExtractor::extractLines(path);
    return lines.value_or(QStringList());
}

int indexOfLineContaining(const QStringList &lines, const QString &text) {
    for (int i = 0; i < lines.size(); ++i) {
        if (lines.at(i).contains(text)) {
            return i;
        }
    }
    return -1;
}

} // namespace

TEST(service_list_sorts_by_room_and_puts_open_persons_last) {
    const auto event = seatedEvent();
    const QList<ServiceListRow> rows = ServiceList::rows(*event);

    // 101 Albrecht (table 2) · 102 Baumann (table 1) · without table: Baumann (1 open), Claussen, Kabarett (no room)
    CHECK_EQ(rows.size(), 5);
    CHECK_EQ(rows.at(0), (ServiceListRow{2, {1, 2}, "101", "Albrecht, Anna", "Familie Albrecht", 2}));
    CHECK_EQ(rows.at(1), (ServiceListRow{1, {1, 3}, "102", "Baumann, Bernd", "Bernd Baumann", 2}));
    CHECK_EQ(rows.at(2), (ServiceListRow{0, {}, "102", "Baumann, Bernd", "Bernd Baumann", 1}));
    CHECK_EQ(rows.at(3), (ServiceListRow{0, {}, "103", "Claussen, Clara", "Clara Claussen", 2}));
    CHECK_EQ(rows.at(4).name, QStringLiteral("Kabarett"));   // no room: at the very end
    CHECK_EQ(rows.at(4).room, QStringLiteral("–"));

    // Every person appears exactly once
    int persons = 0;
    for (const ServiceListRow &row : rows) {
        persons += row.persons;
    }
    CHECK_EQ(persons, event->totalPersons());
}

TEST(service_list_goes_house_by_house) {
    // Added in a mixed order; the seats are given out against the order of the rooms.
    Event event(support::smallFloorPlan());
    for (const int room : {436, 100, 22, 305, 0, 99, 211, 1, 399, 200, 0, 400}) {
        event.addGuest(Guest(room, room > 0 ? "Gast" : (event.guests().size() < 6 ? "Zauberer" : "Band"), "", 1));
    }
    event.assignSeat({1, 1}, event.guestByRoom(436)->id());
    event.assignSeat({1, 2}, event.guestByRoom(211)->id());
    event.assignSeat({2, 1}, event.guestByRoom(22)->id());

    QStringList rooms;
    QList<int> houses;
    const QList<ServiceListRow> rows = ServiceList::rows(event);
    for (const ServiceListRow &row : rows) {
        rooms.append(row.room);
        houses.append(row.house());
    }
    CHECK_EQ(rooms, (QStringList{"022", "211", "436",      // with a table, then everyone without one
                                 "001", "099", "100", "200", "305", "399", "400",
                                 QStringLiteral("–"), QStringLiteral("–")}));
    CHECK_EQ(houses, (QList<int>{0, 2, 4, 0, 0, 1, 2, 3, 3, 4, -1, -1}));
    CHECK(rows.at(2).hasTable());
    CHECK(!rows.at(3).hasTable());
    CHECK_EQ(rows.at(10).name, QStringLiteral("Band"));    // without a room: by name
    CHECK_EQ(rows.at(11).name, QStringLiteral("Zauberer"));
}

TEST(service_list_splits_a_room_over_several_tables) {
    const auto event = support::smallEvent();
    event->assignSeat({2, 1}, 2);
    event->assignSeat({1, 2}, 2);
    event->assignSeat({1, 4}, 2);
    const QList<ServiceListRow> rows = ServiceList::rows(*event);
    CHECK_EQ(rows.size(), 3);
    CHECK_EQ(rows.at(0).table, 1);                         // room 102: one line per table
    CHECK_EQ(rows.at(0).seats, (QList<int>{2, 4}));
    CHECK_EQ(rows.at(1).table, 2);
    CHECK_EQ(rows.at(1).seats, (QList<int>{1}));
    CHECK(!rows.at(2).hasTable());                         // room 101 has no seat yet
}

TEST(service_list_totals) {
    const auto event = seatedEvent();
    const ServiceListTotals totals = ServiceList::totals(*event);
    CHECK_EQ(totals.guests, 4);
    CHECK_EQ(totals.persons, 8);
    CHECK_EQ(totals.placedPersons, 4);
    CHECK_EQ(totals.openPersons, 4);
    CHECK_EQ(totals.placeholders, 1);
    CHECK_EQ(totals.tables, 2);

    Event empty(support::smallFloorPlan());
    CHECK(ServiceList::rows(empty).isEmpty());
    CHECK_EQ(ServiceList::totals(empty).persons, 0);
}

TEST(service_list_pdf_looks_like_a_protel_list) {
    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("Silvester – Serviceliste.pdf"));
    const auto event = seatedEvent();
    QString error;
    CHECK(ServiceListPdf::write(*event, path, &error, QDateTime(QDate(2026, 12, 30), QTime(14, 5, 9))));
    CHECK(error.isEmpty());

    const QStringList lines = pdfLines(path);
    CHECK(!lines.isEmpty());

    // Header
    CHECK(indexOfLineContaining(lines, "Druckdatum: 30.12.2026 14:05") >= 0);
    CHECK(indexOfLineContaining(lines, "Testabend") >= 0);
    CHECK(indexOfLineContaining(lines, "Tischliste mit Namensschildern") >= 0);
    CHECK(indexOfLineContaining(lines, "Seite 1 / 1") >= 0);
    CHECK(indexOfLineContaining(lines, "TableIO") >= 0);
    CHECK(indexOfLineContaining(lines, "Veranstaltung: 31.12.2026") >= 0);
    const int columns = indexOfLineContaining(lines, "Tisch Plätze Zi.-Nr Name Namensschild Pers.");
    CHECK(columns >= 0);

    // Rows: sorted by room, the block without table at the end, then the total line
    const int room101 = indexOfLineContaining(lines, "2 1, 2 101 Albrecht, Anna Familie Albrecht 2");
    const int room102 = indexOfLineContaining(lines, "1 1, 3 102 Baumann, Bernd Bernd Baumann 2");
    const int heading = indexOfLineContaining(lines, "Ohne Tisch");
    const int open102 = indexOfLineContaining(lines, "– – 102 Baumann, Bernd Bernd Baumann 1");
    const int room103 = indexOfLineContaining(lines, "– – 103 Claussen, Clara Clara Claussen 2");
    const int total = indexOfLineContaining(lines, "Gesamt:");
    CHECK(columns < room101);
    CHECK(room101 < room102);
    CHECK(room102 < heading);
    CHECK(heading < open102);
    CHECK(open102 < room103);
    CHECK(room103 < total);
    CHECK(lines.at(total).contains("# 4"));
    CHECK(lines.at(total).contains("Personen: 8"));
    CHECK(lines.at(total).contains("platziert: 4"));
    CHECK(lines.at(total).contains("ohne Platz: 4"));
}

TEST(service_list_pdf_spreads_long_lists_over_pages) {
    // The invented sample list: 50 rooms on the default plan, nobody seated yet
    Event event(FloorPlanStorage::defaultFloorPlan());
    event.setName(QStringLiteral("Silvester 2026"));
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
    CHECK_EQ(ServiceListPdf::pageCount(event), 2);         // 1 heading + 50 rows > 44 lines

    QBuffer buffer;
    CHECK(buffer.open(QIODevice::WriteOnly));
    CHECK(ServiceListPdf::render(event, &buffer, QDateTime::currentDateTime()));
    CHECK(buffer.data().startsWith("%PDF"));

    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("lang.pdf"));
    CHECK(ServiceListPdf::write(event, path));
    const QStringList lines = pdfLines(path);
    CHECK(indexOfLineContaining(lines, "Seite 1 / 2") >= 0);
    CHECK(indexOfLineContaining(lines, "Seite 2 / 2") >= 0);
    CHECK_EQ(lines.filter("Tischliste mit Namensschildern").size(), 2); // header on every page
    CHECK(indexOfLineContaining(lines, "Gesamt:") > indexOfLineContaining(lines, "Seite 2 / 2"));
}

TEST(service_list_pdf_reports_unwritable_path) {
    QString error;
    CHECK(!ServiceListPdf::write(*seatedEvent(), QStringLiteral("Z:/does/not/exist/liste.pdf"), &error));
    CHECK(!error.isEmpty());
}
