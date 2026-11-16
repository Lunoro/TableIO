#include "ElementTemplate.h"

namespace {

ElementTemplate table(const QString &name, TableShape shape, int seats, bool wide = false) {
    ElementTemplate t;
    t.kind = ElementTemplate::Kind::Table;
    t.name = name;
    t.shape = shape;
    t.seatCount = seats;
    t.wide = wide;
    return t;
}

ElementTemplate area(const QString &name, Area::Kind kind, QSizeF size, const QString &text = {}) {
    ElementTemplate t;
    t.kind = ElementTemplate::Kind::Area;
    t.name = name;
    t.areaKind = kind;
    t.areaSize = size;
    t.areaText = text;
    return t;
}

QRectF centredRect(QPointF centre, QSizeF size) {
    return {centre.x() - size.width() / 2, centre.y() - size.height() / 2, size.width(), size.height()};
}

} // namespace

const QList<ElementTemplate> &ElementTemplate::all() {
    static const QList<ElementTemplate> templates = {
        table(QStringLiteral("Rund, 6 Plätze"), TableShape::Round, 6),
        table(QStringLiteral("Rund, 8 Plätze"), TableShape::Round, 8),
        table(QStringLiteral("Rund, 10 Plätze"), TableShape::Round, 10),
        table(QStringLiteral("Eckig, 2 Plätze"), TableShape::Rectangle, 2),
        table(QStringLiteral("Eckig, 4 Plätze"), TableShape::Rectangle, 4),
        table(QStringLiteral("Eckig, 6 Plätze"), TableShape::Rectangle, 6),
        table(QStringLiteral("Eckig, 8 Plätze"), TableShape::Rectangle, 8),
        table(QStringLiteral("Tafel quer, 10 Plätze"), TableShape::Rectangle, 10, true),
        table(QStringLiteral("Tafel quer, 16 Plätze"), TableShape::Rectangle, 16, true),
        area(QStringLiteral("Raum"), Area::Kind::Room, {300, 200}),
        area(QStringLiteral("Raumname"), Area::Kind::Title, {180, 26}, QStringLiteral("Raumname")),
        area(QStringLiteral("Tanzfläche"), Area::Kind::DanceFloor, {180, 140}, QStringLiteral("Tanzfläche")),
        area(QStringLiteral("Terrasse"), Area::Kind::Terrace, {200, 120}, QStringLiteral("Terrasse")),
        area(QStringLiteral("Buffet"), Area::Kind::Fixture, {140, 24}, QStringLiteral("Buffet")),
        area(QStringLiteral("Tresen"), Area::Kind::Bar, {100, 14}),
        area(QStringLiteral("Trennwand"), Area::Kind::Divider, {120, 6}),
        area(QStringLiteral("Servicebereich"), Area::Kind::Service, {120, 100}, QStringLiteral("Service")),
        area(QStringLiteral("Beschriftung"), Area::Kind::Text, {120, 24}, QStringLiteral("Text")),
    };
    return templates;
}

Table ElementTemplate::createTable(int number, QPointF centre) const {
    QSizeF size = Table::suggestedSize(shape, seatCount);
    if (wide) {
        size.transpose();
    }
    return Table::withSeats(number, shape, centredRect(centre, size), seatCount);
}

Area ElementTemplate::createArea(QPointF centre) const {
    return Area{areaKind, centredRect(centre, areaSize), areaText};
}
