#include "TestFramework.h"
#include "TestSupport.h"

#include "io/InhouseListParser.h"
#include "io/PdfTextExtractor.h"

#include <QFile>
#include <QTemporaryDir>

namespace {

/// One page as PdfTextExtractor delivers it - with header, data and total line.
QStringList samplePage() {
    return {
        QStringLiteral("Druckdatum: 28.08.2026 08:26"),
        QStringLiteral("Erika Beispiel Station 12345 Musterhotel, 12345 Beispielstadt Seite 1 / 1"),
        QStringLiteral("protel 28.08.2026 Im Haus aktuell Zi.-Nr."),
        QStringLiteral("28.08.2026 08:25:44"),
        QStringLiteral("1.11 KI"),
        QStringLiteral("Im Haus: 31.12.2026"),
        QStringLiteral("Zi.-Nr Name KAT Anreise Abreise Erw/Ki VIP Res.-Stat."),
        QStringLiteral("022 Albrecht, Anna DZK 29.12.2026 02.01.2027 2/0 Definitiv"),
        QStringLiteral("035 ! Brückner-Östlund, Eva-Maria DZM 29.12.2026 03.01.2027 2/1 Definitiv"),
        QStringLiteral("215 ? Claussen, Clara FZM 28.12.2026 02.01.2027 3/0 Stammgast Definitiv"),
        QStringLiteral("325 Dietrich, Dieter DZK 29.12.2026 02.01.2027 2/0 Nicht aktiv Definitiv"),
        QStringLiteral("412 Engelhardt, Frank EZM 28.12.2026 02.01.2027 1/0 Option"),
        QStringLiteral("8001 Kabarett Musterbühne KTO 01.01.2026 01.01.2027 1/0 CI"),
        QStringLiteral("Gesamt: # 5 Erw/Ki: 10 / 1 Ø"),
    };
}

} // namespace

TEST(parser_reads_rows_and_ignores_page_header) {
    const InhouseList list = InhouseListParser::parseLines(samplePage());
    CHECK_EQ(list.entries.size(), 6);
    CHECK(list.warnings.isEmpty());
    CHECK_EQ(list.inHouseDate, QDate(2026, 12, 31));

    const InhouseEntry &first = list.entries.at(0);
    CHECK_EQ(first.roomNumber, 22);
    CHECK_EQ(first.lastName, QStringLiteral("Albrecht"));
    CHECK_EQ(first.firstName, QStringLiteral("Anna"));
    CHECK_EQ(first.category, QStringLiteral("DZK"));
    CHECK_EQ(first.arrival, QDate(2026, 12, 29));
    CHECK_EQ(first.departure, QDate(2027, 1, 2));
    CHECK_EQ(first.personCount(), 2);
    CHECK_EQ(first.status, QStringLiteral("Definitiv"));
    CHECK(first.marker.isEmpty());
    CHECK(first.vip.isEmpty());
    CHECK(first.complete);
    CHECK(!first.isHouseAccount());
}

TEST(parser_handles_markers_children_and_double_names) {
    const InhouseList list = InhouseListParser::parseLines(samplePage());
    const InhouseEntry &second = list.entries.at(1);
    CHECK_EQ(second.roomNumber, 35);
    CHECK_EQ(second.marker, QStringLiteral("!"));
    CHECK_EQ(second.lastName, QStringLiteral("Brückner-Östlund"));
    CHECK_EQ(second.firstName, QStringLiteral("Eva-Maria"));
    CHECK_EQ(second.adults, 2);
    CHECK_EQ(second.children, 1);
    CHECK_EQ(second.personCount(), 3);
    CHECK_EQ(list.entries.at(2).marker, QStringLiteral("?"));
}

TEST(parser_separates_vip_from_status) {
    const InhouseList list = InhouseListParser::parseLines(samplePage());
    CHECK_EQ(list.entries.at(2).vip, QStringLiteral("Stammgast"));
    CHECK_EQ(list.entries.at(2).status, QStringLiteral("Definitiv"));
    CHECK_EQ(list.entries.at(3).vip, QStringLiteral("Nicht aktiv"));   // VIP marker with two words
    CHECK_EQ(list.entries.at(3).status, QStringLiteral("Definitiv"));
    CHECK(list.entries.at(4).vip.isEmpty());
    CHECK_EQ(list.entries.at(4).status, QStringLiteral("Option"));
}

