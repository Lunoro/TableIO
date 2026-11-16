#include "ServiceListPdf.h"

#include "ServiceList.h"
#include "model/Event.h"

#include <QCoreApplication>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>

namespace {

// All coordinates in points (the writer runs at 72 dpi, A4 = 595 x 842).
constexpr qreal Left = 36;
constexpr qreal Right = 560;
constexpr qreal HeaderTop = 46;
constexpr qreal HeaderHeight = 58;
constexpr qreal HeaderMiddle = HeaderTop + HeaderHeight / 2;
constexpr qreal ColumnSplit1 = 226;   // left | middle part of the header box
constexpr qreal ColumnSplit2 = 440;   // middle | right part
constexpr qreal ColumnHeaderY = 150;
constexpr qreal FirstRowY = 172;
constexpr qreal RowHeight = 14;
constexpr int LinesPerPage = 44;

// Columns of the list
constexpr qreal TableX = Left;
constexpr qreal SeatsX = 72;
constexpr qreal RoomX = 150;
constexpr qreal NameX = 195;
constexpr qreal NameWidth = 140;
constexpr qreal CardX = 340;
constexpr qreal CardWidth = 180;
constexpr qreal PersonsX = 528;

/// One printed line: a guest row or the heading of the "without table" block.
struct Line {
    enum class Kind { Row, Heading };
    Kind kind;
    ServiceListRow row;
};

QList<Line> buildLines(const Event &event) {
    QList<Line> lines;
    bool headingDone = false;
    for (const ServiceListRow &row : ServiceList::rows(event)) {
        if (!row.hasTable() && !headingDone) {
            lines.append(Line{Line::Kind::Heading, {}});
            headingDone = true;
        }
        lines.append(Line{Line::Kind::Row, row});
    }
    return lines;
}

/// Splits the lines into pages; the last page keeps two lines free for the total line.
QList<QList<Line>> paginate(const QList<Line> &lines) {
    QList<QList<Line>> pages(1);
    for (const Line &line : lines) {
        if (pages.last().size() == LinesPerPage) {
            pages.append(QList<Line>());
        }
        pages.last().append(line);
    }
    if (pages.last().size() > LinesPerPage - 2) {
        pages.append(QList<Line>());
    }
    return pages;
}

QFont font(qreal size, bool bold = false) {
    QFont f(QStringLiteral("Arial"));
    f.setPointSizeF(size);
    f.setBold(bold);
    return f;
}

QString version() {
    const QString v = QCoreApplication::applicationVersion();
    return v.isEmpty() ? QStringLiteral("TableIO") : QStringLiteral("TableIO %1").arg(v);
}

void drawHeader(QPainter &painter, const Event &event, const QDateTime &printedAt, int page, int pageCount) {
    const QRectF box(Left, HeaderTop, Right - Left, HeaderHeight);
    // Shadow at the bottom right, as on the Protel lists
    painter.fillRect(box.translated(3, 3), Qt::black);
    painter.fillRect(box, Qt::white);
    painter.setPen(QPen(Qt::black, 0.8));
    painter.drawRect(box);
    painter.drawLine(QPointF(ColumnSplit1, HeaderTop), QPointF(ColumnSplit1, HeaderTop + HeaderHeight));
    painter.drawLine(QPointF(ColumnSplit2, HeaderTop), QPointF(ColumnSplit2, HeaderTop + HeaderHeight));
    painter.drawLine(QPointF(Left, HeaderMiddle), QPointF(Right, HeaderMiddle));

    const auto cell = [](qreal x1, qreal x2, bool top) {
        return QRectF(x1 + 6, top ? HeaderTop : HeaderMiddle, x2 - x1 - 12, HeaderHeight / 2);
    };

    painter.setFont(font(8));
    // Left: print date and creator / product and date
    painter.drawText(cell(Left, ColumnSplit1, true), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("Druckdatum: %1\nErstellt mit TableIO")
                         .arg(printedAt.toString(QStringLiteral("dd.MM.yyyy  HH:mm"))));
    painter.drawText(cell(Left, ColumnSplit1, false), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("TableIO"));
    painter.drawText(cell(Left, ColumnSplit1, false), Qt::AlignHCenter | Qt::AlignVCenter,
                     printedAt.toString(QStringLiteral("dd.MM.yyyy")));

    // Middle: event and report title
    painter.drawText(cell(ColumnSplit1, ColumnSplit2, true), Qt::AlignCenter,
                     event.name().isEmpty() ? QStringLiteral("Veranstaltung") : event.name());
    painter.drawText(cell(ColumnSplit1, ColumnSplit2, false), Qt::AlignCenter,
                     QStringLiteral("Tischliste mit Namensschildern"));

    // Right: page / program version and time stamp
    painter.drawText(cell(ColumnSplit2, Right, true), Qt::AlignCenter, QStringLiteral("Seite %1 / %2").arg(page).arg(pageCount));
    painter.setFont(font(6.5));
    painter.drawText(cell(ColumnSplit2, Right, false), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("%1\n%2").arg(version(), printedAt.toString(QStringLiteral("dd.MM.yyyy  HH:mm:ss"))));

    // Reference date in bold, like "Im Haus: 31.12.2026"
    painter.setFont(font(8, true));
    const QString reference = event.date().isValid()
                                  ? QStringLiteral("Veranstaltung: %1").arg(event.date().toString(QStringLiteral("dd.MM.yyyy")))
                                  : QStringLiteral("Veranstaltung");
    painter.drawText(QPointF(Left + 18, 128), reference);

    // Column header with a strong rule underneath
    painter.setFont(font(8));
    const qreal y = ColumnHeaderY;
    painter.drawText(QPointF(TableX, y), QStringLiteral("Tisch"));
    painter.drawText(QPointF(SeatsX, y), QStringLiteral("Plätze"));
    painter.drawText(QPointF(RoomX, y), QStringLiteral("Zi.-Nr"));
    painter.drawText(QPointF(NameX, y), QStringLiteral("Name"));
    painter.drawText(QPointF(CardX, y), QStringLiteral("Namensschild"));
    painter.drawText(QPointF(PersonsX, y), QStringLiteral("Pers."));
    painter.setPen(QPen(Qt::black, 1.4));
    painter.drawLine(QPointF(Left, y + 6), QPointF(Right, y + 6));
}

void drawRow(QPainter &painter, const ServiceListRow &row, qreal y) {
    painter.setPen(Qt::black);
    painter.setFont(font(8));
    const QFontMetricsF metrics(painter.font());

    QStringList seats;
    for (const int seat : row.seats) {
        seats.append(QString::number(seat));
    }
    painter.drawText(QPointF(TableX, y), row.hasTable() ? QString::number(row.table) : QStringLiteral("–"));
    painter.drawText(QPointF(SeatsX, y), seats.isEmpty() ? QStringLiteral("–") : seats.join(QStringLiteral(", ")));
    painter.drawText(QPointF(RoomX, y), row.room);
    painter.drawText(QPointF(NameX, y), metrics.elidedText(row.name, Qt::ElideRight, NameWidth));
    painter.setFont(font(8, true)); // the card text is what the service looks for
    painter.drawText(QPointF(CardX, y), QFontMetricsF(painter.font()).elidedText(row.nameCard, Qt::ElideRight, CardWidth));
    painter.setFont(font(8));
    painter.drawText(QPointF(PersonsX + 8, y), QString::number(row.persons));
}

void drawDashedRule(QPainter &painter, qreal y) {
    painter.setPen(QPen(Qt::black, 0.6, Qt::DotLine));
    painter.drawLine(QPointF(Left, y), QPointF(Right, y));
}

void drawTotals(QPainter &painter, const ServiceListTotals &totals, qreal y) {
    painter.setPen(QPen(Qt::black, 1.4));
    painter.drawLine(QPointF(Left, y - 10), QPointF(Right, y - 10));
    painter.setFont(font(8));
    painter.drawText(QPointF(Left, y), QStringLiteral("Gesamt:"));
    painter.drawText(QPointF(150, y), QStringLiteral("#  %1").arg(totals.guests));
    painter.drawText(QPointF(210, y), QStringLiteral("Personen: %1").arg(totals.persons));
    painter.drawText(QPointF(300, y), QStringLiteral("platziert: %1").arg(totals.placedPersons));
    painter.drawText(QPointF(380, y), QStringLiteral("ohne Platz: %1").arg(totals.openPersons));
    painter.drawText(QPointF(470, y), QStringLiteral("Tische: %1").arg(totals.tables));
}

} // namespace

