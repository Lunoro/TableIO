#include "BadgeIcon.h"

#include <QColor>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>

#include <cmath>
#include <numbers>

namespace {

// The symbols are designed on a 16 x 16 grid plus a margin for the white border.
constexpr qreal Margin = 1;
constexpr qreal GridSize = 16 + 2 * Margin;

/// One piece of a symbol: an area, a line, or an area with rounded corners (both).
struct Part {
    QPainterPath path;
    qreal lineWidth = 0;
    bool filled = true;
};

struct Drawing {
    QList<Part> parts;   ///< in the colour of the symbol
    QList<Part> details; ///< dark and on top, e.g. the exclamation mark
};

Part area(const QPainterPath &path) {
    return {path, 0, true};
}

Part line(const QPainterPath &path, qreal width) {
    return {path, width, false};
}

Part polyline(const QPolygonF &points, qreal width) {
    QPainterPath path;
    path.addPolygon(points);
    return line(path, width);
}

Part polygon(const QPolygonF &points, qreal cornerWidth = 0) {
    QPainterPath path;
    path.addPolygon(points);
    path.closeSubpath();
    return {path, cornerWidth, true};
}

Part ellipse(qreal x, qreal y, qreal radiusX, qreal radiusY) {
    QPainterPath path;
    path.addEllipse(QPointF(x, y), radiusX, radiusY);
    return area(path);
}

Part circle(qreal x, qreal y, qreal radius) {
    return ellipse(x, y, radius, radius);
}

Drawing star() {
    // Ten corners around the centre, alternately outside and inside
    QPolygonF corners;
    for (int i = 0; i < 10; ++i) {
        const qreal angle = i * std::numbers::pi / 5;
        const qreal radius = i % 2 == 0 ? 7.2 : 3.4;
        corners.append(QPointF(8 + radius * std::sin(angle), 8.5 - radius * std::cos(angle)));
    }
    return {{polygon(corners)}, {}};
}

Drawing heart() {
    QPainterPath path(QPointF(8, 14));
    path.cubicTo(3.2, 10.4, 1.4, 8.2, 1.4, 5.7);
    path.cubicTo(1.4, 3.5, 2.9, 2.1, 4.8, 2.1);
    path.cubicTo(6.1, 2.1, 7.3, 2.9, 8, 4.2);
    path.cubicTo(8.7, 2.9, 9.9, 2.1, 11.2, 2.1);
    path.cubicTo(13.1, 2.1, 14.6, 3.5, 14.6, 5.7);
    path.cubicTo(14.6, 8.2, 12.8, 10.4, 8, 14);
    return {{area(path)}, {}};
}

Drawing flag() {
    return {{polyline({{3.4, 2.2}, {3.4, 14}}, 1.6),
             polygon({{3.4, 2.2}, {13.8, 2.2}, {11.3, 5.6}, {13.8, 9}, {3.4, 9}})}, {}};
}

Drawing attention() {
    return {{polygon({{8, 2.8}, {13.6, 12.8}, {2.4, 12.8}}, 2)},
            {polyline({{8, 6.2}, {8, 9}}, 1.7), circle(8, 11.7, 1)}};
}

Drawing leaf() {
    QPainterPath blade(QPointF(3.8, 12.2));
    blade.cubicTo(1.2, 5.6, 6.6, 1.6, 14.2, 1.9);
    blade.cubicTo(14.7, 9.2, 10.6, 14.6, 3.8, 12.2);
    QPainterPath vein(QPointF(4.8, 11.2));
    vein.quadTo(7, 7.6, 10.8, 5.2);
    return {{area(blade), polyline({{2.2, 14}, {4.4, 11.6}}, 1.4)}, {line(vein, 1.1)}};
}

Drawing cake() {
    QPainterPath base;
    base.addRoundedRect(QRectF(1.8, 7.8, 12.4, 6.2), 1.4, 1.4);
    QPainterPath icing(QPointF(2.2, 10));
    for (int i = 0; i < 3; ++i) {
        const qreal x = 2.2 + i * 3.87;
        icing.cubicTo(x + 0.6, 12.4, x + 3.2, 12.4, x + 3.87, 10);
    }
    return {{area(base), polyline({{8, 5.2}, {8, 8.2}}, 1.5), ellipse(8, 2.9, 1.1, 1.6)}, {line(icing, 1)}};
}

Drawing pram() {
    QPainterPath body(QPointF(7.4, 2)); // hood at the upper left, basket below
    body.cubicTo(4, 2, 1.8, 4.2, 1.8, 7);
    body.cubicTo(1.8, 9.8, 4.2, 11.4, 7, 11.4);
    body.cubicTo(9.8, 11.4, 12.2, 9.8, 12.2, 7);
    body.lineTo(7.4, 7);
    body.closeSubpath();
    return {{area(body), polyline({{11.8, 7.2}, {14.2, 4.6}}, 1.4), circle(4.2, 13, 1.5), circle(9.8, 13, 1.5)},
            {polyline({{2.2, 7}, {7.4, 7}}, 1)}};
}

Drawing wheelchair() {
    const QRectF ring(2.2, 6.4, 7.8, 7.8); // open ring, the person sits in the gap
    QPainterPath wheel;
    wheel.arcMoveTo(ring, 130);
    wheel.arcTo(ring, 130, 220);
    return {{circle(6.2, 2.9, 1.6),
             polyline({{6.4, 5.4}, {6.8, 9.4}, {10.8, 9.4}, {12.4, 13}, {13.8, 12.4}}, 1.6),
             polyline({{6.6, 7}, {9.8, 7}}, 1.3), line(wheel, 1.3)}, {}};
}

Drawing paw() {
    QPainterPath pad(QPointF(8, 7.6));
    pad.cubicTo(10.2, 7.6, 12.4, 10.2, 12.2, 12.2);
    pad.cubicTo(12, 14.4, 9.8, 13.5, 8, 13.5);
    pad.cubicTo(6.2, 13.5, 4, 14.4, 3.8, 12.2);
    pad.cubicTo(3.6, 10.2, 5.8, 7.6, 8, 7.6);
    return {{area(pad), ellipse(2.9, 7.4, 1.2, 1.6), ellipse(6, 4, 1.3, 1.9), ellipse(10, 4, 1.3, 1.9),
             ellipse(13.1, 7.4, 1.2, 1.6)}, {}};
}

Drawing drawingOf(BadgeSymbol symbol) {
    switch (symbol) {
    case BadgeSymbol::Star:
        return star();
    case BadgeSymbol::Heart:
        return heart();
    case BadgeSymbol::Flag:
        return flag();
    case BadgeSymbol::Dot:
        return {{circle(8, 8, 5.4)}, {}};
    case BadgeSymbol::Attention:
        return attention();
    case BadgeSymbol::Leaf:
        return leaf();
    case BadgeSymbol::Cake:
        return cake();
    case BadgeSymbol::Pram:
        return pram();
    case BadgeSymbol::Wheelchair:
        return wheelchair();
    case BadgeSymbol::Paw:
        return paw();
    }
    return {};
}

QColor colourOf(BadgeColour colour) {
    switch (colour) {
    case BadgeColour::Red:
        return {0xff, 0x3b, 0x30};
    case BadgeColour::Orange:
        return {0xff, 0x95, 0x00};
    case BadgeColour::Yellow:
        return {0xff, 0xcc, 0x00};
    case BadgeColour::Green:
        return {0x28, 0xcd, 0x41};
    case BadgeColour::Blue:
        return {0x00, 0x7a, 0xff};
    case BadgeColour::Purple:
        return {0xaf, 0x52, 0xde};
    case BadgeColour::Grey:
        return {0x8e, 0x8e, 0x93};
    }
    return Qt::black;
}

/// Draws all parts in one colour; every part is @p border wider on each side.
void paintParts(QPainter &painter, const QList<Part> &parts, const QColor &colour, qreal border = 0) {
    for (const Part &part : parts) {
        const qreal width = part.lineWidth + 2 * border;
        painter.setPen(width > 0 ? QPen(colour, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin) : Qt::NoPen);
        painter.setBrush(part.filled ? QBrush(colour) : Qt::NoBrush);
        painter.drawPath(part.path);
    }
}

void paintSymbol(QPainter &painter, const QRectF &target, BadgeSymbol symbol, BadgeColour colour) {
    const Drawing drawing = drawingOf(symbol);
    const QColor fill = colourOf(colour);
    painter.save();
    painter.translate(target.topLeft());
    painter.scale(target.width() / GridSize, target.height() / GridSize);
    painter.translate(Margin, Margin);
    // Three layers like a sticker, each a little smaller than the one before:
    // the white border stands out on a selected (blue) row, the dark outline
    // keeps light colours such as yellow visible on white.
    paintParts(painter, drawing.parts, Qt::white, 1.5);
    paintParts(painter, drawing.parts, fill.darker(150), 0.7);
    paintParts(painter, drawing.parts, fill);
    paintParts(painter, drawing.details, fill.darker(260));
    painter.restore();
}

} // namespace

QPixmap BadgeIcon::pixmap(BadgeSymbol symbol, BadgeColour colour, int size) {
    return row({{symbol, colour}}, size);
}

QPixmap BadgeIcon::row(const Badges &badges, int size) {
    if (badges.isEmpty()) {
        return {};
    }
    const QSizeF logicalSize(static_cast<qreal>(badges.size()) * size, size);
    // More pixels on high-resolution displays; with the ratio set, Qt still shows them at the same size.
    const qreal ratio = qGuiApp->devicePixelRatio();
    QPixmap pixmap((logicalSize * ratio).toSize());
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    QRectF target(0, 0, size, size);
    for (auto it = badges.cbegin(); it != badges.cend(); ++it) {
        paintSymbol(painter, target, it.key(), it.value());
        target.translate(size, 0);
    }
    return pixmap;
}
