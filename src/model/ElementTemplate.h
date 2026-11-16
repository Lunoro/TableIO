#pragma once

#include "FloorPlan.h"

#include <QList>
#include <QString>

/**
 * A building block of the floor plan editor: a kind of table or a background
 * area that can be dragged from the palette into the plan.
 *
 * The templates are fixed; what the user builds from them (tables with their
 * numbers, rooms, labels …) ends up in the event's FloorPlan and is saved with it.
 */
struct ElementTemplate {
    enum class Kind { Table, Area };

    /// MIME type used when a template is dragged; the payload is the template index.
    static constexpr const char *MimeType = "application/x-tableio-element";

    Kind kind = Kind::Table;
    QString name;

    // Tables
    TableShape shape = TableShape::Rectangle;
    int seatCount = 0;
    bool wide = false; ///< rectangular table lying horizontally

    // Areas
    Area::Kind areaKind = Area::Kind::Room;
    QSizeF areaSize;
    QString areaText;

    /// All templates offered in the palette, tables first.
    static const QList<ElementTemplate> &all();

    /// The table this template creates, centred on @p centre.
    [[nodiscard]] Table createTable(int number, QPointF centre) const;
    /// The area this template creates, centred on @p centre.
    [[nodiscard]] Area createArea(QPointF centre) const;
};
