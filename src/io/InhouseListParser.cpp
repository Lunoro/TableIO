#include "InhouseListParser.h"

#include "PdfTextExtractor.h"

#include <QRegularExpression>
#include <QSet>

namespace {

QDate parseDate(const QString &text) {
    return QDate::fromString(text, QStringLiteral("dd.MM.yyyy"));
}

/// Splits "last name, first name"; without a comma (e.g. house accounts) everything stays in the last name.
void splitName(const QString &name, InhouseEntry &entry) {
    const qsizetype comma = name.indexOf(QLatin1Char(','));
    if (comma < 0) {
        entry.lastName = name.trimmed();
        return;
    }
    entry.lastName = name.left(comma).trimmed();
    entry.firstName = name.mid(comma + 1).trimmed();
}

} // namespace

InhouseList InhouseListParser::parseLines(const QStringList &lines) {
    // Room [marker] Name Category Arrival Departure Adults/Children [VIP] [Status]
    static const QRegularExpression rowPattern(QStringLiteral(
        R"(^(\d{1,5})\s*([!?*])?\s+(.+?)\s+(\S+)\s+(\d{2}\.\d{2}\.\d{4})\s+(\d{2}\.\d{2}\.\d{4})\s+(\d+)\s*/\s*(\d+)(?:\s+(.*))?$)"));
    // Looks like a data row (starts with a room number) but does not match completely.
    static const QRegularExpression partialRowPattern(QStringLiteral(R"(^(\d{3,4})\s*([!?*])?\s+(\S.*)$)"));
    static const QRegularExpression inHousePattern(QStringLiteral(R"(^Im Haus:\s*(\d{2}\.\d{2}\.\d{4}))"));
    static const QRegularExpression totalPattern(
        QStringLiteral(R"(Gesamt:\s*#\s*(\d+)\s+Erw/Ki:\s*(\d+)\s*/\s*(\d+))"));
    static const QRegularExpression whitespace(QStringLiteral(R"(\s+)"));

    InhouseList list;
    int declaredRows = -1;
    int declaredPersons = -1;

    for (const QString &rawLine : lines) {
        const QString line = rawLine.simplified();

        if (const auto row = rowPattern.match(line); row.hasMatch()) {
            InhouseEntry entry;
            entry.roomNumber = row.captured(1).toInt();
            entry.marker = row.captured(2);
            splitName(row.captured(3), entry);
            entry.category = row.captured(4);
            entry.arrival = parseDate(row.captured(5));
            entry.departure = parseDate(row.captured(6));
            entry.adults = row.captured(7).toInt();
            entry.children = row.captured(8).toInt();

            // After "Erw/Ki" come the VIP marker (optional, may be several words) and the status.
            QStringList rest = row.captured(9).split(whitespace, Qt::SkipEmptyParts);
            if (!rest.isEmpty()) {
                entry.status = rest.takeLast();
                entry.vip = rest.join(QLatin1Char(' '));
            }
            list.entries.append(entry);
        } else if (const auto inHouse = inHousePattern.match(line); inHouse.hasMatch()) {
            if (!list.inHouseDate.isValid()) {
                list.inHouseDate = parseDate(inHouse.captured(1));
            }
        } else if (const auto total = totalPattern.match(line); total.hasMatch()) {
            declaredRows = total.captured(1).toInt();
            declaredPersons = total.captured(2).toInt() + total.captured(3).toInt();
        } else if (const auto partial = partialRowPattern.match(line); partial.hasMatch()) {
            InhouseEntry entry;
            entry.roomNumber = partial.captured(1).toInt();
            entry.marker = partial.captured(2);
            entry.lastName = partial.captured(3);
            entry.complete = false;
            list.entries.append(entry);
            list.warnings.append(QStringLiteral("Zimmer %1: Die Zeile wurde nicht vollständig erkannt – bitte prüfen.")
                                     .arg(partial.captured(1)));
        }
    }

    // --- Plausibility checks ---
    QSet<int> seenRooms;
    int guestRows = 0;
    int guestPersons = 0;
    int allPersons = 0;
    for (const InhouseEntry &entry : std::as_const(list.entries)) {
        if (seenRooms.contains(entry.roomNumber)) {
            list.warnings.append(QStringLiteral("Zimmer %1 kommt mehrfach vor.").arg(entry.roomNumber));
        }
        seenRooms.insert(entry.roomNumber);
        allPersons += entry.personCount();
        if (!entry.isHouseAccount()) {
            ++guestRows;
            guestPersons += entry.personCount();
        }
    }

    // Depending on its settings Protel counts house accounts in the total line
    // or not. So we only warn when neither reading matches.
    if (declaredRows >= 0 && declaredRows != guestRows && declaredRows != list.entries.size()) {
        list.warnings.append(QStringLiteral("Die Liste nennt %1 Einträge, erkannt wurden %2.")
                                 .arg(declaredRows).arg(guestRows));
    }
    if (declaredPersons >= 0 && declaredPersons != guestPersons && declaredPersons != allPersons) {
        list.warnings.append(QStringLiteral("Die Liste nennt %1 Personen, erkannt wurden %2.")
                                 .arg(declaredPersons).arg(guestPersons));
    }
    return list;
}

std::optional<InhouseList> InhouseListParser::parseFile(const QString &pdfPath, QString *error) {
    const std::optional<QStringList> lines = PdfTextExtractor::extractLines(pdfPath, error);
    if (!lines) {
        return std::nullopt;
    }
    InhouseList list = parseLines(*lines);
    if (list.entries.isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("In der Datei wurden keine Gästezeilen gefunden. "
                                    "Ist es die Protel-Liste „Im Haus“?");
        }
        return std::nullopt;
    }
    return list;
}