int ServiceListPdf::pageCount(const Event &event) {
    return static_cast<int>(paginate(buildLines(event)).size());
}

bool ServiceListPdf::render(const Event &event, QIODevice *device, const QDateTime &printedAt) {
    const QList<QList<Line>> pages = paginate(buildLines(event));

    QPdfWriter writer(device);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));
    writer.setResolution(72); // 1 unit = 1 point
    writer.setTitle(QStringLiteral("%1 – Tischliste").arg(event.name()));
    writer.setCreator(version());

    QPainter painter;
    if (!painter.begin(&writer)) {
        return false;
    }
    painter.setRenderHint(QPainter::Antialiasing);

    int previousTable = -1;
    for (qsizetype pageIndex = 0; pageIndex < pages.size(); ++pageIndex) {
        if (pageIndex > 0) {
            writer.newPage();
        }
        drawHeader(painter, event, printedAt, static_cast<int>(pageIndex) + 1, static_cast<int>(pages.size()));

        qreal y = FirstRowY;
        for (qsizetype lineIndex = 0; lineIndex < pages.at(pageIndex).size(); ++lineIndex) {
            const Line &line = pages.at(pageIndex).at(lineIndex);
            if (line.kind == Line::Kind::Heading) {
                if (lineIndex > 0) {
                    drawDashedRule(painter, y - 10);
                }
                painter.setPen(Qt::black);
                painter.setFont(font(8, true));
                painter.drawText(QPointF(Left, y), QStringLiteral("Ohne Tisch"));
                previousTable = 0;
            } else {
                // Dashed line between two tables (not at the top of a page)
                if (lineIndex > 0 && line.row.hasTable() && line.row.table != previousTable) {
                    drawDashedRule(painter, y - 10);
                }
                drawRow(painter, line.row, y);
                previousTable = line.row.table;
            }
            y += RowHeight;
        }
        if (pageIndex == pages.size() - 1) {
            drawTotals(painter, ServiceList::totals(event), y + 6);
        }
    }
    return painter.end();
}

bool ServiceListPdf::write(const Event &event, const QString &filePath, QString *error, const QDateTime &printedAt) {
    const auto fail = [error](const QString &message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return fail(QStringLiteral("Die Datei konnte nicht geschrieben werden: %1").arg(file.errorString()));
    }
    if (!render(event, &file, printedAt)) {
        file.cancelWriting();
        return fail(QStringLiteral("Die PDF-Datei konnte nicht erzeugt werden."));
    }
    if (!file.commit()) {
        return fail(QStringLiteral("Die Datei konnte nicht geschrieben werden: %1").arg(file.errorString()));
    }
    return true;
}
