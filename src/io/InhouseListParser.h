#pragma once

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

/// One row of the Protel list "Im Haus" (in-house guests).
struct InhouseEntry {
    int roomNumber = 0;
    QString marker;    ///< marker after the room number ("!" or "?"), otherwise empty
    QString lastName;
    QString firstName;
    QString category;  ///< room category, e.g. "DZM"
    QDate arrival;
    QDate departure;
    int adults = 0;
    int children = 0;
    QString vip;       ///< VIP marker, e.g. "Stammgast"; usually empty
    QString status;    ///< reservation status, e.g. "Definitiv"

    /// false if the row was only partly recognised - the raw text is then in lastName.
    bool complete = true;

    [[nodiscard]] int personCount() const { return adults + children; }

    /// House accounts (category "KTO", e.g. "Restaurant") are not guests.
    [[nodiscard]] bool isHouseAccount() const { return category == QLatin1String("KTO"); }
};

/// Result of reading a list.
struct InhouseList {
    QDate inHouseDate;            ///< reference date from "Im Haus: …"; invalid if not found
    QList<InhouseEntry> entries;
    QStringList warnings;         ///< anomalies the user should check
};

/**
 * Reads the Protel list "Im Haus aktuell" (guests currently in house).
 *
 * Columns: Zi.-Nr | Name | KAT | Anreise | Abreise | Erw/Ki | VIP | Res.-Stat.
 *
 * The parser works on text lines (see PdfTextExtractor) and recognises data
 * rows by their structure: room number first, then two dates and "adults/children".
 * Page headers and footers therefore drop out by themselves. The total line at
 * the end ("Gesamt: # 50 Erw/Ki: 101 / 1") serves as a cross-check.
 */
class InhouseListParser {
public:
    static InhouseList parseLines(const QStringList &lines);

    /// Reads a PDF file; std::nullopt if it cannot be read.
    static std::optional<InhouseList> parseFile(const QString &pdfPath, QString *error = nullptr);
};
