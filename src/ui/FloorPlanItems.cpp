#include "FloorPlanItems.h"

#include "FloorPlanScene.h"

#include <QGraphicsSceneMouseEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QStyleOptionGraphicsItem>

namespace {

constexpr qreal RectSeatSize = 12.0;
constexpr qreal RoundSeatSize = 14.0;

struct AreaStyle {
    QColor fill;
    QColor border;     // invalid = no border
    qreal fontSize;
    bool bold = false;
};

AreaStyle styleOf(Area::Kind kind) {
    switch (kind) {
    case Area::Kind::Room:
        return {QColor(0xff, 0xf2, 0xcc), QColor(0xa6, 0xa6, 0xa6), 9};
    case Area::Kind::Title:
        return {Qt::transparent, QColor(), 11, true};
    case Area::Kind::Terrace:
        return {QColor(0xe2, 0xef, 0xda), QColor(0xc9, 0xc9, 0xc9), 11};
    case Area::Kind::DanceFloor:
        return {QColor(0xfb, 0xe5, 0xd6), QColor(0xc9, 0xc9, 0xc9), 11};
    case Area::Kind::Service:
        return {QColor(0xe7, 0xe6, 0xe6), QColor(0xc9, 0xc9, 0xc9), 7};
    case Area::Kind::Fixture:
        return {QColor(0xda, 0xe3, 0xf3), QColor(0x8f, 0xaa, 0xdc), 7};
    case Area::Kind::Bar:
        return {QColor(0xa6, 0x9a, 0x9a), QColor(), 7};
    case Area::Kind::Divider:
        return {QColor(0x70, 0xad, 0x47), QColor(), 7};
    case Area::Kind::Text:
        return {Qt::transparent, QColor(), 9};
    }
    return {Qt::transparent, QColor(), 9};
}

QFont pointFont(qreal size, bool bold = false) {
    QFont font;
    font.setPointSizeF(size);
    font.setBold(bold);
    return font;
}

/// Thin dashed frame used for selected items in the floor plan editor.
void paintEditSelection(QPainter *painter, const QRectF &rect) {
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(QColor(0x2e, 0x75, 0xb6), 1.5, Qt::DashLine));
    painter->drawRect(rect.adjusted(-3, -3, 3, 3));
}

} // namespace

// --- AreaItem ----------------------------------------------------------------

AreaItem::AreaItem(const Area &area, int index) : m_area(area), m_index(index), m_size(area.bounds.size()) {
    setPos(area.bounds.topLeft());
    setAcceptedMouseButtons(Qt::NoButton);
}

QRectF AreaItem::boundingRect() const {
    // A little extra room so the selection frame and the handle are repainted completely.
    return QRectF(QPointF(0, 0), m_size).adjusted(-4, -4, 4, 4);
}

QRectF AreaItem::resizeHandle() const {
    return {m_size.width() - 8, m_size.height() - 8, 10, 10};
}

FloorPlanScene *AreaItem::planScene() const {
    return qobject_cast<FloorPlanScene *>(scene());
}

void AreaItem::mousePressEvent(QGraphicsSceneMouseEvent *event) {
    FloorPlanScene *scene = planScene();
    if (scene == nullptr || !scene->isEditMode()) {
        event->ignore();
        return;
    }
    if (event->button() == Qt::LeftButton && isSelected() && resizeHandle().contains(event->pos())) {
        m_resizing = true;
        event->accept();
        return;
    }
    QGraphicsItem::mousePressEvent(event); // selection and dragging
}

void AreaItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event) {
    if (m_resizing) {
        prepareGeometryChange();
        m_size = QSizeF(qMax(10.0, event->pos().x()), qMax(4.0, event->pos().y()));
        return;
    }
    QGraphicsItem::mouseMoveEvent(event);
}

void AreaItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
    if (m_resizing) {
        m_resizing = false;
    } else {
        QGraphicsItem::mouseReleaseEvent(event);
    }
    if (FloorPlanScene *scene = planScene(); scene != nullptr && scene->isEditMode()) {
        scene->commitMoves();
    }
}

void AreaItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) {
    if (FloorPlanScene *scene = planScene(); scene != nullptr && scene->isEditMode()) {
        scene->notifyAreaDoubleClicked(m_index);
        event->accept();
        return;
    }
    event->ignore();
}

void AreaItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *) {
    const AreaStyle style = styleOf(m_area.kind);
    const QRectF rect(QPointF(0, 0), m_size);
    painter->setPen(style.border.isValid() ? QPen(style.border, 1) : Qt::NoPen);
    painter->setBrush(style.fill);
    if (m_area.kind == Area::Kind::Fixture) {
        painter->drawRoundedRect(rect, 4, 4);
    } else {
        painter->drawRect(rect);
    }
    if (!m_area.text.isEmpty()) {
        painter->setPen(QColor(0x33, 0x33, 0x33));
        painter->setFont(pointFont(style.fontSize, style.bold));
        painter->drawText(rect, Qt::AlignCenter, m_area.text);
    }
    if (option->state & QStyle::State_Selected) {
        paintEditSelection(painter, rect.adjusted(2, 2, -2, -2));
        // Handle for resizing
        painter->setPen(QColor(0x2e, 0x75, 0xb6));
        painter->setBrush(Qt::white);
        painter->drawRect(resizeHandle());
    }
}

// --- LegendItem --------------------------------------------------------------

LegendItem::LegendItem(bool showPlaceholder) : m_showPlaceholder(showPlaceholder) {
    setAcceptedMouseButtons(Qt::NoButton);
}

QRectF LegendItem::boundingRect() const {
    return {0, 0, 390, 20};
}

void LegendItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) {
    struct Entry {
        QColor colour;
        QString text;
    };
    QList<Entry> entries = {{QColor(0xbf, 0xbf, 0xbf), QStringLiteral("frei")}};
    if (m_showPlaceholder) {
        entries.append({QColor(0xc0, 0x00, 0x00), QStringLiteral("belegt")});
        entries.append({QColor(0xff, 0xc0, 0x00), QStringLiteral("Platzhalter")});
    } else {
        entries.append({QColor(0xc0, 0x00, 0x00), QStringLiteral("nicht verfügbar")});
    }

    painter->setFont(pointFont(9));
    qreal x = 0;
    for (const Entry &entry : entries) {
        painter->setPen(QColor(0x7f, 0x7f, 0x7f));
        painter->setBrush(entry.colour);
        painter->drawRoundedRect(QRectF(x, 2, 16, 16), 3, 3);
        painter->setPen(QColor(0x33, 0x33, 0x33));
        painter->drawText(QRectF(x + 22, 0, 110, 20), Qt::AlignVCenter | Qt::AlignLeft, entry.text);
        x += 130;
    }
}

// --- TableItem ---------------------------------------------------------------

TableItem::TableItem(const Table &table)
    : m_number(table.number()), m_shape(table.shape()), m_size(table.bounds().size()) {
    setPos(table.bounds().topLeft());
    setZValue(2);
}

void TableItem::setFull(bool full) {
    if (m_full != full) {
        m_full = full;
        update();
    }
}

QRectF TableItem::boundingRect() const {
    return QRectF(QPointF(0, 0), m_size);
}

void TableItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *) {
    const QRectF rect = boundingRect();
    painter->setRenderHint(QPainter::Antialiasing);
    if (m_full) {
        painter->setBrush(QColor(0xf4, 0xcc, 0xcc));
        painter->setPen(QPen(QColor(0xc0, 0x00, 0x00), 1));
    } else {
        QLinearGradient gradient(rect.topLeft(), rect.bottomLeft());
        gradient.setColorAt(0, Qt::white);
        gradient.setColorAt(1, QColor(0xd9, 0xd9, 0xd9));
        painter->setBrush(gradient);
        painter->setPen(QPen(QColor(0x7f, 0x7f, 0x7f), 1));
    }
    if (m_shape == TableShape::Round) {
        painter->drawEllipse(rect);
    } else {
        painter->drawRoundedRect(rect, 5, 5);
    }

    painter->setPen(QColor(0x33, 0x33, 0x33));
    painter->setFont(pointFont(m_shape == TableShape::Round ? 10 : 7));
    painter->drawText(rect, Qt::AlignCenter, QString::number(m_number));

    if (option->state & QStyle::State_Selected) {
        paintEditSelection(painter, rect);
    }
}

FloorPlanScene *TableItem::planScene() const {
    return qobject_cast<FloorPlanScene *>(scene());
}