TEST(parser_flags_house_accounts) {
    const InhouseList list = InhouseListParser::parseLines(samplePage());
    const InhouseEntry &account = list.entries.at(5);
    CHECK(account.isHouseAccount());
    CHECK_EQ(account.roomNumber, 8001);
    CHECK_EQ(account.lastName, QStringLiteral("Kabarett Musterbühne")); // no comma -> everything is the last name
    CHECK(account.firstName.isEmpty());
}

TEST(parser_checks_totals_against_summary_line) {
    QStringList lines = samplePage();
    lines.last() = QStringLiteral("Gesamt: # 7 Erw/Ki: 20 / 0");
    const InhouseList list = InhouseListParser::parseLines(lines);
    CHECK_EQ(list.warnings.size(), 2);                 // row count and person count do not match
    CHECK(list.warnings.at(0).contains("7"));
    CHECK(list.warnings.at(1).contains("20"));

    // A total line that includes the house accounts is fine as well
    lines.last() = QStringLiteral("Gesamt: # 6 Erw/Ki: 10 / 1");
    CHECK(InhouseListParser::parseLines(lines).warnings.isEmpty());
}

TEST(parser_keeps_unrecognised_rows_for_manual_correction) {
    const InhouseList list = InhouseListParser::parseLines({
        QStringLiteral("022 Albrecht, Anna DZK 29.12.2026 02.01.2027 2/0 Definitiv"),
        QStringLiteral("023 Baumann, Bernd DZK 29.12.2026"),   // truncated row
    });
    CHECK_EQ(list.entries.size(), 2);
    CHECK(!list.entries.at(1).complete);
    CHECK_EQ(list.entries.at(1).roomNumber, 23);
    CHECK(list.entries.at(1).lastName.contains("Baumann")); // raw text is kept for correcting
    CHECK_EQ(list.warnings.size(), 1);
    CHECK(list.warnings.first().contains("023"));
}

TEST(parser_warns_about_duplicate_rooms) {
    const InhouseList list = InhouseListParser::parseLines({
        QStringLiteral("022 Albrecht, Anna DZK 29.12.2026 02.01.2027 2/0 Definitiv"),
        QStringLiteral("022 Baumann, Bernd DZK 29.12.2026 02.01.2027 2/0 Definitiv"),
    });
    CHECK_EQ(list.entries.size(), 2);
    CHECK_EQ(list.warnings.size(), 1);
    CHECK(list.warnings.first().contains("mehrfach"));
}

TEST(parser_returns_nothing_for_unrelated_text) {
    const InhouseList list = InhouseListParser::parseLines({
        QStringLiteral("Rechnung Nr. 4711"), QStringLiteral("28.08.2026 08:25:44"), QStringLiteral("Summe 12,50 EUR"), QString()});
    CHECK(list.entries.isEmpty());
    CHECK(list.warnings.isEmpty());
    CHECK(!list.inHouseDate.isValid());
}

// --- Real PDF file (invented data from samples/) ----------------------------

TEST(pdf_extractor_builds_lines_from_word_positions) {
    QString error;
    const auto lines = PdfTextExtractor::extractLines(support::samplePdfPath(), &error);
    CHECK(lines.has_value());
    CHECK(error.isEmpty());
    if (!lines) {
        return;
    }
    // A table row arrives as one text line, columns from left to right
    CHECK(lines->contains(QStringLiteral("021 Albrecht, Anna DZK 28.12.2026 03.01.2027 2/0 Definitiv")));
    CHECK(lines->contains(QStringLiteral("Im Haus: 31.12.2026")));
}

