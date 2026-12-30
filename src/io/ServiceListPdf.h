#pragma once

#include <QDateTime>
#include <QString>

class Event;
class QIODevice;

/**
 * Prints the service list (see ServiceList) as an A4 PDF.
 *
 * The layout follows the Protel lists the staff already know: a framed header
 * with print date, event, report title and page number, a bold reference date,
 * a column header with a rule, dashed lines between houses and a total line
 * at the end.
 */
class ServiceListPdf {
public:
    static QString fileFilter() { return QStringLiteral("PDF-Dokument (*.pdf)"); }

    /// Writes the PDF atomically; @p printedAt appears in the header.
    static bool write(const Event &event, const QString &filePath, QString *error = nullptr,
                      const QDateTime &printedAt = QDateTime::currentDateTime());

    /// Renders into any device, e.g. a QBuffer in the tests.
    static bool render(const Event &event, QIODevice *device, const QDateTime &printedAt);

    /// Number of pages the list needs (header, rows and total line).
    static int pageCount(const Event &event);
};