void TableItem::mousePressEvent(QGraphicsSceneMouseEvent *event) {
    if (planScene() != nullptr && planScene()->isEditMode()) {
        QGraphicsItem::mousePressEvent(event); // selection and dragging
        return;
    }
    event->ignore(); // outside the editor a table click is not used
}

void TableItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
    QGraphicsItem::mouseReleaseEvent(event);
    if (FloorPlanScene *scene = planScene(); scene != nullptr && scene->isEditMode()) {
        scene->commitMoves();
    }
}

void TableItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) {
    if (FloorPlanScene *scene = planScene(); scene != nullptr && scene->isEditMode()) {
        scene->notifyTableDoubleClicked(m_number);
        event->accept();
        return;
    }
    event->ignore();
}

// --- SeatItem ----------------------------------------------------------------

SeatItem::SeatItem(SeatId id, bool round, QGraphicsItem *parent)
    : QGraphicsItem(parent), m_id(id), m_round(round) {
    setZValue(3);
}

void SeatItem::setState(const QString &state) {
    if (m_state != state) {
        m_state = state;
        update();
    }
}

void SeatItem::setMarker(const QString &marker) {
    if (m_marker != marker) {
        m_marker = marker;
        update();
    }
}

QRectF SeatItem::boundingRect() const {
    const qreal size = m_round ? RoundSeatSize : RectSeatSize;
    return {-size / 2 - 1, -size / 2 - 1, size + 2, size + 2}; // room for the thicker marker border
}

void SeatItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *) {
    const qreal size = m_round ? RoundSeatSize : RectSeatSize;
    const QRectF rect(-size / 2, -size / 2, size, size);
    painter->setRenderHint(QPainter::Antialiasing);

    QColor fill = m_round ? QColor(0xa6, 0xa6, 0xa6) : QColor(0xbf, 0xbf, 0xbf);
    QColor border(0x7f, 0x7f, 0x7f);
    QColor text(0x33, 0x33, 0x33);
    if (m_state == QLatin1String("taken")) {
        fill = QColor(0xc0, 0x00, 0x00);
        border = QColor(0x80, 0x00, 0x00);
        text = Qt::white;
    } else if (m_state == QLatin1String("placeholder")) {
        fill = QColor(0xff, 0xc0, 0x00);
        border = QColor(0xbf, 0x90, 0x00);
    }

    QPen pen(border, 1);
    if (m_marker == QLatin1String("selected")) {
        pen = QPen(Qt::black, 2);
    } else if (m_marker == QLatin1String("highlighted")) {
        pen = QPen(QColor(0x2e, 0x75, 0xb6), 2);
    }
    painter->setPen(pen);
    painter->setBrush(fill);
    if (m_round) {
        painter->drawEllipse(rect);
    } else {
        painter->drawRoundedRect(rect, 3, 3);
    }

    QFont font;
    font.setPixelSize(m_id.seat >= 10 ? 7 : 8);
    painter->setFont(font);
    painter->setPen(text);
    painter->drawText(rect, Qt::AlignCenter, QString::number(m_id.seat));

    if (option->state & QStyle::State_Selected) {
        paintEditSelection(painter, rect);
    }
}

FloorPlanScene *SeatItem::planScene() const {
    return qobject_cast<FloorPlanScene *>(scene());
}

void SeatItem::mousePressEvent(QGraphicsSceneMouseEvent *event) {
    FloorPlanScene *scene = planScene();
    if (scene != nullptr && scene->isEditMode()) {
        QGraphicsItem::mousePressEvent(event); // selection and dragging
        return;
    }
    // Accept the press - only then does the scene deliver the release to this item.
    event->setAccepted(event->button() == Qt::LeftButton);
}

void SeatItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
    FloorPlanScene *scene = planScene();
    if (scene == nullptr) {
        return;
    }
    if (scene->isEditMode()) {
        QGraphicsItem::mouseReleaseEvent(event);
        scene->commitMoves();
        return;
    }
    if (event->button() == Qt::LeftButton && boundingRect().contains(event->pos())) {
        scene->notifySeatClicked(m_id);
    }
}

void SeatItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) {
    if (FloorPlanScene *scene = planScene()) {
        scene->notifySeatDoubleClicked(m_id);
    }
    event->accept();
}