TEST(pdf_import_reads_sample_list_completely) {
    QString error;
    const auto list = InhouseListParser::parseFile(support::samplePdfPath(), &error);
    CHECK(list.has_value());
    if (!list) {
        qCritical() << error;
        return;
    }
    CHECK(list->warnings.isEmpty());
    CHECK_EQ(list->inHouseDate, QDate(2026, 12, 31));
    CHECK_EQ(list->entries.size(), 52);          // 50 rooms + 2 house accounts, across two pages

    int guestRows = 0;
    int guestPersons = 0;
    for (const InhouseEntry &entry : list->entries) {
        CHECK(entry.complete);
        if (!entry.isHouseAccount()) {
            ++guestRows;
            guestPersons += entry.personCount();
        }
    }
    CHECK_EQ(guestRows, 50);
    CHECK_EQ(guestPersons, 101);

    // Spot checks of the special cases from tools/make_sample_pdf.cpp
    CHECK_EQ(list->entries.at(0).roomNumber, 21);
    CHECK_EQ(list->entries.at(3).marker, QStringLiteral("!"));
    CHECK_EQ(list->entries.at(5).marker, QStringLiteral("?"));
    CHECK_EQ(list->entries.at(5).personCount(), 3);
    CHECK_EQ(list->entries.at(9).personCount(), 1);
    CHECK_EQ(list->entries.at(14).children, 1);
    CHECK_EQ(list->entries.at(20).vip, QStringLiteral("Nicht aktiv"));
    CHECK_EQ(list->entries.at(24).lastName, QStringLiteral("Brückner-Östlund")); // umlauts survive
    CHECK_EQ(list->entries.at(26).status, QStringLiteral("Option"));
    CHECK_EQ(list->entries.at(44).roomNumber, 421);   // first row of the second page
    CHECK(list->entries.at(51).isHouseAccount());
}

// Optional: checks a real list of your own without putting it into the project.
//   TABLEIO_REAL_PDF=C:/path/to/list.pdf  tableio_tests pdf_import_optional
// Only figures are printed, no names.
TEST(pdf_import_optional_real_list) {
    const QString path = qEnvironmentVariable("TABLEIO_REAL_PDF");
    if (path.isEmpty()) {
        return;
    }
    QString error;
    const auto list = InhouseListParser::parseFile(path, &error);
    CHECK(list.has_value());
    if (!list) {
        qCritical().noquote() << error;
        return;
    }
    int guestRows = 0;
    int guestPersons = 0;
    int incomplete = 0;
    for (const InhouseEntry &entry : list->entries) {
        incomplete += entry.complete ? 0 : 1;
        if (!entry.isHouseAccount()) {
            ++guestRows;
            guestPersons += entry.personCount();
            CHECK(!entry.lastName.isEmpty());
            CHECK(entry.arrival.isValid() && entry.departure.isValid());
        }
    }
    qInfo().noquote() << QStringLiteral("    Echte Liste: %1 Zeilen, davon %2 Gästezimmer mit %3 Personen, "
                                        "%4 unvollständig, %5 Warnungen, Stichtag %6")
                             .arg(list->entries.size()).arg(guestRows).arg(guestPersons).arg(incomplete)
                             .arg(list->warnings.size()).arg(list->inHouseDate.toString(Qt::ISODate));
    for (const QString &warning : list->warnings) {
        qInfo().noquote() << "    Warnung:" << warning;
    }
    CHECK_EQ(incomplete, 0);
}

TEST(pdf_import_reports_unreadable_files) {
    QString error;
    CHECK(!InhouseListParser::parseFile(QStringLiteral("Z:/gibt/es/nicht.pdf"), &error).has_value());
    CHECK(!error.isEmpty());

    // A file that is not a PDF
    QTemporaryDir directory;
    const QString fakePath = directory.filePath(QStringLiteral("keine.pdf"));
    QFile fake(fakePath);
    CHECK(fake.open(QIODevice::WriteOnly));
    fake.write("Dies ist nur Text.");
    fake.close();

    error.clear();
    CHECK(!InhouseListParser::parseFile(fakePath, &error).has_value());
    CHECK(!error.isEmpty());
}
