// Creates samples/inhouse-sample.pdf: an INVENTED list laid out like the Protel
// list "Im Haus aktuell". All names and the hotel are made up. The file is the
// test input and lets you try the import without real guest data ending up in
// the repository.
//
// Usage:  make_sample_pdf samples/inhouse-sample.pdf
//
// Whoever changes the data here has to adapt tests/test_inhouse_parser.cpp.

#include <QGuiApplication>
#include <QPainter>
#include <QPdfWriter>
#include <QStringList>

#include <cstdio>

namespace {

struct Row {
    QString room, name, category, arrival, departure, persons, vip, status;
};

QList<Row> buildRows() {
    const QStringList lastNames = {"Albrecht", "Baumann", "Claussen", "Dietrich", "Engelhardt", "Fuchs", "Gerlach",
                                   "Hartwig", "Iversen", "Jansen", "Kessler", "Lindner", "Mertens", "Neumann",
                                   "Ostermann", "Petersen", "Quandt", "Reimers", "Sommer", "Thiele", "Ulrich", "Vogt",
                                   "Wegener", "Ziegler", QStringLiteral("Brückner-Östlund")};
    const QStringList firstNames = {"Anna", "Bernd", "Clara", "Dieter", "Eva-Maria", "Frank", "Greta",
                                    QStringLiteral("Jürgen"), "Karin", "Lothar"};
    const QStringList categories = {"DZK", "DZM", "DZO"};

    QList<int> rooms = {21, 22};
    for (int floor = 1; floor <= 4; ++floor) {
        for (int block : {10, 20}) {
            for (int number = 1; number <= 6; ++number) {
                rooms.append(floor * 100 + block + number);
            }
        }
    }

    QList<Row> rows;
    for (int i = 0; i < rooms.size(); ++i) {
        Row row;
        row.room = QStringLiteral("%1").arg(rooms.at(i), 3, 10, QLatin1Char('0'));
        if (i % 7 == 3) {
            row.room += QStringLiteral(" !");
        } else if (i % 11 == 5) {
            row.room += QStringLiteral(" ?");
        }
        row.name = lastNames.at(i % lastNames.size()) + QStringLiteral(", ") + firstNames.at((i * 3) % firstNames.size());
        row.category = categories.at(i % categories.size());
        row.arrival = i % 4 == 0 ? QStringLiteral("28.12.2026") : QStringLiteral("29.12.2026");
        row.departure = i % 5 == 0 ? QStringLiteral("03.01.2027") : QStringLiteral("02.01.2027");
        row.persons = QStringLiteral("2/0");
        row.status = QStringLiteral("Definitiv");

        // A few special cases the parser has to cope with
        if (i == 5) { row.persons = QStringLiteral("3/0"); row.category = QStringLiteral("FZM"); }
        if (i == 9) { row.persons = QStringLiteral("1/0"); row.category = QStringLiteral("EZM"); }
        if (i == 14) { row.persons = QStringLiteral("2/1"); }
        if (i == 12) { row.vip = QStringLiteral("Stammgast"); }
        if (i == 20) { row.vip = QStringLiteral("Nicht aktiv"); }
        if (i == 33) { row.vip = QStringLiteral("Clubgast"); }
        if (i == 26) { row.status = QStringLiteral("Option"); }
        rows.append(row);
    }

    // House accounts: not guests, but Protel lists them in the same list
    rows.append({"8000", "Restaurant Musterhotel", "KTO", "01.01.2026", "01.01.2027", "0/0", {}, "CI"});
    rows.append({"8001", "Rezeption Musterhotel", "KTO", "01.01.2026", "01.01.2027", "1/0", {}, "CI"});
    return rows;
}

// Column positions in points (A4 = 595 x 842)
constexpr int RoomX = 36, NameX = 78, CategoryX = 192, ArrivalX = 230, DepartureX = 282,
              PersonsX = 365, VipX = 442, StatusX = 492;
constexpr int RowsPerPage = 44;

void drawPageHeader(QPainter &painter, int page, int pageCount) {
    painter.setFont(QFont(QStringLiteral("Arial"), 8));
    painter.drawRect(36, 46, 524, 58);
    painter.drawText(42, 60, QStringLiteral("Druckdatum: 28.08.2026 08:26"));
    painter.drawText(42, 74, QStringLiteral("Erika Beispiel Station 12345"));
    painter.drawText(48, 96, QStringLiteral("protel"));
    painter.drawText(120, 96, QStringLiteral("28.08.2026"));
    painter.drawText(250, 68, QStringLiteral("Musterhotel Beispielstadt, 12345 Beispielstadt"));
    painter.drawText(270, 96, QStringLiteral("Im Haus aktuell Zi.-Nr."));
    painter.drawText(495, 68, QStringLiteral("Seite %1 / %2").arg(page).arg(pageCount));

    QFont bold(QStringLiteral("Arial"), 8);
    bold.setBold(true);
    painter.setFont(bold);
    painter.drawText(54, 128, QStringLiteral("Im Haus: 31.12.2026"));

    painter.setFont(QFont(QStringLiteral("Arial"), 8));
    const int y = 150;
    painter.drawText(RoomX, y, QStringLiteral("Zi.-Nr"));
    painter.drawText(NameX, y, QStringLiteral("Name"));
    painter.drawText(CategoryX, y, QStringLiteral("KAT"));
    painter.drawText(ArrivalX, y, QStringLiteral("Anreise"));
    painter.drawText(DepartureX, y, QStringLiteral("Abreise"));
    painter.drawText(PersonsX, y, QStringLiteral("Erw/Ki"));
    painter.drawText(VipX, y, QStringLiteral("VIP"));
    painter.drawText(StatusX, y, QStringLiteral("Res.-Stat."));
    painter.drawLine(36, 156, 560, 156);
}

} // namespace

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "Aufruf: make_sample_pdf <ausgabe.pdf>\n");
        return 1;
    }

    const QList<Row> rows = buildRows();
    const int pageCount = static_cast<int>((rows.size() + RowsPerPage - 1) / RowsPerPage);

    QPdfWriter writer(QString::fromLocal8Bit(argv[1]));
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));
    writer.setResolution(72); // 1 unit = 1 point
    writer.setTitle(QStringLiteral("Beispielliste (erfundene Daten)"));

    QPainter painter(&writer);
    int y = 0;
    for (int i = 0; i < rows.size(); ++i) {
        if (i % RowsPerPage == 0) {
            if (i > 0) {
                writer.newPage();
            }
            drawPageHeader(painter, i / RowsPerPage + 1, pageCount);
            y = 172;
        }
        const Row &row = rows.at(i);
        painter.drawText(RoomX, y, row.room);
        painter.drawText(NameX, y, row.name);
        painter.drawText(CategoryX, y, row.category);
        painter.drawText(ArrivalX, y, row.arrival);
        painter.drawText(DepartureX, y, row.departure);
        painter.drawText(PersonsX, y, row.persons);
        painter.drawText(VipX, y, row.vip);
        painter.drawText(StatusX, y, row.status);
        y += 14;
    }

    // Total line as in Protel: rows without house accounts, persons including them
    painter.drawLine(36, y - 8, 560, y - 8);
    painter.drawText(RoomX, y + 4, QStringLiteral("Gesamt:"));
    painter.drawText(180, y + 4, QStringLiteral("#"));
    painter.drawText(196, y + 4, QStringLiteral("50"));
    painter.drawText(290, y + 4, QStringLiteral("Erw/Ki:"));
    painter.drawText(340, y + 4, QStringLiteral("101 / 1"));
    painter.end();
    return 0;
}
